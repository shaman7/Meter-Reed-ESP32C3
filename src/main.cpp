/*
 * main.cpp - Entry point for Meter-Reed-ESP32C3 gas counter
 * Non-blocking loop with Reed FSM, NVS storage, WiFiManager, WebServer REST API, and MQTT HA Discovery
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WiFiManager.h>
#include <ArduinoJson.h>
#include <math.h>

#include "config.h"
#include "reed_fsm.h"
#include "storage.h"
#include "mqtt_ha.h"
#include "web_ui.h"
#if defined(METER_BOARD_CYD)
#include "cyd_display.h"
#endif

static WebServer   s_server(80);
static WiFiManager s_wm;
static bool        s_server_started      = false;
static bool        s_portal_active       = false;
static unsigned long s_boot_btn_start_ms = 0;
static bool        s_boot_btn_held       = false;
static unsigned long s_led_pulse_off_ms  = 0;

static void led_set(bool on) {
#if LED_PIN >= 0
  #if LED_ACTIVE_LOW
    digitalWrite(LED_PIN, on ? LOW : HIGH);
  #else
    digitalWrite(LED_PIN, on ? HIGH : LOW);
  #endif
#else
    (void)on;
#endif
}

static void led_flash(unsigned long duration_ms) {
    led_set(true);
    s_led_pulse_off_ms = millis() + duration_ms;
}

static void send_json(int code, const JsonDocument &doc) {
    String out;
    serializeJson(doc, out);
    s_server.send(code, "application/json", out);
}

static void setup_web_routes(void) {
    s_server.on("/", HTTP_GET, []() {
        s_server.send_P(200, "text/html; charset=utf-8", WEB_UI_HTML);
    });

    s_server.on("/api/status", HTTP_GET, []() {
        JsonDocument doc;
        doc["total_m3"]        = storage_get_total_m3();
        doc["base_m3"]         = storage_get_base_m3();
        doc["pulse_weight"]    = storage_get_pulse_weight();
        doc["pulses"]          = storage_get_pulse_count();
        doc["glitches"]        = storage_get_glitches();
        doc["reed"]            = reed_fsm_get_reed_str();
        doc["fsm_state"]       = reed_fsm_get_state_str();
        doc["rssi"]            = (WiFi.status() == WL_CONNECTED) ? WiFi.RSSI() : 0;
        doc["uptime_s"]        = (unsigned long)(millis() / 1000UL);
        doc["mqtt_connected"]  = mqtt_ha_is_connected();
        doc["mqtt_configured"] = mqtt_ha_is_configured();
        doc["device_id"]       = mqtt_ha_get_client_id();
        doc["version"]         = FIRMWARE_VERSION;
        send_json(200, doc);
    });

    s_server.on("/api/settings", HTTP_GET, []() {
        const meter_settings_t *cfg = storage_get_settings();
        JsonDocument doc;
        doc["pulse_weight"] = cfg->pulse_weight;
        doc["db_close_ms"]  = cfg->db_close_ms;
        doc["db_open_ms"]   = cfg->db_open_ms;
        doc["min_pulse_ms"] = cfg->min_pulse_ms;
        doc["mqtt_host"]    = cfg->mqtt_host;
        doc["mqtt_port"]    = cfg->mqtt_port;
        doc["mqtt_user"]    = cfg->mqtt_user;
        doc["mqtt_prefix"]  = cfg->mqtt_prefix;
        doc["mqtt_has_pass"] = (cfg->mqtt_pass[0] != '\0');
        send_json(200, doc);
    });

    s_server.on("/api/settings", HTTP_POST, []() {
        if (!s_server.hasArg("plain")) {
            s_server.send(400, "application/json", "{\"error\":\"empty body\"}");
            return;
        }
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, s_server.arg("plain"));
        if (err) {
            s_server.send(400, "application/json", "{\"error\":\"invalid json\"}");
            return;
        }

        if (!doc["pulse_weight"].is<double>() || !doc["db_close_ms"].is<uint32_t>() ||
            !doc["db_open_ms"].is<uint32_t>() || !doc["min_pulse_ms"].is<uint32_t>() ||
            !doc["mqtt_host"].is<const char*>() || !doc["mqtt_port"].is<uint32_t>() ||
            !doc["mqtt_user"].is<const char*>() || !doc["mqtt_prefix"].is<const char*>()) {
            s_server.send(400, "application/json", "{\"error\":\"missing or invalid setting\"}");
            return;
        }
        const char *host = doc["mqtt_host"].as<const char*>();
        const char *user = doc["mqtt_user"].as<const char*>();
        const char *pass = doc["mqtt_pass"].is<const char*>() ? doc["mqtt_pass"].as<const char*>() : nullptr;
        const char *prefix = doc["mqtt_prefix"].as<const char*>();
        const uint32_t port = doc["mqtt_port"].as<uint32_t>();
        const double weight = doc["pulse_weight"].as<double>();
        const uint32_t db_close = doc["db_close_ms"].as<uint32_t>();
        const uint32_t db_open = doc["db_open_ms"].as<uint32_t>();
        const uint32_t min_interval = doc["min_pulse_ms"].as<uint32_t>();
        if (!isfinite(weight) || weight < 0.001 || weight > 100.0 ||
            db_close < 10 || db_close > 5000 || db_open < 10 || db_open > 5000 ||
            min_interval < 100 || min_interval > 600000 || port < 1 || port > 65535 ||
            strlen(host) > 63 || strlen(user) > 31 || (pass && strlen(pass) > 63) || strlen(prefix) > 47) {
            s_server.send(400, "application/json", "{\"error\":\"setting out of range\"}");
            return;
        }
        meter_settings_t updated = *storage_get_settings();
        updated.pulse_weight = weight;
        updated.db_close_ms = db_close;
        updated.db_open_ms = db_open;
        updated.min_pulse_ms = min_interval;
        updated.mqtt_port = (uint16_t)port;
        strncpy(updated.mqtt_host, host, sizeof(updated.mqtt_host) - 1);
        updated.mqtt_host[sizeof(updated.mqtt_host) - 1] = 0;
        strncpy(updated.mqtt_user, user, sizeof(updated.mqtt_user) - 1);
        updated.mqtt_user[sizeof(updated.mqtt_user) - 1] = 0;
        if (pass) {
            strncpy(updated.mqtt_pass, pass, sizeof(updated.mqtt_pass) - 1);
            updated.mqtt_pass[sizeof(updated.mqtt_pass) - 1] = 0;
        }
        strncpy(updated.mqtt_prefix, prefix, sizeof(updated.mqtt_prefix) - 1);
        updated.mqtt_prefix[sizeof(updated.mqtt_prefix) - 1] = 0;
        if (!storage_set_settings(&updated)) {
            s_server.send(500, "application/json", "{\"error\":\"storage write failed\"}");
            return;
        }
        mqtt_ha_reconfigure();
        JsonDocument resp;
        resp["ok"] = true;
        send_json(200, resp);
    });

    s_server.on("/api/calibrate", HTTP_POST, []() {
        if (!s_server.hasArg("plain")) {
            s_server.send(400, "application/json", "{\"error\":\"empty body\"}");
            return;
        }
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, s_server.arg("plain"));
        if (err || !doc["value"].is<double>()) {
            s_server.send(400, "application/json", "{\"error\":\"invalid value\"}");
            return;
        }
        double target = doc["value"].as<double>();
        if (!isfinite(target) || target < 0.0 || target > 1000000000.0) {
            s_server.send(400, "application/json", "{\"error\":\"value out of range\"}");
            return;
        }
        if (!storage_set_total_m3(target)) {
            s_server.send(500, "application/json", "{\"error\":\"storage write failed\"}");
            return;
        }
        mqtt_ha_publish_state();

        JsonDocument resp;
        resp["ok"]       = true;
        resp["total_m3"] = storage_get_total_m3();
        send_json(200, resp);
    });

    s_server.on("/api/test-pulse", HTTP_POST, []() {
        storage_increment_pulse();
        led_flash(120);
        mqtt_ha_publish_state();

        JsonDocument resp;
        resp["ok"]       = true;
        resp["pulses"]   = storage_get_pulse_count();
        resp["total_m3"] = storage_get_total_m3();
        send_json(200, resp);
    });

    s_server.on("/api/reset-glitches", HTTP_POST, []() {
        storage_reset_glitches();
        mqtt_ha_publish_state();

        JsonDocument resp;
        resp["ok"]       = true;
        resp["glitches"] = storage_get_glitches();
        send_json(200, resp);
    });

    s_server.onNotFound([]() {
        s_server.send(404, "application/json", "{\"error\":\"not found\"}");
    });
}

static void start_web_server(void) {
    if (s_server_started) return;
    s_server.begin();
    s_server_started = true;
    Serial.print(F("Web UI ready at http://"));
    Serial.println(WiFi.localIP());
}

static void stop_web_server(void) {
    if (!s_server_started) return;
    s_server.stop();
    s_server_started = false;
}

static void start_config_portal(bool reset_settings) {
    stop_web_server();
    if (reset_settings) {
        Serial.println(F("Resetting Wi-Fi credentials..."));
        s_wm.resetSettings();
    }
    Serial.printf("Starting AP config portal: %s\n", DEFAULT_AP_SSID);
    s_wm.setConfigPortalTimeout(DEFAULT_AP_TIMEOUT_S);
    s_wm.setConfigPortalBlocking(false);
    s_wm.startConfigPortal(DEFAULT_AP_SSID);
    s_portal_active = true;
}

static void check_boot_button(unsigned long now_ms) {
    if (digitalRead(BOOT_PIN) == LOW) {
        if (!s_boot_btn_held) {
            s_boot_btn_held     = true;
            s_boot_btn_start_ms = now_ms;
        } else if ((now_ms - s_boot_btn_start_ms) >= BOOT_RESET_HOLD_MS && !s_portal_active) {
            led_flash(600);
            start_config_portal(true);
        }
    } else {
        s_boot_btn_held = false;
    }
}

void setup() {
    Serial.begin(115200);
    // Brief wait for USB CDC without blocking headless 5V operation
    unsigned long serial_wait_start = millis();
    while (!Serial && (millis() - serial_wait_start) < 1500) {
        delay(10);
    }

    Serial.printf("\nMeter-Reed-ESP32C3 v%s\n", FIRMWARE_VERSION);

    pinMode(REED_PIN, INPUT_PULLUP);
    pinMode(BOOT_PIN, INPUT_PULLUP);
#if LED_PIN >= 0
    pinMode(LED_PIN, OUTPUT);
#endif
    led_set(false);

    storage_init();
    reed_fsm_init();
    mqtt_ha_init();
    setup_web_routes();
    // CYD display init is deferred until Wi-Fi/AP startup, matching BMS-CYD module order.

    // Non-blocking Wi-Fi startup so reed counting works immediately even offline
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    s_wm.setConfigPortalBlocking(false);
    s_wm.setConfigPortalTimeout(DEFAULT_AP_TIMEOUT_S);
    s_wm.setConnectTimeout(15);

    if (s_wm.autoConnect(DEFAULT_AP_SSID)) {
        Serial.printf("Wi-Fi connected: %s\n", WiFi.localIP().toString().c_str());
        start_web_server();
    } else {
        // Config portal is now running non-blocking on 192.168.4.1
        s_portal_active = s_wm.getConfigPortalActive();
        Serial.printf("AP Config Portal active (%s -> 192.168.4.1)\n", DEFAULT_AP_SSID);
    }


#if defined(METER_BOARD_CYD)
    // Initialize TFT only after Wi-FiManager has started STA/AP, as in BMS-CYD.
    cyd_display_begin();
    Serial.println(F("CYD TFT initialized"));
#endif
}

void loop() {
    unsigned long now_ms = millis();

    // 1. Poll Reed FSM first (highest priority, non-blocking)
    bool glitch = false;
    if (reed_fsm_poll(now_ms, &glitch)) {
        storage_increment_pulse();
        led_flash(120);
        mqtt_ha_publish_state();
        Serial.printf("Pulse! total=%.3f m3 (pulses=%llu)\n",
                      storage_get_total_m3(),
                      (unsigned long long)storage_get_pulse_count());
    }
    if (glitch) {
        storage_increment_glitch();
    }

    // 2. Periodic Flash wear-protection save check
    storage_tick(now_ms);

    // 3. BOOT button (>5s triggers Wi-Fi reset & AP config portal)
    check_boot_button(now_ms);

    // 4. WiFiManager non-blocking portal servicing
    if (s_portal_active) {
        if (s_wm.process()) {
            // Wi-Fi connected via portal
            s_portal_active = false;
            Serial.printf("Wi-Fi configured: %s\n", WiFi.localIP().toString().c_str());
            start_web_server();
        } else if (!s_wm.getConfigPortalActive()) {
            // Portal timed out; fall back to STA reconnect attempts
            s_portal_active = false;
            WiFi.mode(WIFI_STA);
            WiFi.begin();
        }
    } else {
        if (WiFi.status() == WL_CONNECTED && !s_server_started) {
            start_web_server();
        }
        if (s_server_started) {
            s_server.handleClient();
        }
        mqtt_ha_poll(now_ms);
    }

    // 5. Status LED pulse off
    if (s_led_pulse_off_ms != 0 && (long)(now_ms - s_led_pulse_off_ms) >= 0) {
        s_led_pulse_off_ms = 0;
        led_set(false);
    }

#if defined(METER_BOARD_CYD)
    cyd_display_update(now_ms);
#endif
}
