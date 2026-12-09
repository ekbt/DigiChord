// Thin wrapper so the browser can call the firmware's chords.c and synth.c
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include "chords.h"
#include "synth.h"
#include "config.h"

void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }

// Only what chords.c needs: "%s%s" and "?"
int snprintf(char *buf, size_t len, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); size_t o = 0;
    for (const char *f = fmt; *f; f++) {
        if (f[0] == '%' && f[1] == 's') { const char *s = va_arg(ap, const char *); while (*s) { if (o + 1 < len) buf[o] = *s; o++; s++; } f++; }
        else { if (o + 1 < len) buf[o] = *f; o++; }
    }
    if (len) buf[o < len ? o : len - 1] = 0;
    va_end(ap); return (int)o;
}

static int16_t s_out[AUDIO_BLOCK_FRAMES * 2];
static char s_name[16];

__attribute__((export_name("init"))) void w_init(float sr) { synth_init(sr); }
__attribute__((export_name("note_on"))) void w_note_on(int n) { synth_note_on(n); }
__attribute__((export_name("render"))) int16_t *w_render(void) { synth_render(s_out, AUDIO_BLOCK_FRAMES); return s_out; }
__attribute__((export_name("pad_note"))) int w_pad_note(int root, int type, int pad) { chord_t c = {(uint8_t)root, (chord_type_t)type}; return chord_pad_note(c, pad); }
__attribute__((export_name("type_from_rows"))) int w_type(int mask) { return (int)chord_type_from_rows((uint8_t)mask); }
__attribute__((export_name("name"))) char *w_name(int root, int type) { chord_t c = {(uint8_t)root, (chord_type_t)type}; chord_name(c, s_name, sizeof s_name); return s_name; }
__attribute__((export_name("block_frames"))) int w_block(void) { return AUDIO_BLOCK_FRAMES; }
__attribute__((export_name("set_sound"))) void w_set_sound(int i) { synth_set_sound(i); }
__attribute__((export_name("sound_count"))) int w_sound_count(void) { return synth_sound_count(); }
__attribute__((export_name("sound_name"))) const char *w_sound_name(int i) { return synth_sound_name(i); }
