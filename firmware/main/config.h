#pragma once
// =====================================================================
//  DIY Omnichord - every setting you are likely to change is here
// =====================================================================

// ---------- Audio out: I2S -> PCM5102A DAC ----------
#define SAMPLE_RATE          44100
#define PIN_I2S_BCLK         4      // PCM5102A BCK
#define PIN_I2S_WS           5      // PCM5102A LCK (LRCK)
#define PIN_I2S_DOUT         18     // PCM5102A DIN
#define AUDIO_BLOCK_FRAMES   128    // smaller = lower latency

// ---------- Sound ----------
#define MAX_VOICES           16     // how many notes can ring at the same time
#define DECAY_SEC            2.0f   // how long a strummed note rings out
#define ATTACK_MS            2.0f   // fade-in per note (stops clicks)
#define MASTER_VOLUME        0.8f   // 0.0 - 1.0
#define STRUM_LOWEST_NOTE    50     // MIDI note at the bottom of the strum plate (50 = D3)
#define DEFAULT_SOUND        0      // sound at power-on: 0 Harp, 1 Piano, 2 Guitar, 3 Keytar,
                                   // 4 Music Box, 5 Organ, 6 Strings (edit them in sounds.c)
#define PIN_SOUND_BUTTON     0      // the ESP32 DevKit's BOOT button: press to switch sounds

// ---------- Strum plate: MPR121 + copper strips ----------
#define PIN_I2C_SDA          21
#define PIN_I2C_SCL          22
#define MPR121_ADDR          0x5A   // ADD pin to GND
#define NUM_PADS             12     // strips on ELE0..ELE11, ELE0 = lowest note
#define TOUCH_THRESHOLD      12     // lower = more sensitive (try 6 if under tape/acrylic)
#define RELEASE_THRESHOLD    6      // keep at about half of TOUCH_THRESHOLD
#define STRUM_POLL_MS        5
#define BUTTON_PLAYS_CHORD   0      // 1 = pressing a chord button strums that chord right away
#define BUTTON_STRUM_NOTES   4      // how many notes that strum plays (from the bottom of the plate)
#define STARTUP_CHIME        1      // 1 = play C-E-G at power-on (audio test)
#define BUTTON_PROBE         0      // 1 = wiring probe, 2 = row monitor (no chords in either)
#define DEBUG_LOG            1      // 1 = log every button press/release, pad touch and note played
                                   // 0 = quiet (only chord changes and errors)

// ---------- Chord buttons: 12 x 3 or 6 x 3 matrix ----------
// Rows = Major / Minor / 7th. Columns = root notes.
// Press 2-3 buttons in the same column for the extra chords:
//   Major+Minor = dim, Major+7th = maj7, Minor+7th = m7, all three = aug
//
// CHORD_COLUMNS 12 = full Omnichord layout (all 12 keys, 36 buttons)
// CHORD_COLUMNS 6  = small layout (6 keys, 18 buttons)
#define CHORD_COLUMNS        12

#define MATRIX_ROWS          3
#define MATRIX_ROW_PINS      {34, 35, 39}   // input-only pins: each needs a 10k pull-up to 3.3V

#if CHORD_COLUMNS == 6
#define MATRIX_COLS          6
#define MATRIX_COL_PINS      {33, 32, 27, 26, 25, 23}
//                            F  C  G  D  A  E      (the 6 most-used keys; change freely)
#define MATRIX_COL_ROOTS     {5, 0, 7, 2, 9, 4}
#else
#define MATRIX_COLS          12
#define MATRIX_COL_PINS      {13, 14, 15, 16, 17, 19, 23, 25, 26, 27, 32, 33}
//                            Db Ab Eb Bb F  C  G  D  A  E  B   F#
#define MATRIX_COL_ROOTS     {1, 8, 3, 10, 5, 0, 7, 2, 9, 4, 11, 6}
#endif
// Root numbers: 0 C, 1 Db, 2 D, 3 Eb, 4 E, 5 F, 6 F#, 7 G, 8 Ab, 9 A, 10 Bb, 11 B
#define BUTTON_SCAN_MS       5
#define DEBOUNCE_SCANS       3      // a button must read the same 3 scans in a row
