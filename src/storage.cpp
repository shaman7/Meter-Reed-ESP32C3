/*
 * storage.cpp - NVS (Preferences) storage with Flash wear protection
 */

#include "storage.h"
#include <Preferences.h>
#include <string.h>
#include <math.h>

static Preferences nvs_st;

// Runtime counters & calibration (single source of truth)
static uint64_t      s_pulse_count     = 0;
static double        s_base_m3         = 0.0;
static uint32_t      s_glitches        = 0;
static unsigned long s_last_save_ms    = 0;
static unsigned long s_last_save_attempt_ms = 0;
static uint64_t      s_last_save_pulse = 0;
static bool          s_dirty           = false;
static bool          s_settings_dirty  = false;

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

/*
 * Preferences::putString() returns 0 for an empty string.
 * Treat an empty optional MQTT field as a request to remove its key,
 * not as a failed write.
 */
static bool put_string_or_remove(const char *key, const char *value) {
    if (!value || value[0] == '\0') {
        return !nvs_st.isKey(key) || nvs_st.remove(key);
    }
    return nvs_st.putString(key, value) > 0;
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
    if (!isfinite(s_settings.pulse_weight) || s_settings.pulse_weight < 0.001 || s_settings.pulse_weight > 100.0) s_settings.pulse_weight = PULSE_WEIGHT_DEFAULT;
    if (s_settings.db_close_ms < 10 || s_settings.db_close_ms > 5000) s_settings.db_close_ms = DEBOUNCE_CLOSE_MS;
    if (s_settings.db_open_ms < 10 || s_settings.db_open_ms > 5000) s_settings.db_open_ms = DEBOUNCE_OPEN_MS;
    if (s_settings.min_pulse_ms < 100 || s_settings.min_pulse_ms > 600000) s_settings.min_pulse_ms = MIN_PULSE_INTERVAL_MS;
    if (s_settings.mqtt_port == 0) {
        s_settings.mqtt_port = DEFAULT_MQTT_PORT;
    }
    if (s_settings.mqtt_prefix[0] == '\0') {
        copy_str_safe(s_settings.mqtt_prefix, sizeof(s_settings.mqtt_prefix), DEFAULT_MQTT_PREFIX);
    }
    trim_trailing_slashes(s_settings.mqtt_prefix);

    s_last_save_ms    = millis();
    s_last_save_attempt_ms = s_last_save_ms;
    s_last_save_pulse = s_pulse_count;
    s_dirty           = false;
    s_settings_dirty  = false;
}

bool storage_save(void) {
    if (!nvs_st.begin(NVS_NAMESPACE, false)) { s_dirty = true; return false;}
    bool ok = true;
    ok = (nvs_st.putULong64("pulse_count", s_pulse_count) > 0) && ok;
    ok = (nvs_st.putDouble("base_m3", s_base_m3) > 0) && ok;
    ok = (nvs_st.putUInt("glitches", s_glitches) > 0) && ok;
    nvs_st.end();
    if (ok) {
        s_last_save_ms = millis();
        s_last_save_pulse = s_pulse_count;
        s_dirty = false;
    } else {
        s_dirty = true;
        Serial.println(F("NVS: не удалось сохранить показания"));
    }
    return ok;
}

bool storage_save_settings(void) {
    if (!nvs_st.begin(NVS_NAMESPACE, false)) { s_settings_dirty = true; return false;}
    bool ok = true;
    ok = (nvs_st.putDouble("pulse_weight", s_settings.pulse_weight) > 0) && ok;
    ok = (nvs_st.putUInt("db_close", s_settings.db_close_ms) > 0) && ok;
    ok = (nvs_st.putUInt("db_open", s_settings.db_open_ms) > 0) && ok;
    ok = (nvs_st.putUInt("min_int", s_settings.min_pulse_ms) > 0) && ok;
    ok = put_string_or_remove("mqtt_host", s_settings.mqtt_host) && ok;
    ok = (nvs_st.putUShort("mqtt_port", s_settings.mqtt_port) > 0) && ok;
    ok = put_string_or_remove("mqtt_user", s_settings.mqtt_user) && ok;
    ok = put_string_or_remove("mqtt_pass", s_settings.mqtt_pass) && ok;
    ok = (nvs_st.putString("mqtt_prefix", s_settings.mqtt_prefix) > 0) && ok;
    nvs_st.end();
    s_settings_dirty = !ok;
    if (!ok) Serial.println(F("NVS: не удалось сохранить настройки"));
    return ok;
}

