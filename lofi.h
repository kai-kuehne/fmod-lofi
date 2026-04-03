#ifndef LOFI_H
#define LOFI_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LOFI_MAX_CHANNELS 2

enum {
    LOFI_PARAM_DRIVE = 0,
    LOFI_PARAM_TONE,
    LOFI_PARAM_WOBBLE_DEPTH,
    LOFI_PARAM_WOBBLE_RATE,
    LOFI_PARAM_NOISE,
    LOFI_PARAM_MIX,
    LOFI_PARAM_COUNT
};

typedef struct {
    float    sr;
    float    target[LOFI_PARAM_COUNT];
    float    smooth[LOFI_PARAM_COUNT];
    float    smooth_coeff;
    float    z[LOFI_MAX_CHANNELS];
    float*   delay[LOFI_MAX_CHANNELS];
    int      delay_size;
    int      write_idx;
    float    lfo_phase;
    uint32_t rng[LOFI_MAX_CHANNELS];
} Lofi;

void  lofi_init(Lofi* s, float sr, float* delay_l, float* delay_r, int delay_size);
void  lofi_reset(Lofi* s);
void  lofi_set_param(Lofi* s, int param, float value);
float lofi_get_param(const Lofi* s, int param);
void  lofi_process(Lofi* s, const float* in, float* out, int frames, int channels);

#ifdef __cplusplus
}
#endif

#endif
