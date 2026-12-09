#pragma once
// Wavetable synth - no ESP32 code here, so it can be tested on a PC.
#include <stdint.h>

void synth_init(float sample_rate);

// Start (or re-strike) a note
void synth_note_on(int midi_note);

// Fill `frames` stereo frames (L,R,L,R...) of 16-bit audio
void synth_render(int16_t *stereo_out, int frames);
