# Meter-Reed-ESP32C3 v2.0

Stationary gas impulse counter based on ESP32-C3 Mini with permanent 5V power, connectable to remote reed switch gas meter.

## Concept

100% elimination of false triggers from contact bounce and wire induction.
Reliable data storage at power loss.
Simple setup and calibration via built-in dark Web UI (single screen without scrolling).
Automatic integration with Home Assistant via MQTT Discovery (no manual YAML editing).

## Hardware Platform & Pinout

**Board:** ESP32-C3 Mini (esp32-c3-devkitm-1 / 4 MB Flash, Wi-Fi 2.4 GHz)

**USB CDC:** Must be enabled in platformio.ini for Serial Monitor at 115200 baud.

**Power:** Permanent 5V from outlet (no deep sleep).

**Pin Assignments (GPIO):**

| Pin | Function |
|-----|----------|
| GPIO4 | Reed switch input (to GND) |
| GPIO9 | BOOT button (hold >5s - Wi-Fi reset/AP mode) |
| GPIO8 | Built-in status LED (inverted logic or disable in config) |
| GPIO0-1-2-3-5-6-7 | Reserved for future: temperature/humidity sensor, OLED, relay/gas valve |

**Required hardware wiring for reed switch (wire > 15 cm):**

- External pull-up resistor 4.7–10 kΩ between GPIO4 and 3.3V (do not rely only on weak internal INPUT_PULLUP)
- Ceramic capacitor 100 nF (0.1 µF) between GPIO4 and GND
- Wire to reed switch — twisted pair (twisted wires)

## Development Environment & Project Structure (VS Code + PlatformIO)

```
Meter-Reed-ESP32C3/
├── platformio.ini      # Build configuration
├── include/
│   └── config.h        # Default constants (pins, timings, default topic)
├── src/
│   ├── main.cpp        # Entry point, non-blocking loop()
│   ├── reed_fsm.h/.cpp # Finite state machine anti-debounce and pulse counting
│   ├── storage.h/.cpp  # NVS (Preferences) work with Flash wear protection
│   ├── mqtt_ha.h/.cpp  # MQTT client, LWT, publication and HA MQTT Discovery
│   └── web_ui.h        # Built-in standalone HTML/CSS/JS (PROGMEM / gzip)
├── README.md           # Connection schema, quick start and topic map
└── min_spiffs.csv      # Section table (reserve for OTA and web interface)
```

### platformio.ini Parameters

```
[env:esp32c3]
platform = espressif32
board = esp32-c3-devkitm-1
framework = arduino

build_flags =
    -D ARDUINO_USB_MODE=1
    -D ARDUINO_USB_CDC_ON_BOOT=1

lib_deps =
    knolleary/PubSubClient
    bblanchon/ArduinoJson
    tzapu/WiFiManager

upload_speed = 921600
monitor_speed = 115200
```

### Build Flags

- `-D ARDUINO_USB_MODE=1`
- `-D ARDUINO_USB_CDC_ON_BOOT=1`

### Libraries (lib_deps)

- `knolleary/PubSubClient` (MQTT)
- `bblanchon/ArduinoJson` (JSON for API and HA Discovery)
- `tzapu/WiFiManager` (initial Wi-Fi setup without flashing passwords)
- *(Optional)* built-in WebServer.h / ESPAsyncWebServer for Web UI and REST API.

## Reed Switch Filtering Logic (Hard FSM without delay())

Use only polling in loop() (no hardware attachInterrupt directly for counter!).

**ReedState Finite State Machine:**

| State | Description |
|-------|-------------|
| `STARTUP_HOLD` | First 3000ms after boot - line state ignored |
| `IDLE_OPEN` | Stable HIGH (reed open). Waits for transition to LOW |
| `DEBOUNCE_CLOSE` | LOW fixed. If line stays LOW >= debounceCloseMs (default 150ms): |
| | - Check millis() - lastPulseTime >= minPulseIntervalMs (default 1500ms) |
| | - If interval passed → +1 pulse, update lastPulseTime, transition to HELD_CLOSED |
| | - If line returned to HIGH sooner → increment glitchesFiltered++, return to IDLE_OPEN |
| `HELD_CLOSED` | Stable LOW (protection against magnet staying directly over reed - counter does NOT tick repeatedly, even if reed is closed for hours) |
| `DEBOUNCE_OPEN` | FIXED HIGH. If line stays HIGH >= debounceOpenMs (default 250ms) → transition to IDLE_OPEN. |
| | - If transition back to LOW → glitchesFiltered++, return to HELD_CLOSED |

