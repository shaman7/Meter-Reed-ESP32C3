/*
 * mqtt_ha.cpp - MQTT client, LWT, telemetry publication, and HA MQTT Discovery
 */

#include "mqtt_ha.h"
#include "reed_fsm.h"
#include "storage.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <string.h>

static WiFiClient   s_wifi_client;
static PubSubClient s_mqtt_client(s_wifi_client);

// Persistent strings (PubSubClient::setServer keeps pointer to host!)
static char s_client_id[32];
static char s_mqtt_host[64];
static char s_topic_status[80];
static char s_topic_value[80];
static char s_topic_pulses[80];
static char s_topic_reed[80];
static char s_topic_glitches[80];
static char s_topic_rssi[80];

static bool          s_configured        = false;
static bool          s_last_reed_closed  = false;
static bool          s_has_reed_snapshot = false;
static unsigned long s_last_reconnect_ms = 0;
static unsigned long s_last_publish_ms   = 0;
static int32_t       s_last_rssi         = 0;

static void build_topics(const char *prefix) {
    snprintf(s_topic_status,   sizeof(s_topic_status),   "%s%s", prefix, TOPIC_STATUS);
    snprintf(s_topic_value,    sizeof(s_topic_value),    "%s%s", prefix, TOPIC_VALUE);
    snprintf(s_topic_pulses,   sizeof(s_topic_pulses),   "%s%s", prefix, TOPIC_PULSES);
    snprintf(s_topic_reed,     sizeof(s_topic_reed),     "%s%s", prefix, TOPIC_REED);
    snprintf(s_topic_glitches, sizeof(s_topic_glitches), "%s%s", prefix, TOPIC_GLITCHES);
    snprintf(s_topic_rssi,     sizeof(s_topic_rssi),     "%s%s", prefix, TOPIC_RSSI);
}

static void add_device_info(JsonDocument &doc) {
    JsonObject dev = doc["device"].to<JsonObject>();
    JsonArray ids = dev["identifiers"].to<JsonArray>();
    ids.add(s_client_id);
    dev["name"]         = DEVICE_NAME;
    dev["manufacturer"] = "DIY";
    dev["model"]        = "ESP32-C3 Reed Counter";
    dev["sw_version"]   = FIRMWARE_VERSION;
}

static bool publish_json(const char *topic, const JsonDocument &doc) {
    char payload[700];
    size_t n = serializeJson(doc, payload, sizeof(payload));
    if (n == 0 || n >= sizeof(payload)) {
        Serial.printf("MQTT JSON buffer overflow for %s\n", topic);
        return false;
    }
    return s_mqtt_client.publish(topic, payload, true);
}

static void apply_config(void) {
    const meter_settings_t *cfg = storage_get_settings();
    strncpy(s_mqtt_host, cfg->mqtt_host, sizeof(s_mqtt_host) - 1);
    s_mqtt_host[sizeof(s_mqtt_host) - 1] = '\0';

    build_topics(cfg->mqtt_prefix[0] ? cfg->mqtt_prefix : DEFAULT_MQTT_PREFIX);

    s_configured = (s_mqtt_host[0] != '\0');
    if (s_configured) {
        s_mqtt_client.setServer(s_mqtt_host, cfg->mqtt_port);
        s_mqtt_client.setBufferSize(768);
        s_mqtt_client.setKeepAlive(30);
        s_mqtt_client.setSocketTimeout(3);
    }
}

static bool try_connect(void) {
    if (!s_configured || WiFi.status() != WL_CONNECTED) {
        return false;
    }

    const meter_settings_t *cfg = storage_get_settings();
    bool has_auth = (cfg->mqtt_user[0] != '\0');
    bool ok = false;

    if (has_auth) {
        ok = s_mqtt_client.connect(
            s_client_id,
            cfg->mqtt_user,
            cfg->mqtt_pass,
            s_topic_status,
            1,
            true,
            STATUS_OFFLINE
        );
    } else {
        ok = s_mqtt_client.connect(
            s_client_id,
            s_topic_status,
            1,
            true,
            STATUS_OFFLINE
        );
    }

    if (ok) {
        Serial.printf("MQTT connected: %s (%s:%u)\n", s_client_id, s_mqtt_host, cfg->mqtt_port);
        s_mqtt_client.publish(s_topic_status, STATUS_ONLINE, true);
        mqtt_ha_publish_discovery();
        mqtt_ha_publish_state();
        s_last_publish_ms = millis();
    } else {
        Serial.printf("MQTT connect failed, rc=%d\n", s_mqtt_client.state());
    }
    return ok;
}

