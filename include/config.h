/*
 * config.h - Default constants for Meter-Reed-ESP32C3
 * Gas Counter for natural gas meter using ESP32-C3
 */

#ifndef CONFIG_H
#define CONFIG_H

// Hardware-specific GPIO map. CYD uses its BOOT key and has no firmware LED.
// GPIO8 is internal Flash on classic ESP32 and must not be used as a GPIO.
#if defined(METER_BOARD_CYD)
#define REED_PIN 22             // CYD free GPIO22; reed switch to GND
#define BOOT_PIN 0              // CYD BOOT key; hold >5s to reset Wi-Fi
#define LED_PIN  (-1)           // No user LED on this profile
#define LED_ACTIVE_LOW 0
#define DEFAULT_AP_SSID "CYD-GasMeter"
#define DEVICE_NAME  "Gas-Meter-CYD"
#define DEVICE_MODEL "ESP32-2432S028R (CYD)"
#else
#define REED_PIN 4              // Gas meter reed switch input (to GND, external 4.7-10k pull-up + 100nF)
#define BOOT_PIN 9              // BOOT button (hold >5s for Wi-Fi reset/AP mode)
#define LED_PIN  8              // Built-in status LED (inverted logic on ESP32-C3 Mini)
#define LED_ACTIVE_LOW 1
#define DEFAULT_AP_SSID "ESP32C3-GasMeter"
#define DEVICE_NAME  "Gas-Meter-ESP32C3"
#define DEVICE_MODEL "ESP32-C3 Reed Counter"
#endif

// FSM Timing Parameters (in milliseconds)
#define STARTUP_HOLD_MS        3000    // Ignore line state for first 3s after boot
#define DEBOUNCE_CLOSE_MS      150     // Minimum LOW time to register close
#define DEBOUNCE_OPEN_MS       250     // Minimum HIGH time to register open
#define MIN_PULSE_INTERVAL_MS  1500    // Minimum time between pulses

// Gas pulse weight (m³ per pulse - configure based on your meter)
#define PULSE_WEIGHT_DEFAULT   0.01    // Default: 0.01 m³ per pulse

// NVS storage namespace
#define NVS_NAMESPACE "meter_gas"

// Wi-Fi AP / Config Portal defaults
#define DEFAULT_AP_TIMEOUT_S 180
#define BOOT_RESET_HOLD_MS   5000

// MQTT defaults
#define DEFAULT_MQTT_HOST   ""
#define DEFAULT_MQTT_PORT   1883
#define DEFAULT_MQTT_USER   ""
#define DEFAULT_MQTT_PASS   ""
#define DEFAULT_MQTT_PREFIX "shaman/gas"
#define MQTT_RECONNECT_MS   5000
#define MQTT_PUBLISH_MS     30000

// MQTT Topic suffixes (appended to topic prefix)
#define TOPIC_STATUS   "/status"
#define TOPIC_VALUE    "/value"
#define TOPIC_PULSES   "/pulses"
#define TOPIC_REED     "/reed"
#define TOPIC_GLITCHES "/glitches"
#define TOPIC_RSSI     "/rssi"

// Firmware metadata
#define FIRMWARE_VERSION "2.2.0"

// Status values
#define STATUS_ONLINE  "online"
#define STATUS_OFFLINE "offline"

// Reed switch states (for HA binary_sensor & UI)
#define REED_OPEN   "OFF"
#define REED_CLOSED "ON"

// Flash wear protection
#define FLASH_WRITE_INTERVAL_MIN 10    // Minimum minutes between time-based auto-saves
#define FLASH_WRITE_PULSE_COUNT  10    // Minimum pulses between count-based auto-saves

#endif // CONFIG_H
