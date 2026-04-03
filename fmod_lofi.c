#include "fmod_lofi.h"
#include "lofi.h"

#include <stdio.h>
#include <string.h>

/* FMOD display ranges for each parameter. */
#define WOBBLE_RATE_MIN   0.05f
#define WOBBLE_RATE_MAX   6.0f
#define WOBBLE_RATE_RANGE (WOBBLE_RATE_MAX - WOBBLE_RATE_MIN)
#define PERCENT_MAX       100.0f

typedef struct {
    Lofi   core;
    float* delay_l;
    float* delay_r;
} LofiState;

/* Forward declarations. */
static FMOD_RESULT F_CALL fmod_lofi_create(FMOD_DSP_STATE* state);
static FMOD_RESULT F_CALL fmod_lofi_release(FMOD_DSP_STATE* state);
static FMOD_RESULT F_CALL fmod_lofi_reset(FMOD_DSP_STATE* state);
static FMOD_RESULT F_CALL fmod_lofi_process(
    FMOD_DSP_STATE* state, unsigned int length, const FMOD_DSP_BUFFER_ARRAY* inbufferarray,
    FMOD_DSP_BUFFER_ARRAY* outbufferarray, FMOD_BOOL inputsidle, FMOD_DSP_PROCESS_OPERATION op
);
static FMOD_RESULT F_CALL fmod_lofi_set_float(FMOD_DSP_STATE* state, int index, float value);
static FMOD_RESULT F_CALL fmod_lofi_get_float(FMOD_DSP_STATE* state, int index, float* value, char* valuestr);

/* Static parameter descriptors. */
static FMOD_DSP_PARAMETER_DESC lofi_params[LOFI_PARAM_COUNT];

static FMOD_DSP_PARAMETER_DESC* lofi_param_ptrs[LOFI_PARAM_COUNT] = {
    &lofi_params[0], &lofi_params[1], &lofi_params[2], &lofi_params[3], &lofi_params[4], &lofi_params[5]
};

static FMOD_DSP_DESCRIPTION lofi_desc = {
    FMOD_PLUGIN_SDK_VERSION, /* pluginsdkversion */
    "Lofi",                  /* name[32] */
    0x00010000,              /* version */
    1,                       /* numinputbuffers */
    1,                       /* numoutputbuffers */
    fmod_lofi_create,        /* create */
    fmod_lofi_release,       /* release */
    fmod_lofi_reset,         /* reset */
    0,                       /* read */
    fmod_lofi_process,       /* process */
    0,                       /* setposition */
    LOFI_PARAM_COUNT,        /* numparameters */
    lofi_param_ptrs,         /* paramdesc */
    fmod_lofi_set_float,     /* setparameterfloat */
    0,                       /* setparameterint */
    0,                       /* setparameterbool */
    0,                       /* setparameterdata */
    fmod_lofi_get_float,     /* getparameterfloat */
    0,                       /* getparameterint */
    0,                       /* getparameterbool */
    0,                       /* getparameterdata */
    0,                       /* shouldiprocess */
    0,                       /* userdata */
    0,                       /* sys_register */
    0,                       /* sys_deregister */
    0                        /* sys_mix */
};

F_EXPORT FMOD_DSP_DESCRIPTION* F_CALL FMODGetDSPDescription(void) {
    /* Idempotent: memset + reinit is safe on repeated calls. */
    FMOD_DSP_INIT_PARAMDESC_FLOAT(lofi_params[0], "Drive", "%", "Soft saturation amount.", 0, PERCENT_MAX, 0);
    FMOD_DSP_INIT_PARAMDESC_FLOAT(lofi_params[1], "Tone", "%", "Low-pass filter brightness.", 0, PERCENT_MAX, 70);
    FMOD_DSP_INIT_PARAMDESC_FLOAT(lofi_params[2], "Wobble Dep", "%", "Pitch wobble depth.", 0, PERCENT_MAX, 20);
    FMOD_DSP_INIT_PARAMDESC_FLOAT(
        lofi_params[3], "Wobble Rate", "Hz", "Wobble LFO speed.", WOBBLE_RATE_MIN, WOBBLE_RATE_MAX, 1.5f
    );
    FMOD_DSP_INIT_PARAMDESC_FLOAT(lofi_params[4], "Noise", "%", "Vinyl noise level.", 0, PERCENT_MAX, 5);
    FMOD_DSP_INIT_PARAMDESC_FLOAT(lofi_params[5], "Mix", "%", "Dry/wet blend.", 0, PERCENT_MAX, 100);
    return &lofi_desc;
}

FMOD_DSP_DESCRIPTION* fmod_lofi_get_description(void) {
    return FMODGetDSPDescription();
}

/* Normalize a FMOD-range value to 0-1 for the core DSP. */
static float fmod_to_normalized(int index, float value) {
    if (index == LOFI_PARAM_WOBBLE_RATE) {
        return (value - WOBBLE_RATE_MIN) / WOBBLE_RATE_RANGE;
    }
    return value / PERCENT_MAX;
}

