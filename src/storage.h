/*
 * storage.h - NVS (Preferences) storage with Flash wear protection
 */

#ifndef STORAGE_H
#define STORAGE_H

#include <Arduino.h>
#include <stdint.h>
#include "config.h"

// Persistent runtime settings (editable via Web UI / REST API)
typedef struct {
    double   pulse_weight;      // m³ per pulse (default 0.01)
    uint32_t db_close_ms;       // Debounce close time (ms)
    uint32_t db_open_ms;        // Debounce open time (ms)
    uint32_t min_pulse_ms;      // Minimum interval between valid pulses (ms)
    char     mqtt_host[64];     // MQTT broker hostname or IP
    uint16_t mqtt_port;         // MQTT broker port
    char     mqtt_user[32];     // MQTT username (optional)
    char     mqtt_pass[64];     // MQTT password (optional)
    char     mqtt_prefix[48];   // MQTT topic prefix (e.g. "shaman/gas")
} meter_settings_t;

// Snapshot of stored counters and calibration
typedef struct {
    uint64_t pulse_count;       // Total counted pulses
    double   base_m3;           // Calibration offset (m³)
    double   pulse_weight;      // m³ per pulse
    uint32_t glitches;          // Filtered glitch count
    unsigned long last_save_ms; // Timestamp of last NVS write
} gas_storage_t;

// Initialize storage and load values from NVS
void storage_init(void);

// Force-save counters and calibration to NVS immediately
bool storage_save(void);

// Force-save settings to NVS immediately
bool storage_save_settings(void);

// Periodic wear-protection save check (call in loop())
void storage_tick(unsigned long now_ms);

// Get snapshot of counters
void storage_load(gas_storage_t *storage);

// Settings accessors
const meter_settings_t* storage_get_settings(void);
bool storage_set_settings(const meter_settings_t *settings);

// Volume & calibration
double storage_get_total_m3(void);
bool storage_set_total_m3(double target_m3);
double storage_get_base_m3(void);
void storage_set_base_m3(double m3);
double storage_get_pulse_weight(void);
void storage_set_pulse_weight(double weight);

// Pulses & glitches
uint64_t storage_get_pulse_count(void);
void storage_increment_pulse(void);
uint32_t storage_get_glitches(void);
void storage_increment_glitch(void);
void storage_reset_glitches(void);

#endif // STORAGE_H
