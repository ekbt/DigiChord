#include "synth.h"
#include "config.h"
#include "sounds.h"
#include <math.h>
#include <stdbool.h>
#include <string.h>

#define WT_SIZE     256
#define VOICE_GAIN  0.25f

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    bool  active;
    bool  attacking;
    int   note;
    float phase;    // position in the wavetable
    float phase2;   // second, detuned oscillator
    float inc;      // wavetable steps per sample
    float env;      // loudness 0..1
    float tone;     // 1 = bright, falls towards 0 = mellow
} voice_t;

static float   s_bright[WT_SIZE + 1];   // +1 so interpolation never wraps
static float   s_mellow[WT_SIZE + 1];
static voice_t s_voices[MAX_VOICES];
static float   s_mix[AUDIO_BLOCK_FRAMES];
static float   s_sample_rate;
static int     s_sound;

// derived from the current sound
static float s_decay_mul, s_attack_step, s_tone_mul, s_detune, s_gain;
static float s_vib_step, s_vib_depth, s_lfo;

static void build_table(float *table, const float *harmonics)
{
    float peak = 0.0f;
    for (int i = 0; i < WT_SIZE; i++) {
        float x = 2.0f * (float)M_PI * (float)i / WT_SIZE;
        float v = 0.0f;
        for (int h = 0; h < SOUND_HARMONICS; h++) {
            if (harmonics[h] != 0.0f) v += harmonics[h] * sinf((h + 1) * x);
        }
        table[i] = v;
        if (fabsf(v) > peak) peak = fabsf(v);
    }
    if (peak > 0.0f) {
        for (int i = 0; i < WT_SIZE; i++) table[i] /= peak;
    }
    table[WT_SIZE] = table[0];
}

void synth_set_sound(int index)
{
    if (index < 0 || index >= SOUND_PRESET_COUNT) index = 0;
    s_sound = index;
    const sound_preset_t *p = &SOUND_PRESETS[index];
    build_table(s_bright, p->bright);
    build_table(s_mellow, p->mellow);
    float sr = s_sample_rate;
    s_decay_mul   = expf(logf(0.001f) / (p->decay_sec * sr));            // -60 dB after decay_sec
    s_attack_step = 1.0f / (fmaxf(p->attack_ms, 0.1f) * 0.001f * sr);
    s_tone_mul    = expf(-1.0f / (fmaxf(p->tone_sec, 0.01f) * sr));
    s_detune      = powf(2.0f, p->detune_cents / 1200.0f);
    s_gain        = p->gain;
    s_vib_step    = 2.0f * (float)M_PI * p->vibrato_hz * AUDIO_BLOCK_FRAMES / sr;
    s_vib_depth   = p->vibrato_cents / 1200.0f * 0.693147f;               // cents -> ln ratio
}

int synth_get_sound(void) { return s_sound; }
int synth_sound_count(void) { return SOUND_PRESET_COUNT; }
int synth_active_voices(void)
{
    int n = 0;
    for (int i = 0; i < MAX_VOICES; i++) n += s_voices[i].active;
    return n;
}
const char *synth_sound_name(int index)
{
    return (index >= 0 && index < SOUND_PRESET_COUNT) ? SOUND_PRESETS[index].name : "?";
}

void synth_init(float sample_rate)
{
    s_sample_rate = sample_rate;
    s_lfo = 0.0f;
    memset(s_voices, 0, sizeof(s_voices));
    synth_set_sound(DEFAULT_SOUND);
}

static float midi_to_hz(int note)
{
    return 440.0f * powf(2.0f, (note - 69) / 12.0f);
}

void synth_note_on(int note)
{
    if (note < 0 || note > 127) return;

    int idx = -1;
    // 1. Same note already ringing? Re-strike it instead of stacking a copy.
    for (int i = 0; i < MAX_VOICES; i++) {
        if (s_voices[i].active && s_voices[i].note == note) { idx = i; break; }
    }
    // 2. A free voice
    if (idx < 0) {
        for (int i = 0; i < MAX_VOICES; i++) {
            if (!s_voices[i].active) { idx = i; break; }
        }
    }
    // 3. Steal the quietest voice
    if (idx < 0) {
        idx = 0;
        for (int i = 1; i < MAX_VOICES; i++) {
            if (s_voices[i].env < s_voices[idx].env) idx = i;
        }
    }

    voice_t *v = &s_voices[idx];
    if (!v->active) {
        v->phase = 0.0f;
        v->phase2 = 0.0f;
        v->env = 0.0f;
    }
    v->note = note;
    v->inc = midi_to_hz(note) * WT_SIZE / s_sample_rate;
    v->tone = 1.0f;
    v->attacking = true;
    v->active = true;
}

static inline float lookup(const float *t, float ph)
{
    int   p    = (int)ph;
    float frac = ph - (float)p;
    return t[p] + frac * (t[p + 1] - t[p]);
}

void synth_render(int16_t *out, int frames)
{
    if (frames > AUDIO_BLOCK_FRAMES) frames = AUDIO_BLOCK_FRAMES;
    memset(s_mix, 0, sizeof(float) * frames);

    // vibrato: one pitch factor per block is smooth enough at these rates
    float vib = 1.0f;
    if (s_vib_depth > 0.0f) {
        vib = expf(s_vib_depth * sinf(s_lfo));
        s_lfo += s_vib_step;
        if (s_lfo > 2.0f * (float)M_PI) s_lfo -= 2.0f * (float)M_PI;
    }
    const bool two_osc = s_detune != 1.0f;

    for (int i = 0; i < MAX_VOICES; i++) {
        voice_t *v = &s_voices[i];
        if (!v->active) continue;
        const float inc  = v->inc * vib;
        const float inc2 = inc * s_detune;

        for (int f = 0; f < frames; f++) {
            float b = lookup(s_bright, v->phase), m = lookup(s_mellow, v->phase);
            float s = m + v->tone * (b - m);
            v->phase += inc;
            if (v->phase >= WT_SIZE) v->phase -= WT_SIZE;
            if (two_osc) {
                float b2 = lookup(s_bright, v->phase2), m2 = lookup(s_mellow, v->phase2);
                s = 0.5f * (s + m2 + v->tone * (b2 - m2));
                v->phase2 += inc2;
                if (v->phase2 >= WT_SIZE) v->phase2 -= WT_SIZE;
            }
            s_mix[f] += s * v->env;
            v->tone *= s_tone_mul;

            if (v->attacking) {
                v->env += s_attack_step;
                if (v->env >= 1.0f) { v->env = 1.0f; v->attacking = false; }
            } else {
                v->env *= s_decay_mul;
                if (v->env < 0.0005f) { v->active = false; break; }
            }
        }
    }

    const float g = VOICE_GAIN * s_gain;
    for (int f = 0; f < frames; f++) {
        // tanh = gentle limiter, so big strums never clip harshly
        float y = tanhf(s_mix[f] * g) * MASTER_VOLUME;
        int16_t s = (int16_t)(y * 32767.0f);
        out[2 * f]     = s;   // left
        out[2 * f + 1] = s;   // right
    }
}