void storage_tick(unsigned long now_ms) {
    uint64_t new_pulses = s_pulse_count - s_last_save_pulse;
    bool pulse_threshold = (new_pulses >= FLASH_WRITE_PULSE_COUNT) &&
                            ((now_ms - s_last_save_attempt_ms) >= 60000UL);
    bool time_threshold  = (s_dirty || s_settings_dirty) && ((now_ms - s_last_save_ms) >= ((unsigned long)FLASH_WRITE_INTERVAL_MIN * 60000UL));

    if (pulse_threshold || time_threshold) {
        storage_save();
        if (s_settings_dirty) storage_save_settings();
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

bool storage_set_settings(const meter_settings_t *settings) {
    if (!settings || !isfinite(settings->pulse_weight) ||
        settings->pulse_weight < 0.001 || settings->pulse_weight > 100.0 ||
        settings->db_close_ms < 10 || settings->db_close_ms > 5000 ||
        settings->db_open_ms < 10 || settings->db_open_ms > 5000 ||
        settings->min_pulse_ms < 100 || settings->min_pulse_ms > 600000 ||
        settings->mqtt_port == 0 ||
        !memchr(settings->mqtt_host, 0, sizeof(settings->mqtt_host)) ||
        !memchr(settings->mqtt_user, 0, sizeof(settings->mqtt_user)) ||
        !memchr(settings->mqtt_pass, 0, sizeof(settings->mqtt_pass)) ||
        !memchr(settings->mqtt_prefix, 0, sizeof(settings->mqtt_prefix))) return false;

    meter_settings_t previous = s_settings;
    const double previous_base = s_base_m3;
    const double current_total = storage_get_total_m3();
    s_settings = *settings;
    if (s_settings.mqtt_prefix[0] == 0) copy_str_safe(s_settings.mqtt_prefix, sizeof(s_settings.mqtt_prefix), DEFAULT_MQTT_PREFIX);
    trim_trailing_slashes(s_settings.mqtt_prefix);
    if (s_settings.mqtt_prefix[0] == 0) { s_settings = previous; return false; }
    s_base_m3 = current_total - ((double)s_pulse_count * s_settings.pulse_weight);
    if (!storage_save_settings() || !storage_save()) {
        s_settings = previous;
        s_base_m3 = previous_base;
        storage_save_settings();
        s_dirty = true;
        return false;
    }
    return true;
}

double storage_get_total_m3(void) {
    return s_base_m3 + ((double)s_pulse_count * s_settings.pulse_weight);
}

bool storage_set_total_m3(double target_m3) {
    if (!isfinite(target_m3) || target_m3 < 0.0 || target_m3 > 1000000000.0) return false;
    const double previous_base = s_base_m3;
    s_base_m3 = target_m3 - ((double)s_pulse_count * s_settings.pulse_weight);
    if (!storage_save()) { s_base_m3 = previous_base; s_dirty = true; return false; }
    return true;
}

double storage_get_base_m3(void) {
    return s_base_m3;
}

void storage_set_base_m3(double m3) {
    if (!isfinite(m3)) return;
    s_base_m3 = m3;
    s_dirty = true;
    storage_save();
}

double storage_get_pulse_weight(void) {
    return s_settings.pulse_weight;
}

void storage_set_pulse_weight(double weight) {
    if (!isfinite(weight) || weight < 0.001 || weight > 100.0) return;
    meter_settings_t updated = s_settings;
    updated.pulse_weight = weight;
    storage_set_settings(&updated);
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
    if (s_glitches < UINT32_MAX) s_glitches++;
    s_dirty = true;
}

void storage_reset_glitches(void) {
    s_glitches = 0;
    s_dirty = true;
    storage_save();
}