/* Map normalized 0-1 back to FMOD display range. */
static float normalized_to_fmod(int index, float norm) {
    if (index == LOFI_PARAM_WOBBLE_RATE) {
        return WOBBLE_RATE_MIN + norm * WOBBLE_RATE_RANGE;
    }
    return norm * PERCENT_MAX;
}

static FMOD_RESULT F_CALL fmod_lofi_create(FMOD_DSP_STATE* state) {
    int sr = 0;
    FMOD_DSP_GETSAMPLERATE(state, &sr);

    /* INVARIANT: delay_size >= base_delay + max_depth (0.012 + 0.004 = 0.016 * sr). */
    int delay_size = (int)(0.020f * (float)sr) + 1;

    LofiState* ls = (LofiState*)FMOD_DSP_ALLOC(state, sizeof(LofiState));
    if (!ls) {
        return FMOD_ERR_MEMORY;
    }

    float* dl = (float*)FMOD_DSP_ALLOC(state, (unsigned int)delay_size * sizeof(float));
    if (!dl) {
        FMOD_DSP_FREE(state, ls);
        return FMOD_ERR_MEMORY;
    }

    float* dr = (float*)FMOD_DSP_ALLOC(state, (unsigned int)delay_size * sizeof(float));
    if (!dr) {
        FMOD_DSP_FREE(state, dl);
        FMOD_DSP_FREE(state, ls);
        return FMOD_ERR_MEMORY;
    }

    ls->delay_l = dl;
    ls->delay_r = dr;
    lofi_init(&ls->core, (float)sr, dl, dr, delay_size);

    state->plugindata = ls;
    return FMOD_OK;
}

static FMOD_RESULT F_CALL fmod_lofi_release(FMOD_DSP_STATE* state) {
    LofiState* ls = (LofiState*)state->plugindata;
    if (ls) {
        FMOD_DSP_FREE(state, ls->delay_r);
        FMOD_DSP_FREE(state, ls->delay_l);
        FMOD_DSP_FREE(state, ls);
    }
    return FMOD_OK;
}

static FMOD_RESULT F_CALL fmod_lofi_reset(FMOD_DSP_STATE* state) {
    LofiState* ls = (LofiState*)state->plugindata;
    lofi_reset(&ls->core);
    return FMOD_OK;
}

static FMOD_RESULT F_CALL fmod_lofi_process(
    FMOD_DSP_STATE* state, unsigned int length, const FMOD_DSP_BUFFER_ARRAY* inbufferarray,
    FMOD_DSP_BUFFER_ARRAY* outbufferarray, FMOD_BOOL inputsidle, FMOD_DSP_PROCESS_OPERATION op
) {
    (void)inputsidle;

    if (op == FMOD_DSP_PROCESS_QUERY) {
        /* Propagate channel layout. */
        if (outbufferarray && inbufferarray) {
            outbufferarray[0].buffernumchannels[0] = inbufferarray[0].buffernumchannels[0];
            outbufferarray[0].speakermode          = inbufferarray[0].speakermode;
        }
        /* Never skip -- delay line has tail. A production plugin would
           track remaining tail samples and return FMOD_ERR_DSP_DONTPROCESS
           once the tail has drained. */
        return FMOD_OK;
    }

    LofiState* ls       = (LofiState*)state->plugindata;
    int        channels = inbufferarray[0].buffernumchannels[0];
    lofi_process(&ls->core, inbufferarray[0].buffers[0], outbufferarray[0].buffers[0], (int)length, channels);
    return FMOD_OK;
}

static FMOD_RESULT F_CALL fmod_lofi_set_float(FMOD_DSP_STATE* state, int index, float value) {
    if (index < 0 || index >= LOFI_PARAM_COUNT) {
        return FMOD_ERR_INVALID_PARAM;
    }

    LofiState* ls = (LofiState*)state->plugindata;
    lofi_set_param(&ls->core, index, fmod_to_normalized(index, value));
    return FMOD_OK;
}

static FMOD_RESULT F_CALL fmod_lofi_get_float(FMOD_DSP_STATE* state, int index, float* value, char* valuestr) {
    if (index < 0 || index >= LOFI_PARAM_COUNT) {
        return FMOD_ERR_INVALID_PARAM;
    }

    LofiState* ls       = (LofiState*)state->plugindata;
    float      norm     = lofi_get_param(&ls->core, index);
    float      fmod_val = normalized_to_fmod(index, norm);

    *value = fmod_val;

    if (valuestr) {
        if (index == LOFI_PARAM_WOBBLE_RATE) {
            snprintf(valuestr, FMOD_DSP_GETPARAM_VALUESTR_LENGTH, "%.2f Hz", fmod_val);
        } else {
            snprintf(valuestr, FMOD_DSP_GETPARAM_VALUESTR_LENGTH, "%.0f %%", fmod_val);
        }
    }

    return FMOD_OK;
}
