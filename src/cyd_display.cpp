#include "cyd_display.h"

#if defined(METER_BOARD_CYD)

#include <TFT_eSPI.h>
#include <WiFi.h>
#include <stdio.h>
#include <string.h>
#include <esp32-hal-ledc.h>

#include "storage.h"
#include "reed_fsm.h"
#include "mqtt_ha.h"

namespace {
TFT_eSPI s_tft;
bool s_ready = false;
unsigned long s_last_render_ms = 0;
constexpr uint8_t BACKLIGHT_CHANNEL = 7;
constexpr uint32_t BACKLIGHT_FREQUENCY = 5000;
constexpr uint8_t BACKLIGHT_RESOLUTION = 8;
constexpr uint32_t BACKLIGHT_DUTY = 179; // 70% brightness, as in BMS-CYD defaults.

static void draw_static_ui(void) {
    s_tft.fillScreen(TFT_BLACK);
    s_tft.setTextDatum(MC_DATUM);
    s_tft.setTextColor(TFT_CYAN, TFT_BLACK);
    s_tft.drawString("GAS METER", 160, 17, 2);
    s_tft.drawFastHLine(12, 34, 296, TFT_DARKGREY);
}

static void draw_status_ui(void) {
    char value[24];
    char pulses[28];
    char line[40];

    snprintf(value, sizeof(value), "%.3f", storage_get_total_m3());
    snprintf(pulses, sizeof(pulses), "PULSES: %llu",
             static_cast<unsigned long long>(storage_get_pulse_count()));

    // TFT_eSPI clears only the text area through padding; avoid a full-screen wipe each second.
    s_tft.setTextDatum(MC_DATUM);
    s_tft.setTextPadding(296);

    s_tft.setTextColor(TFT_GREEN, TFT_BLACK);
    s_tft.drawString(value, 160, 88, 7);

    s_tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    s_tft.drawString("m3", 160, 126, 2);

    s_tft.setTextColor(TFT_WHITE, TFT_BLACK);
    s_tft.drawString(pulses, 160, 158, 2);

    const bool reed_closed = strcmp(reed_fsm_get_reed_str(), "ON") == 0;
    snprintf(line, sizeof(line), "REED: %s", reed_closed ? "CLOSED" : "OPEN");
    s_tft.setTextColor(reed_closed ? TFT_GREEN : TFT_LIGHTGREY, TFT_BLACK);
    s_tft.drawString(line, 160, 185, 2);

    if (WiFi.status() == WL_CONNECTED) {
        snprintf(line, sizeof(line), "Wi-Fi: %d dBm", WiFi.RSSI());
        s_tft.setTextColor(TFT_GREEN, TFT_BLACK);
    } else {
        snprintf(line, sizeof(line), "Wi-Fi: OFFLINE");
        s_tft.setTextColor(TFT_ORANGE, TFT_BLACK);
    }
    s_tft.drawString(line, 160, 209, 2);

    if (mqtt_ha_is_connected()) {
        snprintf(line, sizeof(line), "MQTT: CONNECTED");
        s_tft.setTextColor(TFT_GREEN, TFT_BLACK);
    } else if (mqtt_ha_is_configured()) {
        snprintf(line, sizeof(line), "MQTT: WAITING");
        s_tft.setTextColor(TFT_ORANGE, TFT_BLACK);
    } else {
        snprintf(line, sizeof(line), "MQTT: NOT SET");
        s_tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    }
    s_tft.drawString(line, 160, 232, 2);
}
} // namespace

void cyd_display_begin(void) {
    // Match the working BMS-CYD hardware profile: ILI9341_2, 320x240, rotation 3.
    // The panel on this device requires color inversion (negative mode).
    s_tft.init();
    s_tft.setRotation(3);
    s_tft.invertDisplay(true);

    // Match BMS-CYD backlight control: 5 kHz, 8-bit PWM, 70% default brightness.
    pinMode(21, OUTPUT);
    ledcSetup(BACKLIGHT_CHANNEL, BACKLIGHT_FREQUENCY, BACKLIGHT_RESOLUTION);
    ledcAttachPin(21, BACKLIGHT_CHANNEL);
    ledcWrite(BACKLIGHT_CHANNEL, BACKLIGHT_DUTY);
    draw_static_ui();
    s_ready = true;
    s_last_render_ms = 0;
    draw_status_ui();
}

void cyd_display_update(unsigned long now_ms) {
    if (!s_ready || (now_ms - s_last_render_ms) < 1000UL) {
        return;
    }
    s_last_render_ms = now_ms;
    draw_status_ui();
}

#else

void cyd_display_begin(void) {}
void cyd_display_update(unsigned long) {}

#endif // METER_BOARD_CYD
