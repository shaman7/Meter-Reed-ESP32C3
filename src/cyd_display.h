#pragma once

#include <Arduino.h>

// CYD-only TFT status display. Other targets compile without TFT dependencies.
void cyd_display_begin(void);
void cyd_display_update(unsigned long now_ms);
