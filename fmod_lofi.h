#ifndef FMOD_LOFI_H
#define FMOD_LOFI_H

#include "fmod_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the static plugin descriptor. Valid for the lifetime of the process. */
FMOD_DSP_DESCRIPTION* fmod_lofi_get_description(void);

#ifdef __cplusplus
}
#endif

#endif
