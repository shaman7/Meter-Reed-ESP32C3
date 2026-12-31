/*
 * mqtt_ha.h - MQTT client, LWT, telemetry publication, and HA MQTT Discovery
 */

#ifndef MQTT_HA_H
#define MQTT_HA_H

#include <Arduino.h>
#include <stdint.h>
#include "config.h"

// Initialize MQTT client and build unique device ID from MAC
void mqtt_ha_init(void);

// Re-apply MQTT server/prefix settings after config update
void mqtt_ha_reconfigure(void);

// Non-blocking MQTT polling (call every loop() iteration)
void mqtt_ha_poll(unsigned long now_ms);

// Publish current state immediately (if connected)
void mqtt_ha_publish_state(void);

// Publish only reed state immediately (if connected)
void mqtt_ha_publish_reed(void);

// Publish Home Assistant MQTT Discovery configs (retained)
void mqtt_ha_publish_discovery(void);

// Status helpers
bool mqtt_ha_is_connected(void);
bool mqtt_ha_is_configured(void);
const char* mqtt_ha_get_client_id(void);
int32_t mqtt_ha_get_rssi(void);

#endif // MQTT_HA_H
