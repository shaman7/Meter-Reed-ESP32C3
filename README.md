# Meter-Reed-ESP32C3

**ESP32-C3 gas-meter pulse counter** with a reed-switch input, persistent cumulative reading, local web interface, MQTT telemetry and Home Assistant MQTT Discovery.

> Firmware version: **2.0.0** · Status: development / hardware validation required

## Features

- Polling-based reed-switch finite-state machine (FSM); no blocking delays in the counting path.
- Separate close/open debounce intervals and minimum interval between accepted pulses.
- Cumulative volume calculated from pulse count and configurable pulse weight.
- NVS storage with batched writes to reduce flash wear.
- Wi-Fi setup portal and local web UI.
- MQTT state, availability (LWT), diagnostics and Home Assistant Discovery.
- REST endpoints for status, settings, calibration and test pulses.

The filter rejects short contact transitions and pulses that violate the configured interval. **No software filter can guarantee 100% rejection of electrical interference**; wiring and input conditioning remain important.

## Hardware

| Item | Configuration |
|---|---|
| MCU | ESP32-C3 Mini, 4 MB flash |
| Framework | Arduino / PlatformIO |
| Supply | Stable 5 V, always powered |
| Input | Dry-contact reed switch, active LOW |
| GPIO4 | Reed switch input |
| GPIO9 | BOOT button; hold for 5 seconds to reset Wi-Fi credentials and open setup portal |
| GPIO8 | Status LED (board-dependent; can be disabled/configured) |

GPIO0–3, GPIO5–7 are currently unused and reserved for possible extensions.

### Reed-switch wiring

- Connect the reed switch between **GPIO4 and GND**.
- For cable runs longer than approximately 15 cm, use an external **4.7–10 kΩ pull-up** from GPIO4 to 3.3 V.
- Add a **100 nF ceramic capacitor** between GPIO4 and GND near the ESP32.
- Use a twisted pair for the reed-switch cable.
- Do not connect GPIO4 to 5 V.

The exact LED polarity and BOOT-button wiring depend on the ESP32-C3 Mini board revision. Verify the board schematic before connecting external circuitry.

## Project layout

```
Meter-Reed-ESP32C3/
├── platformio.ini
├── min_spiffs.csv
├── include/
│   └── config.h
└── src/
    ├── main.cpp
    ├── reed_fsm.h
    ├── reed_fsm.cpp
    ├── storage.h
    ├── storage.cpp
    ├── mqtt_ha.h
    ├── mqtt_ha.cpp
    └── web_ui.h
```

The web interface is currently embedded in firmware in `src/web_ui.h` (PROGMEM); it is **not** loaded from SPIFFS. The custom partition table provides two OTA app slots and a small SPIFFS partition for future use.

## Build configuration

PlatformIO environment: `esp32c3`

- Platform: `espressif32`
- Board: `esp32-c3-devkitm-1`
- Framework: `arduino`
- Monitor: **115200 baud**
- Upload speed: **921600 baud**
- USB CDC enabled for the serial monitor.

Dependencies declared in `platformio.ini`:

- PubSubClient
- ArduinoJson
- WiFiManager

ArduinoJson 7 API is used by the current source (`JsonDocument`). For reproducible builds, dependency and platform versions should be pinned before a release.

## Pulse counting

The reed input is sampled in the main loop. The FSM uses these states:

| State | Purpose |
|---|---|
| `STARTUP_HOLD` | Ignore input during the first 3 seconds after boot; if the contact is closed afterwards, enter `HELD_CLOSED` without counting |
| `IDLE_OPEN` | Wait for a LOW transition |
| `DEBOUNCE_CLOSE` | Require LOW to remain stable for the configured close debounce |
| `HELD_CLOSED` | Do not count again while the contact remains closed |
| `DEBOUNCE_OPEN` | Require HIGH to remain stable before re-arming |

Defaults in `include/config.h`:

| Parameter | Default |
|---|---:|
| Startup hold | 3000 ms |
| Close debounce | 150 ms |
| Open debounce | 250 ms |
| Minimum pulse interval | 1500 ms |
| Pulse weight | 0.01 m³/pulse |

