#pragma once
// Music theory only - no ESP32 code here, so it can be tested on a PC.
#include <stddef.h>
#include <stdint.h>

typedef enum {
    CHORD_MAJOR = 0,
    CHORD_MINOR,
    CHORD_SEVENTH,
    CHORD_DIM,
    CHORD_MAJ7,
    CHORD_MIN7,
    CHORD_AUG,
    CHORD_TYPE_COUNT
} chord_type_t;

// Row bits of the chord-button matrix
#define ROW_BIT_MAJOR    (1u << 0)
#define ROW_BIT_MINOR    (1u << 1)
#define ROW_BIT_SEVENTH  (1u << 2)

typedef struct {
    uint8_t root;        // 0 = C, 1 = Db ... 11 = B
    chord_type_t type;
} chord_t;

// Which chord type a set of pressed rows (in one column) gives
chord_type_t chord_type_from_rows(uint8_t row_mask);

// MIDI note that strum pad `pad` plays for chord `c`
int chord_pad_note(chord_t c, int pad);

// "Bbmaj7", "F#m" ...
const char *chord_name(chord_t c, char *buf, size_t len);

// "E4", "Bb3" ...
const char *note_name(int midi_note, char *buf, size_t len);
