/*
 * reed_fsm.cpp - Reed switch Finite State Machine for debouncing
 * Hard FSM without delay() - polling only in loop()
 * No direct hardware attachInterrupt for counter!
 */

#include "reed_fsm.h"
#include "storage.h"

typedef struct {
    reed_state_t  state;
    unsigned long state_start_ms;
    unsigned long debounce_start_ms;
    unsigned long last_pulse_ms;
    bool          has_pulse;
} reed_fsm_context_t;

static reed_fsm_context_t ctx;

void reed_fsm_init(void) {
    ctx.state             = REED_STATE_STARTUP_HOLD;
    ctx.state_start_ms    = millis();
    ctx.debounce_start_ms = 0;
    ctx.last_pulse_ms     = 0;
    ctx.has_pulse         = false;
}

bool reed_fsm_poll(unsigned long now_ms, bool *glitch_detected) {
    bool pulse_event = false;
    if (glitch_detected) *glitch_detected = false;

    const meter_settings_t *cfg = storage_get_settings();
    const uint32_t db_close_ms  = cfg->db_close_ms;
    const uint32_t db_open_ms   = cfg->db_open_ms;
    const uint32_t min_pulse_ms = cfg->min_pulse_ms;

    // INPUT_PULLUP / external pull-up: LOW = reed closed (magnet present), HIGH = open
    const int level = digitalRead(REED_PIN);

    switch (ctx.state) {
        case REED_STATE_STARTUP_HOLD:
            // Ignore line transitions during startup stabilization window
            if ((now_ms - ctx.state_start_ms) >= STARTUP_HOLD_MS) {
                // If magnet is already sitting over the reed at boot, start in HELD_CLOSED
                // so it does NOT create a spurious pulse after power loss.
                ctx.state = (level == LOW) ? REED_STATE_HELD_CLOSED : REED_STATE_IDLE_OPEN;
            }
            break;

        case REED_STATE_IDLE_OPEN:
            if (level == LOW) {
                ctx.state = REED_STATE_DEBOUNCE_CLOSE;
                ctx.debounce_start_ms = now_ms;
            }
            break;

        case REED_STATE_DEBOUNCE_CLOSE:
            if (level == LOW) {
                if ((now_ms - ctx.debounce_start_ms) >= db_close_ms) {
                    const bool interval_ok = !ctx.has_pulse || ((now_ms - ctx.last_pulse_ms) >= min_pulse_ms);
                    if (interval_ok) {
                        ctx.has_pulse     = true;
                        ctx.last_pulse_ms = now_ms;
                        pulse_event       = true;
                    } else {
                        if (glitch_detected) *glitch_detected = true;
                    }
                    // Transition to HELD_CLOSED either way so a held magnet never re-triggers
                    ctx.state = REED_STATE_HELD_CLOSED;
                }
            } else {
                // Line bounced back HIGH before debounceCloseMs elapsed
                if (glitch_detected) *glitch_detected = true;
                ctx.state = REED_STATE_IDLE_OPEN;
            }
            break;

        case REED_STATE_HELD_CLOSED:
            // Magnet stays over reed - never count again while LOW
            if (level == HIGH) {
                ctx.state = REED_STATE_DEBOUNCE_OPEN;
                ctx.debounce_start_ms = now_ms;
            }
            break;

        case REED_STATE_DEBOUNCE_OPEN:
            if (level == HIGH) {
                if ((now_ms - ctx.debounce_start_ms) >= db_open_ms) {
                    ctx.state = REED_STATE_IDLE_OPEN;
                }
            } else {
                // Line bounced back LOW before debounceOpenMs elapsed
                if (glitch_detected) *glitch_detected = true;
                ctx.state = REED_STATE_HELD_CLOSED;
            }
            break;
    }

    return pulse_event;
}

const char* reed_fsm_get_state_str(void) {
    switch (ctx.state) {
        case REED_STATE_STARTUP_HOLD:   return "STARTUP_HOLD";
        case REED_STATE_IDLE_OPEN:      return "IDLE_OPEN";
        case REED_STATE_DEBOUNCE_CLOSE: return "DEBOUNCE_CLOSE";
        case REED_STATE_HELD_CLOSED:    return "HELD_CLOSED";
        case REED_STATE_DEBOUNCE_OPEN:  return "DEBOUNCE_OPEN";
        default:                        return "UNKNOWN";
    }
}

bool reed_fsm_is_closed(void) {
    return (ctx.state == REED_STATE_HELD_CLOSED || ctx.state == REED_STATE_DEBOUNCE_OPEN);
}

const char* reed_fsm_get_reed_str(void) {
    return reed_fsm_is_closed() ? REED_CLOSED : REED_OPEN;
}

reed_state_t reed_fsm_get_state(void) {
    return ctx.state;
}