void mqtt_ha_init(void) {
    uint64_t chipid = ESP.getEfuseMac();
    uint32_t low = (uint32_t)(chipid & 0xFFFFFFULL);
    snprintf(s_client_id, sizeof(s_client_id), "gas-meter-%06X", (unsigned int)low);

    apply_config();
    s_last_reconnect_ms = 0;
    s_last_publish_ms   = 0;
}

void mqtt_ha_reconfigure(void) {
    if (s_mqtt_client.connected()) {
        s_mqtt_client.publish(s_topic_status, STATUS_OFFLINE, true);
        s_mqtt_client.disconnect();
    }
    apply_config();
    // Trigger immediate reconnect attempt on next poll
    s_last_reconnect_ms = millis() - MQTT_RECONNECT_MS;
}

void mqtt_ha_poll(unsigned long now_ms) {
    if (!s_configured || WiFi.status() != WL_CONNECTED) {
        return;
    }

    if (!s_mqtt_client.connected()) {
        if ((now_ms - s_last_reconnect_ms) >= MQTT_RECONNECT_MS) {
            s_last_reconnect_ms = now_ms;
            try_connect();
        }
        return;
    }

    s_mqtt_client.loop();

    // Publish reed change immediately
    bool reed_closed = reed_fsm_is_closed();
    if (!s_has_reed_snapshot || reed_closed != s_last_reed_closed) {
        s_has_reed_snapshot = true;
        s_last_reed_closed  = reed_closed;
        mqtt_ha_publish_reed();
    }

    // Periodic heartbeat / RSSI refresh
    if ((now_ms - s_last_publish_ms) >= MQTT_PUBLISH_MS) {
        s_last_publish_ms = now_ms;
        mqtt_ha_publish_state();
    }
}

void mqtt_ha_publish_reed(void) {
    if (!s_mqtt_client.connected()) return;
    s_mqtt_client.publish(s_topic_reed, reed_fsm_get_reed_str(), true);
}

void mqtt_ha_publish_state(void) {
    if (!s_mqtt_client.connected()) return;

    char buf[32];

    snprintf(buf, sizeof(buf), "%.2f", storage_get_total_m3());
    s_mqtt_client.publish(s_topic_value, buf, true);

    snprintf(buf, sizeof(buf), "%llu", (unsigned long long)storage_get_pulse_count());
    s_mqtt_client.publish(s_topic_pulses, buf, true);

    s_mqtt_client.publish(s_topic_reed, reed_fsm_get_reed_str(), true);

    snprintf(buf, sizeof(buf), "%lu", (unsigned long)storage_get_glitches());
    s_mqtt_client.publish(s_topic_glitches, buf, true);

    s_last_rssi = WiFi.RSSI();
    snprintf(buf, sizeof(buf), "%ld", (long)s_last_rssi);
    s_mqtt_client.publish(s_topic_rssi, buf, true);

    s_mqtt_client.publish(s_topic_status, STATUS_ONLINE, true);
}

