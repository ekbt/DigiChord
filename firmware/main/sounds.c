// =====================================================================
//  DigiChord sounds: change these, or copy one and make your own.
//
//  Real DigiChord: press the BOOT button on the ESP32 to switch sounds.
//  Online emulator: tap a sound under the display.
//
//  Quick recipe for a new sound:
//    plucked (harp, guitar)  -> attack 1-3 ms, short decay, fast tone_sec
//    held (organ, strings)   -> long decay, slow attack for pads
//    more harmonics          -> brighter, buzzier
//    only odd harmonics      -> hollow, clarinet / music-box feel
//    detune + vibrato        -> wide, 80s synth
// =====================================================================

#include "sounds.h"

const sound_preset_t SOUND_PRESETS[] = {
    {
        .name = "Harp",
        .bright = {1.00f, 0.50f, 0.30f, 0.15f, 0.08f, 0.00f, 0.00f, 0.00f},
        .mellow = {1.00f, 0.25f, 0.10f, 0.03f, 0.00f, 0.00f, 0.00f, 0.00f},
        .attack_ms = 2.0f, .decay_sec = 2.0f, .tone_sec = 0.6f,
        .detune_cents = 0.0f, .vibrato_hz = 0.0f, .vibrato_cents = 0.0f, .gain = 1.0f,
    },
    {
        .name = "Piano",
        .bright = {1.00f, 0.70f, 0.45f, 0.30f, 0.20f, 0.12f, 0.08f, 0.05f},
        .mellow = {1.00f, 0.30f, 0.10f, 0.04f, 0.00f, 0.00f, 0.00f, 0.00f},
        .attack_ms = 1.5f, .decay_sec = 3.5f, .tone_sec = 0.35f,
        .detune_cents = 3.0f, .vibrato_hz = 0.0f, .vibrato_cents = 0.0f, .gain = 0.9f,
    },
    {
        .name = "Guitar",
        .bright = {1.00f, 0.80f, 0.60f, 0.45f, 0.35f, 0.25f, 0.18f, 0.12f},
        .mellow = {1.00f, 0.35f, 0.12f, 0.05f, 0.00f, 0.00f, 0.00f, 0.00f},
        .attack_ms = 1.0f, .decay_sec = 1.6f, .tone_sec = 0.18f,
        .detune_cents = 0.0f, .vibrato_hz = 0.0f, .vibrato_cents = 0.0f, .gain = 0.85f,
    },
    {
        .name = "Keytar",
        .bright = {1.00f, 0.50f, 0.33f, 0.25f, 0.20f, 0.17f, 0.14f, 0.12f},
        .mellow = {1.00f, 0.45f, 0.28f, 0.18f, 0.12f, 0.08f, 0.05f, 0.03f},
        .attack_ms = 8.0f, .decay_sec = 4.0f, .tone_sec = 2.0f,
        .detune_cents = 12.0f, .vibrato_hz = 5.5f, .vibrato_cents = 12.0f, .gain = 0.7f,
    },
    {
        .name = "Music Box",
        .bright = {1.00f, 0.00f, 0.45f, 0.00f, 0.30f, 0.00f, 0.00f, 0.15f},
        .mellow = {1.00f, 0.00f, 0.10f, 0.00f, 0.03f, 0.00f, 0.00f, 0.00f},
        .attack_ms = 1.0f, .decay_sec = 1.2f, .tone_sec = 0.3f,
        .detune_cents = 0.0f, .vibrato_hz = 0.0f, .vibrato_cents = 0.0f, .gain = 0.9f,
    },
    {
        .name = "Organ",
        .bright = {1.00f, 0.80f, 0.60f, 0.00f, 0.40f, 0.00f, 0.00f, 0.30f},
        .mellow = {1.00f, 0.80f, 0.60f, 0.00f, 0.40f, 0.00f, 0.00f, 0.30f},
        .attack_ms = 15.0f, .decay_sec = 6.0f, .tone_sec = 10.0f,
        .detune_cents = 0.0f, .vibrato_hz = 6.0f, .vibrato_cents = 6.0f, .gain = 0.65f,
    },
    {
        .name = "Strings",
        .bright = {1.00f, 0.55f, 0.38f, 0.28f, 0.20f, 0.15f, 0.11f, 0.08f},
        .mellow = {1.00f, 0.40f, 0.20f, 0.10f, 0.05f, 0.02f, 0.00f, 0.00f},
        .attack_ms = 180.0f, .decay_sec = 5.0f, .tone_sec = 3.0f,
        .detune_cents = 9.0f, .vibrato_hz = 5.0f, .vibrato_cents = 8.0f, .gain = 0.7f,
    },
};

const int SOUND_PRESET_COUNT = sizeof(SOUND_PRESETS) / sizeof(SOUND_PRESETS[0]);
