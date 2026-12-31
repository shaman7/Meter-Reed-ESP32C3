/*
 * storage.cpp - NVS (Preferences) storage with Flash wear protection
 */

#include "storage.h"
#include <Preferences.h>
#include <string.h>

static Preferences nvs_st;

// Runtime counters & calibration (single source of truth)
static uint64_t      s_pulse_count     = 0;
static double        s_base_m3         = 0.0;
static uint32_t      s_glitches        = 0;
static unsigned long s_last_save_ms    = 0;
static uint64_t      s_last_save_pulse = 0;
static bool          s_dirty           = false;

// Runtime settings
static meter_settings_t s_settings;

static void copy_str_safe(char *dst, size_t dst_size, const char *src) {
    if (dst_size == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    strncpy(dst, src, dst_size - 1);
    dst[dst_size - 1] = '\0';
}

static void trim_trailing_slashes(char *path) {
    size_t len = strlen(path);
    while (len > 0 && path[len - 1] == '/') {
        path[--len] = '\0';
    }
}

static void set_default_settings(void) {
    s_settings.pulse_weight = PULSE_WEIGHT_DEFAULT;
    s_settings.db_close_ms  = DEBOUNCE_CLOSE_MS;
    s_settings.db_open_ms   = DEBOUNCE_OPEN_MS;
    s_settings.min_pulse_ms = MIN_PULSE_INTERVAL_MS;
    copy_str_safe(s_settings.mqtt_host,   sizeof(s_settings.mqtt_host),   DEFAULT_MQTT_HOST);
    s_settings.mqtt_port = DEFAULT_MQTT_PORT;
    copy_str_safe(s_settings.mqtt_user,   sizeof(s_settings.mqtt_user),   DEFAULT_MQTT_USER);
    copy_str_safe(s_settings.mqtt_pass,   sizeof(s_settings.mqtt_pass),   DEFAULT_MQTT_PASS);
    copy_str_safe(s_settings.mqtt_prefix, sizeof(s_settings.mqtt_prefix), DEFAULT_MQTT_PREFIX);
}

void storage_init(void) {
    set_default_settings();

    // readOnly = true for reading
    if (nvs_st.begin(NVS_NAMESPACE, true)) {
        s_pulse_count = nvs_st.getULong64("pulse_count", 0);
        s_base_m3     = nvs_st.getDouble("base_m3", 0.0);
        s_glitches    = nvs_st.getUInt("glitches", 0);

        s_settings.pulse_weight = nvs_st.getDouble("pulse_weight", PULSE_WEIGHT_DEFAULT);
        s_settings.db_close_ms  = nvs_st.getUInt("db_close", DEBOUNCE_CLOSE_MS);
        s_settings.db_open_ms   = nvs_st.getUInt("db_open", DEBOUNCE_OPEN_MS);
        s_settings.min_pulse_ms = nvs_st.getUInt("min_int", MIN_PULSE_INTERVAL_MS);

        String host   = nvs_st.getString("mqtt_host", DEFAULT_MQTT_HOST);
        String user   = nvs_st.getString("mqtt_user", DEFAULT_MQTT_USER);
        String pass   = nvs_st.getString("mqtt_pass", DEFAULT_MQTT_PASS);
        String prefix = nvs_st.getString("mqtt_prefix", DEFAULT_MQTT_PREFIX);
        s_settings.mqtt_port = nvs_st.getUShort("mqtt_port", DEFAULT_MQTT_PORT);

        copy_str_safe(s_settings.mqtt_host,   sizeof(s_settings.mqtt_host),   host.c_str());
        copy_str_safe(s_settings.mqtt_user,   sizeof(s_settings.mqtt_user),   user.c_str());
        copy_str_safe(s_settings.mqtt_pass,   sizeof(s_settings.mqtt_pass),   pass.c_str());
        copy_str_safe(s_settings.mqtt_prefix, sizeof(s_settings.mqtt_prefix), prefix.c_str());

        nvs_st.end();
    }

    // Sanity guards for stored values
    if (s_settings.pulse_weight <= 0.0 || s_settings.pulse_weight > 100.0) {
        s_settings.pulse_weight = PULSE_WEIGHT_DEFAULT;
    }
    if (s_settings.mqtt_port == 0) {
        s_settings.mqtt_port = DEFAULT_MQTT_PORT;
    }
    if (s_settings.mqtt_prefix[0] == '\0') {
        copy_str_safe(s_settings.mqtt_prefix, sizeof(s_settings.mqtt_prefix), DEFAULT_MQTT_PREFIX);
    }
    trim_trailing_slashes(s_settings.mqtt_prefix);

    s_last_save_ms    = millis();
    s_last_save_pulse = s_pulse_count;
    s_dirty           = false;
}

void storage_save(void) {
    // readOnly = false for writing
    if (!nvs_st.begin(NVS_NAMESPACE, false)) {
        return;
    }
    nvs_st.putULong64("pulse_count", s_pulse_count);
    nvs_st.putDouble("base_m3", s_base_m3);
    nvs_st.putUInt("glitches", s_glitches);
    nvs_st.end();

    s_last_save_ms    = millis();
    s_last_save_pulse = s_pulse_count;
    s_dirty           = false;
}

void storage_save_settings(void) {
    // readOnly = false for writing
    if (!nvs_st.begin(NVS_NAMESPACE, false)) {
        return;
    }
    nvs_st.putDouble("pulse_weight", s_settings.pulse_weight);
    nvs_st.putUInt("db_close", s_settings.db_close_ms);
    nvs_st.putUInt("db_open", s_settings.db_open_ms);
    nvs_st.putUInt("min_int", s_settings.min_pulse_ms);
    nvs_st.putString("mqtt_host", s_settings.mqtt_host);
    nvs_st.putUShort("mqtt_port", s_settings.mqtt_port);
    nvs_st.putString("mqtt_user", s_settings.mqtt_user);
    nvs_st.putString("mqtt_pass", s_settings.mqtt_pass);
    nvs_st.putString("mqtt_prefix", s_settings.mqtt_prefix);
    nvs_st.end();
}

void storage_tick(unsigned long now_ms) {
    uint64_t new_pulses = s_pulse_count - s_last_save_pulse;
    bool pulse_threshold = (new_pulses >= FLASH_WRITE_PULSE_COUNT);
    bool time_threshold  = s_dirty && ((now_ms - s_last_save_ms) >= ((unsigned long)FLASH_WRITE_INTERVAL_MIN * 60000UL));

    if (pulse_threshold || time_threshold) {
        storage_save();
    }
}

void storage_load(gas_storage_t *storage) {
    if (!storage) return;
    storage->pulse_count  = s_pulse_count;
    storage->base_m3      = s_base_m3;
    storage->pulse_weight = s_settings.pulse_weight;
    storage->glitches     = s_glitches;
    storage->last_save_ms = s_last_save_ms;
}

const meter_settings_t* storage_get_settings(void) {
    return &s_settings;
}

void storage_set_settings(const meter_settings_t *settings) {
    if (!settings) return;

    // Keep total reading unchanged if pulse weight changes
    double current_total = storage_get_total_m3();

    if (settings->pulse_weight > 0.0 && settings->pulse_weight <= 100.0) {
        s_settings.pulse_weight = settings->pulse_weight;
    }
    s_settings.db_close_ms  = (settings->db_close_ms  >= 10)  ? settings->db_close_ms  : DEBOUNCE_CLOSE_MS;
    s_settings.db_open_ms   = (settings->db_open_ms   >= 10)  ? settings->db_open_ms   : DEBOUNCE_OPEN_MS;
    s_settings.min_pulse_ms = (settings->min_pulse_ms >= 100) ? settings->min_pulse_ms : MIN_PULSE_INTERVAL_MS;

    copy_str_safe(s_settings.mqtt_host,   sizeof(s_settings.mqtt_host),   settings->mqtt_host);
    s_settings.mqtt_port = (settings->mqtt_port > 0) ? settings->mqtt_port : DEFAULT_MQTT_PORT;
    copy_str_safe(s_settings.mqtt_user,   sizeof(s_settings.mqtt_user),   settings->mqtt_user);
    copy_str_safe(s_settings.mqtt_pass,   sizeof(s_settings.mqtt_pass),   settings->mqtt_pass);
    copy_str_safe(s_settings.mqtt_prefix, sizeof(s_settings.mqtt_prefix),
                  settings->mqtt_prefix[0] ? settings->mqtt_prefix : DEFAULT_MQTT_PREFIX);
    trim_trailing_slashes(s_settings.mqtt_prefix);

    s_base_m3 = current_total - ((double)s_pulse_count * s_settings.pulse_weight);
    storage_save_settings();
    storage_save();
}

double storage_get_total_m3(void) {
    return s_base_m3 + ((double)s_pulse_count * s_settings.pulse_weight);
}

void storage_set_total_m3(double target_m3) {
    s_base_m3 = target_m3 - ((double)s_pulse_count * s_settings.pulse_weight);
    storage_save();
}

double storage_get_base_m3(void) {
    return s_base_m3;
}

void storage_set_base_m3(double m3) {
    s_base_m3 = m3;
    storage_save();
}

double storage_get_pulse_weight(void) {
    return s_settings.pulse_weight;
}

void storage_set_pulse_weight(double weight) {
    if (weight <= 0.0 || weight > 100.0) return;
    double current_total = storage_get_total_m3();
    s_settings.pulse_weight = weight;
    s_base_m3 = current_total - ((double)s_pulse_count * s_settings.pulse_weight);
    storage_save_settings();
    storage_save();
}

uint64_t storage_get_pulse_count(void) {
    return s_pulse_count;
}

void storage_increment_pulse(void) {
    s_pulse_count++;
    s_dirty = true;
    if (s_pulse_count - s_last_save_pulse >= FLASH_WRITE_PULSE_COUNT) {
        storage_save();
    }
}

uint32_t storage_get_glitches(void) {
    return s_glitches;
}

void storage_increment_glitch(void) {
    s_glitches++;
}

void storage_reset_glitches(void) {
    s_glitches = 0;
    storage_save();
}