void mqtt_ha_publish_discovery(void) {
    if (!s_mqtt_client.connected()) return;

    char topic[128];
    char uid[64];

    // 1. Main gas sensor (m³)
    {
        JsonDocument doc;
        snprintf(uid, sizeof(uid), "%s_gas", s_client_id);
        snprintf(topic, sizeof(topic), "homeassistant/sensor/%s/config", uid);

        doc["name"]                  = "Gas Meter";
        doc["unique_id"]             = uid;
        doc["device_class"]          = "gas";
        doc["state_class"]           = "total_increasing";
        doc["unit_of_measurement"]   = "m³";
        doc["state_topic"]           = s_topic_value;
        doc["value_template"]        = "{{ value | float(0) }}";
        doc["availability_topic"]    = s_topic_status;
        doc["payload_available"]     = STATUS_ONLINE;
        doc["payload_not_available"] = STATUS_OFFLINE;
        add_device_info(doc);
        publish_json(topic, doc);
    }

    // 2. Binary sensor: reed contact (ON/OFF)
    {
        JsonDocument doc;
        snprintf(uid, sizeof(uid), "%s_reed", s_client_id);
        snprintf(topic, sizeof(topic), "homeassistant/binary_sensor/%s/config", uid);

        doc["name"]                  = "Reed Switch";
        doc["unique_id"]             = uid;
        doc["device_class"]          = "opening";
        doc["entity_category"]       = "diagnostic";
        doc["state_topic"]           = s_topic_reed;
        doc["payload_on"]            = REED_CLOSED;
        doc["payload_off"]           = REED_OPEN;
        doc["availability_topic"]    = s_topic_status;
        doc["payload_available"]     = STATUS_ONLINE;
        doc["payload_not_available"] = STATUS_OFFLINE;
        add_device_info(doc);
        publish_json(topic, doc);
    }

    // 3. Diagnostic sensor: total pulses
    {
        JsonDocument doc;
        snprintf(uid, sizeof(uid), "%s_pulses", s_client_id);
        snprintf(topic, sizeof(topic), "homeassistant/sensor/%s/config", uid);

        doc["name"]                  = "Total Pulses";
        doc["unique_id"]             = uid;
        doc["state_class"]           = "total_increasing";
        doc["entity_category"]       = "diagnostic";
        doc["state_topic"]           = s_topic_pulses;
        doc["availability_topic"]    = s_topic_status;
        doc["payload_available"]     = STATUS_ONLINE;
        doc["payload_not_available"] = STATUS_OFFLINE;
        add_device_info(doc);
        publish_json(topic, doc);
    }

    // 4. Diagnostic sensor: filtered glitches
    {
        JsonDocument doc;
        snprintf(uid, sizeof(uid), "%s_glitches", s_client_id);
        snprintf(topic, sizeof(topic), "homeassistant/sensor/%s/config", uid);

        doc["name"]                  = "Filtered Glitches";
        doc["unique_id"]             = uid;
        doc["state_class"]           = "measurement";
        doc["entity_category"]       = "diagnostic";
        doc["state_topic"]           = s_topic_glitches;
        doc["availability_topic"]    = s_topic_status;
        doc["payload_available"]     = STATUS_ONLINE;
        doc["payload_not_available"] = STATUS_OFFLINE;
        add_device_info(doc);
        publish_json(topic, doc);
    }

    // 5. Diagnostic sensor: Wi-Fi RSSI
    {
        JsonDocument doc;
        snprintf(uid, sizeof(uid), "%s_rssi", s_client_id);
        snprintf(topic, sizeof(topic), "homeassistant/sensor/%s/config", uid);

        doc["name"]                  = "Wi-Fi RSSI";
        doc["unique_id"]             = uid;
        doc["device_class"]          = "signal_strength";
        doc["state_class"]           = "measurement";
        doc["unit_of_measurement"]   = "dBm";
        doc["entity_category"]       = "diagnostic";
        doc["state_topic"]           = s_topic_rssi;
        doc["availability_topic"]    = s_topic_status;
        doc["payload_available"]     = STATUS_ONLINE;
        doc["payload_not_available"] = STATUS_OFFLINE;
        add_device_info(doc);
        publish_json(topic, doc);
    }
}

bool mqtt_ha_is_connected(void) {
    return s_mqtt_client.connected();
}

bool mqtt_ha_is_configured(void) {
    return s_configured;
}

const char* mqtt_ha_get_client_id(void) {
    return s_client_id;
}

int32_t mqtt_ha_get_rssi(void) {
    if (WiFi.status() == WL_CONNECTED) {
        s_last_rssi = WiFi.RSSI();
    }
    return s_last_rssi;
}
