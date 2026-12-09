#include "synth.h"
#include "config.h"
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
    float phase;   // position in the wavetable
    float inc;     // wavetable steps per sample
    float env;     // current loudness 0..1
} voice_t;

static float   s_wave[WT_SIZE + 1];   // +1 so interpolation never wraps
static voice_t s_voices[MAX_VOICES];
static float   s_mix[AUDIO_BLOCK_FRAMES];
static float   s_sample_rate;
static float   s_decay_mul;
static float   s_attack_step;

void synth_init(float sample_rate)
{
    s_sample_rate = sample_rate;

    // Sine plus a few harmonics: a soft, harp-like tone
    const float harmonics[] = {1.0f, 0.5f, 0.3f, 0.15f, 0.08f};
    const int num_harmonics = sizeof(harmonics) / sizeof(harmonics[0]);
    float peak = 0.0f;
    for (int i = 0; i < WT_SIZE; i++) {
        float x = 2.0f * (float)M_PI * (float)i / WT_SIZE;
        float v = 0.0f;
        for (int h = 0; h < num_harmonics; h++) v += harmonics[h] * sinf((h + 1) * x);
        s_wave[i] = v;
        if (fabsf(v) > peak) peak = fabsf(v);
    }
    for (int i = 0; i < WT_SIZE; i++) s_wave[i] /= peak;
    s_wave[WT_SIZE] = s_wave[0];

    // Exponential decay that reaches -60 dB after DECAY_SEC
    s_decay_mul = expf(logf(0.001f) / (DECAY_SEC * sample_rate));
    s_attack_step = 1.0f / (ATTACK_MS * 0.001f * sample_rate);

    memset(s_voices, 0, sizeof(s_voices));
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
        v->env = 0.0f;
    }
    // A re-struck or stolen voice fades up from where it is: no click
    v->note = note;
    v->inc = midi_to_hz(note) * WT_SIZE / s_sample_rate;
    v->attacking = true;
    v->active = true;
}

void synth_render(int16_t *out, int frames)
{
    if (frames > AUDIO_BLOCK_FRAMES) frames = AUDIO_BLOCK_FRAMES;
    memset(s_mix, 0, sizeof(float) * frames);

    for (int i = 0; i < MAX_VOICES; i++) {
        voice_t *v = &s_voices[i];
        if (!v->active) continue;

        for (int f = 0; f < frames; f++) {
            int   p    = (int)v->phase;
            float frac = v->phase - (float)p;
            float s    = s_wave[p] + frac * (s_wave[p + 1] - s_wave[p]);
            s_mix[f] += s * v->env;

            v->phase += v->inc;
            if (v->phase >= WT_SIZE) v->phase -= WT_SIZE;

            if (v->attacking) {
                v->env += s_attack_step;
                if (v->env >= 1.0f) { v->env = 1.0f; v->attacking = false; }
            } else {
                v->env *= s_decay_mul;
                if (v->env < 0.0005f) { v->active = false; break; }
            }
        }
    }

    for (int f = 0; f < frames; f++) {
        // tanh = gentle limiter, so big strums never clip harshly
        float y = tanhf(s_mix[f] * VOICE_GAIN) * MASTER_VOLUME;
        int16_t s = (int16_t)(y * 32767.0f);
        out[2 * f]     = s;   // left
        out[2 * f + 1] = s;   // right
    }
}