The minimum interval is an additional plausibility filter; set it according to the meter's maximum possible pulse rate. An overly large value can discard legitimate pulses.

## Storage and power-loss behavior

Counters, calibration and settings are stored in ESP32 NVS (Preferences), namespace `meter_gas`.

The total reading is calculated as:

`total_m3 = base_m3 + pulse_count × pulse_weight`

To reduce flash wear, counter data is saved:
- after every 10 newly accepted pulses; or
- after 10 minutes when there are unsaved pulse changes; or
- immediately when calibration/settings actions require it.

**Power-loss limitation:** a sudden power cut can lose up to 9 pulses accumulated since the last save. At the default 0.01 m³/pulse, that is up to 0.09 m³. This is a deliberate flash-wear trade-off, not guaranteed zero-loss storage. If every pulse must survive an abrupt outage, the storage strategy or hardware must be changed and validated accordingly.

## Wi-Fi and web interface

On first setup, the device opens the Wi-Fi configuration portal:

- SSID: `ESP32C3-GasMeter`
- Address: `192.168.4.1`
- Portal timeout: 180 seconds

Holding BOOT for 5 seconds clears saved Wi-Fi credentials and starts the portal again.

The local web UI shows the current reading, reed state, MQTT state, RSSI, pulse count, filtered glitches and uptime. Settings allow calibration, pulse weight, debounce timing and MQTT configuration.

## REST API

All endpoints are served by the built-in WebServer on the device.

| Method | Endpoint | Purpose |
|---|---|---|
| GET | `/api/status` | Current reading, counters, reed/FSM state, RSSI, uptime and MQTT state |
| GET | `/api/settings` | Current pulse, debounce and MQTT settings |
| POST | `/api/settings` | Save settings |
| POST | `/api/calibrate` | Set the current meter reading; body: `{"value":1234.56}` |
| POST | `/api/test-pulse` | Add one test pulse |
| POST | `/api/reset-glitches` | Reset the diagnostic glitch counter |

The API is intended for a trusted local network. It currently has no authentication or TLS; do not expose it directly to the Internet.

## MQTT

Configure broker host, port, username, password and topic prefix in the web UI. The default prefix is `shaman/gas`.

| Topic | Payload |
|---|---|
| `<prefix>/status` | `online` / `offline` (retained; LWT) |
| `<prefix>/value` | Current total in m³ |
| `<prefix>/pulses` | Cumulative accepted pulse count |
| `<prefix>/reed` | `ON` / `OFF` |
| `<prefix>/glitches` | Filtered glitch count |
| `<prefix>/rssi` | Wi-Fi RSSI in dBm |

On connection, the device publishes Home Assistant MQTT Discovery configuration for:
- gas meter total (`device_class: gas`, `state_class: total_increasing`, m³);
- reed contact diagnostic binary sensor;
- pulse count, filtered glitches and Wi-Fi RSSI diagnostic sensors.

The device publishes retained state values. Use a unique topic prefix if multiple meters share the same broker.

## Validation checklist

Before relying on the readings, test on the actual board and meter:

1. **Debounce:** generate short contact transitions and verify that only stable closures are counted.
2. **Held contact:** hold GPIO4 LOW; exactly one pulse should be counted, with no repeat while held.
3. **Re-arm:** release the contact and verify that it becomes ready for the next pulse only after the open debounce interval.
4. **Persistence:** count pulses, wait for the save threshold, power-cycle and compare the restored reading.
5. **Power-loss window:** interrupt power before the save threshold and confirm the documented unsaved-pulse behavior.
6. **Network outage:** count pulses with Wi-Fi/MQTT unavailable; after reconnection, verify that the current cumulative value is published.
7. **Home Assistant:** confirm Discovery entities, availability and units.

## Current limitations

- No authentication or HTTPS on the local web interface/API.
- MQTT uses the plain TCP client configuration; TLS is not currently configured.
- Recent pulses may be lost on abrupt power failure before the next NVS save.
- GPIO assignments and onboard LED behavior must be checked against the exact board revision.
- Firmware build and hardware behavior must be verified before treating this version as production-ready.
