#pragma once
#include "chords.h"

void chord_buttons_init(void);
void chord_buttons_task(void *arg);

// The chord the strum plate should play right now (safe to call from any task)
chord_t chord_buttons_current(void);