## Data Storage & Recovery (NVS)

Use Preferences (namespace `meter_gas`).

**What to store:**

- `total_m3` (double) or `base_m3` + `pulse_count` (uint64_t)
- `pulse_weight` (double, default 0.01)
- Anti-debounce parameters (db_close, db_open, min_int)
- MQTT settings (host, port, user, pass, topic_prefix)

**Careful Flash write:**

- Do NOT write counter every 0.01 m³, only when any condition met:
  - >= 10 new pulses accumulated (0.1 m³)
  - >= 10 minutes since last write, and value changed
  - User pressed "Save" or "Calibration" in Web UI

## Network, MQTT and Home Assistant Discovery

**Wi-Fi:**

- On first start (or holding BOOT 5s) Access Point ESP32C3-GasMeter (192.168.4.1, timeout 180s)
- Non-blocking auto-reconnect to Wi-Fi and MQTT in loop() (retry interval 5-10s) so pulse counting is not interrupted even when router fails
- Client ID: unique based on MAC address (gas-meter-<MAC>)

**LWT (Last Will and Testament):**
- Topic: <prefix>/status, values: online / offline (retain: true)

**Topics (default prefix: shaman/gas):**

| Topic | Description |
|-------|-------------|
| `shaman/gas/value` | Current readings in m³ (retain: true, format 1234.56) |
| `shaman/gas/pulses` | Total counted pulses |
| `shaman/gas/reed` | Current physical reed state (ON / OFF) |
| `shaman/gas/glitches` | Number of filtered anomalies |
| `shaman/gas/rssi` | Wi-Fi signal level (dBm) |

**MQTT Discovery (Home Assistant):**
- Publish configuration upon broker connection to `homeassistant/sensor/<device_id>_gas/config`:
  - `device_class: "gas"`
  - `state_class: "total_increasing"`
  - `unit_of_measurement: "m³"`
  - `value_template: "{{ value | float }}"`
- *(Optional)* separate binary_sensor for reed state and diagnostic sensors for glitches and rssi

## Web Interface & REST API

**UI Style:** Single compact screen without vertical scrolling (mobile format), dark theme, high contrast, large digits.

**Main screen display:**

- **Large:** Current readings (1234.56 m³)
- **Real-time indicators:** Reed switch status (OPEN/CLOSED), Wi-Fi RSSI, MQTT status
- **Small:** Total pulses, filtered glitches (glitches), uptime
- **Quick action buttons:** "+1 test", "Clear glitches", "Settings" (modal window)

**REST API:**

| Method | Endpoint | Description |
|--------|----------|-------------|
| GET | `/api/status` | JSON with current readings, reed state, glitches, rssi, uptime, MQTT status |
| GET | `/api/settings` | Current anti-debounce settings, pulse price and MQTT |
| POST | `/api/settings` | Save settings to NVS (no need to re-flash) |
| POST | `/api/calibrate` | Manual setting of current m³ (under real dial) with immediate NVS write and MQTT publication |
| POST | `/api/test-pulse` | Emulate +1 pulse for Home Assistant testing |
| POST | `/api/reset-glitches` | Reset glitch counter |

## Acceptance Criteria (Testing Checklist)

**Debounce test:** Quickly click/pinch GPIO4 → GND 5-10 times in 1 second. Exactly 1 pulse should be counted, rest go to glitchesFiltered.

**Stickiness test:** Connect GPIO4 to GND and hold for 1 minute. Readings should increase by +0.01 m³ once and not grow further.

**Power test:** Reconnect USB power. Readings must be preserved (force save or wait NVS cycle) and restore in Web UI and HA.

**Autonomy test:** Turn off Wi-Fi router, make 3 reed switch activations, turn router on. After reconnect to MQTT, actual total value should be sent.

## Quick Start

1. Connect hardware per schema
2. Build and upload via PlatformIO
3. On first start, AP "ESP32C3-GasMeter" appears - connect and go to 192.168.4.1
4. Configure Wi-Fi and MQTT settings via Web UI
5. Device appears in Home Assistant automatically via MQTT Discovery