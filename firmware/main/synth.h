#pragma once
// Wavetable synth - no ESP32 code here, so it also runs in the online emulator.
#include <stdint.h>

void synth_init(float sample_rate);

// Start (or re-strike) a note
void synth_note_on(int midi_note);

// Fill `frames` stereo frames (L,R,L,R...) of 16-bit audio
void synth_render(int16_t *stereo_out, int frames);

// Instrument sounds (see sounds.c)
void synth_set_sound(int index);      // notes already ringing fade out with the old sound's shape
int synth_get_sound(void);
int synth_sound_count(void);
int synth_active_voices(void);           // notes ringing right now (for debugging)
const char *synth_sound_name(int index);
