#include "chords.h"
#include "config.h"
#include <stdio.h>

// Semitones above the root; -1 = unused
static const int8_t INTERVALS[CHORD_TYPE_COUNT][4] = {
    [CHORD_MAJOR]   = {0, 4, 7, -1},
    [CHORD_MINOR]   = {0, 3, 7, -1},
    [CHORD_SEVENTH] = {0, 4, 7, 10},
    [CHORD_DIM]     = {0, 3, 6, -1},
    [CHORD_MAJ7]    = {0, 4, 7, 11},
    [CHORD_MIN7]    = {0, 3, 7, 10},
    [CHORD_AUG]     = {0, 4, 8, -1},
};

// Button combinations in one column -> chord type (change these if you like)
static const chord_type_t COMBO[8] = {
    [0]                                            = CHORD_MAJOR,  // nothing pressed (unused)
    [ROW_BIT_MAJOR]                                = CHORD_MAJOR,
    [ROW_BIT_MINOR]                                = CHORD_MINOR,
    [ROW_BIT_SEVENTH]                              = CHORD_SEVENTH,
    [ROW_BIT_MAJOR | ROW_BIT_MINOR]                = CHORD_DIM,
    [ROW_BIT_MAJOR | ROW_BIT_SEVENTH]              = CHORD_MAJ7,
    [ROW_BIT_MINOR | ROW_BIT_SEVENTH]              = CHORD_MIN7,
    [ROW_BIT_MAJOR | ROW_BIT_MINOR | ROW_BIT_SEVENTH] = CHORD_AUG,
};

static const char *NOTE_NAMES[12] = {"C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
static const char *TYPE_SUFFIX[CHORD_TYPE_COUNT] = {"", "m", "7", "dim", "maj7", "m7", "aug"};

chord_type_t chord_type_from_rows(uint8_t row_mask)
{
    return COMBO[row_mask & 0x7];
}

static int is_chord_tone(chord_t c, int midi_note)
{
    int interval = ((midi_note - c.root) % 12 + 12) % 12;
    for (int i = 0; i < 4; i++) {
        if (INTERVALS[c.type][i] == interval) return 1;
    }
    return 0;
}

// The strum plate is a ladder of chord tones going up from STRUM_LOWEST_NOTE,
// like on a real Omnichord: pad 0 is the lowest chord tone at or above it,
// pad 1 the next one up, and so on. Every chord sits in the same range.
int chord_pad_note(chord_t c, int pad)
{
    if (c.type >= CHORD_TYPE_COUNT || c.root > 11 || pad < 0) return -1;
    int found = -1;
    for (int note = STRUM_LOWEST_NOTE; note <= 127; note++) {
        if (is_chord_tone(c, note) && ++found == pad) return note;
    }
    return -1;
}

const char *chord_name(chord_t c, char *buf, size_t len)
{
    if (c.root > 11 || c.type >= CHORD_TYPE_COUNT) {
        snprintf(buf, len, "?");
    } else {
        snprintf(buf, len, "%s%s", NOTE_NAMES[c.root], TYPE_SUFFIX[c.type]);
    }
    return buf;
}

const char *note_name(int midi_note, char *buf, size_t len)
{
    if (midi_note < 0 || midi_note > 127) snprintf(buf, len, "?");
    else snprintf(buf, len, "%s%d", NOTE_NAMES[midi_note % 12], midi_note / 12 - 1);
    return buf;
}
