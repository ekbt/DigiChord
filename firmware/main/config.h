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
#define LOG_TOUCHES          0      // 1 = print every pad touch in the serial monitor

// ---------- Chord buttons: 12 x 3 matrix ----------
// Columns = root notes, in the Omnichord's order (circle of fifths).
// Rows    = Major / Minor / 7th.
// Press 2-3 buttons in the same column for the extra chords:
//   Major+Minor = dim, Major+7th = maj7, Minor+7th = m7, all three = aug
#define MATRIX_COLS          12
#define MATRIX_ROWS          3
#define MATRIX_COL_PINS      {13, 14, 15, 16, 17, 19, 23, 25, 26, 27, 32, 33}
#define MATRIX_ROW_PINS      {34, 35, 39}   // input-only pins: each needs a 10k pull-up to 3.3V
//                            Db Ab Eb Bb F  C  G  D  A  E  B   F#
#define MATRIX_COL_ROOTS     {1, 8, 3, 10, 5, 0, 7, 2, 9, 4, 11, 6}
#define BUTTON_SCAN_MS       5
#define DEBOUNCE_SCANS       3      // a button must read the same 3 scans in a row
