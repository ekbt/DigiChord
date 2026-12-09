#pragma once
// DigiChord sound presets. Edit sounds.c to change them or add your own.

#define SOUND_HARMONICS 8

typedef struct {
    const char *name;

    // Loudness of harmonics 1..8 (1 = the note itself, 2 = an octave up, ...).
    // "bright" is the tone right when the note is struck,
    // "mellow" is the tone it settles into as it rings out.
    float bright[SOUND_HARMONICS];
    float mellow[SOUND_HARMONICS];

    float attack_ms;      // fade-in time. 1-3 = plucked, 100+ = soft pad
    float decay_sec;      // how long until the note has faded out completely
    float tone_sec;       // how fast "bright" turns into "mellow"
    float detune_cents;   // 0 = one oscillator; 5-15 = two slightly detuned ones (thick, chorus-like)
    float vibrato_hz;     // wobble speed, 0 = off
    float vibrato_cents;  // wobble depth
    float gain;           // volume of this sound, 1.0 = normal
} sound_preset_t;

extern const sound_preset_t SOUND_PRESETS[];
extern const int SOUND_PRESET_COUNT;
