/*
 * reed_fsm.h - Reed switch Finite State Machine for debouncing
 * Hard FSM without delay() - polling only in loop()
 * No direct hardware attachInterrupt for counter!
 */

#ifndef REED_FSM_H
#define REED_FSM_H

#include <Arduino.h>
#include <stdint.h>
#include "config.h"

// Reed switch FSM states
typedef enum {
    REED_STATE_STARTUP_HOLD,   // First STARTUP_HOLD_MS after boot - ignore line
    REED_STATE_IDLE_OPEN,      // Stable HIGH (reed open)
    REED_STATE_DEBOUNCE_CLOSE, // LOW detected - verifying debounceCloseMs
    REED_STATE_HELD_CLOSED,    // Stable LOW - magnet over reed, no counting
    REED_STATE_DEBOUNCE_OPEN   // HIGH detected - verifying debounceOpenMs
} reed_state_t;

// Initialize FSM (call once in setup() after pinMode)
void reed_fsm_init(void);

// Poll FSM (call every loop() iteration).
// Returns true exactly once when a valid pulse is registered.
bool reed_fsm_poll(unsigned long now_ms, bool *glitch_detected = nullptr);

// Current internal FSM state string (for diagnostics)
const char* reed_fsm_get_state_str(void);

// Logical reed contact state ("ON" when closed, "OFF" when open)
bool reed_fsm_is_closed(void);
const char* reed_fsm_get_reed_str(void);

// Current FSM state enum
reed_state_t reed_fsm_get_state(void);

#endif // REED_FSM_H
