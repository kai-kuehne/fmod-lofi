#include "lofi.h"

#include <math.h>
#include <string.h>

#define TWO_PI 6.2831853f

static inline float clampf(float v, float lo, float hi) {
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

void lofi_init(Lofi* s, float sr, float* delay_l, float* delay_r, int delay_size) {
    memset(s, 0, sizeof(*s));

    s->sr         = sr;
    s->delay[0]   = delay_l;
    s->delay[1]   = delay_r;
    s->delay_size = delay_size;

    /* ~20ms exponential smoothing. */
    s->smooth_coeff = 1.0f - expf(-1.0f / (0.020f * sr));

    s->target[LOFI_PARAM_DRIVE]        = 0.0f;
    s->target[LOFI_PARAM_TONE]         = 0.7f;
    s->target[LOFI_PARAM_WOBBLE_DEPTH] = 0.2f;
    /* ~1.5 Hz: (1.5 - 0.05) / 5.95 = 0.2437; rounded to 0.244 for simplicity. */
    s->target[LOFI_PARAM_WOBBLE_RATE] = 0.244f;
    s->target[LOFI_PARAM_NOISE]       = 0.05f;
    s->target[LOFI_PARAM_MIX]         = 1.0f;

    /* Snap smooth to targets. */
    for (int i = 0; i < LOFI_PARAM_COUNT; i++) {
        s->smooth[i] = s->target[i];
    }

    s->rng[0] = 0x12345678u;
    s->rng[1] = 0x9ABCDEF0u;

    memset(delay_l, 0, (size_t)delay_size * sizeof(float));
    memset(delay_r, 0, (size_t)delay_size * sizeof(float));
}

void lofi_reset(Lofi* s) {
    for (int ch = 0; ch < LOFI_MAX_CHANNELS; ch++) {
        if (s->delay[ch]) {
            memset(s->delay[ch], 0, (size_t)s->delay_size * sizeof(float));
        }
        s->z[ch] = 0.0f;
    }

    s->lfo_phase = 0.0f;
    s->write_idx = 0;

    for (int i = 0; i < LOFI_PARAM_COUNT; i++) {
        s->smooth[i] = s->target[i];
    }
}

void lofi_set_param(Lofi* s, int param, float value) {
    if (param < 0 || param >= LOFI_PARAM_COUNT) {
        return;
    }
    s->target[param] = clampf(value, 0.0f, 1.0f);
}

float lofi_get_param(const Lofi* s, int param) {
    if (param < 0 || param >= LOFI_PARAM_COUNT) {
        return 0.0f;
    }
    return s->target[param];
}

void lofi_process(Lofi* s, const float* in, float* out, int frames, int channels) {
    if (channels < 1) {
        channels = 1;
    }
    if (channels > LOFI_MAX_CHANNELS) {
        channels = LOFI_MAX_CHANNELS;
    }

    float coeff = s->smooth_coeff;
    int   dsize = s->delay_size;

    for (int f = 0; f < frames; f++) {
        /* Smooth parameters. */
        for (int i = 0; i < LOFI_PARAM_COUNT; i++) {
            s->smooth[i] += coeff * (s->target[i] - s->smooth[i]);
        }

        /* Derive DSP values. */
        float drive_gain = 1.0f + s->smooth[LOFI_PARAM_DRIVE] * 10.0f;

        float wr             = s->smooth[LOFI_PARAM_WOBBLE_RATE];
        float wobble_rate_hz = 0.05f + wr * wr * 5.95f;

        float depth_samples = s->smooth[LOFI_PARAM_WOBBLE_DEPTH] * 0.004f * s->sr;
        float base_delay    = 0.012f * s->sr;

        float noise_amp = s->smooth[LOFI_PARAM_NOISE] * 0.02f;
        float mix       = s->smooth[LOFI_PARAM_MIX];

        float tone   = s->smooth[LOFI_PARAM_TONE];
        float cutoff = 800.0f + tone * tone * 15200.0f;
        float lpf_a  = 1.0f - expf(-TWO_PI * cutoff / s->sr);

        /* Update LFO. */
        s->lfo_phase += wobble_rate_hz / s->sr;
        if (s->lfo_phase >= 1.0f) {
            s->lfo_phase -= 1.0f;
        }
        float lfo = sinf(TWO_PI * s->lfo_phase);

        /* Per-channel processing. */
        for (int ch = 0; ch < channels; ch++) {
            float x = in[f * channels + ch];

            /* Soft-clip. */
            float sat = tanhf(x * drive_gain);

            /* Write to delay buffer. */
            s->delay[ch][s->write_idx] = sat;

            /* Fractional read position.
               INVARIANT: dsize > base_delay + depth_samples (see fmod_lofi_create),
               so this wraps at most once. */
            float read_pos = (float)s->write_idx - (base_delay + lfo * depth_samples);
            if (read_pos < 0.0f) {
                read_pos += (float)dsize;
            }

            /* Linear interpolation. */
            int   i0      = (int)read_pos;
            int   i1      = (i0 + 1) % dsize;
            float frac    = read_pos - (float)i0;
            float delayed = s->delay[ch][i0] * (1.0f - frac) + s->delay[ch][i1] * frac;

            /* One-pole LPF. */
            s->z[ch] += lpf_a * (delayed - s->z[ch]);
            delayed = s->z[ch];

            /* Noise — per-channel RNG for uncorrelated stereo. */
            s->rng[ch]  = s->rng[ch] * 1664525u + 1013904223u;
            float noise = ((float)(int32_t)s->rng[ch] / 2147483648.0f) * noise_amp;
            delayed += noise;

            /* Dry/wet blend. */
            out[f * channels + ch] = x * (1.0f - mix) + delayed * mix;
        }

        /* Advance write index. */
        s->write_idx = (s->write_idx + 1) % dsize;
    }
}
