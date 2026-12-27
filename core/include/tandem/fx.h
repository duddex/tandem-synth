/* Tandem effects: a tape delay into a stereo reverb. Plain C99.
 *
 * Separate from the synth core; only the Android app uses it. Like the synth,
 * an instance belongs to one thread.
 */
#ifndef TANDEM_FX_H
#define TANDEM_FX_H

#include "tandem/synth.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum tandem_fx_param {
    TANDEM_FX_DELAY_TIME,
    TANDEM_FX_DELAY_REPEATS,
    TANDEM_FX_DELAY_WOW,
    TANDEM_FX_DELAY_MIX,
    TANDEM_FX_REVERB_DECAY,
    TANDEM_FX_REVERB_TONE,
    TANDEM_FX_REVERB_MIX,
    TANDEM_FX_DELAY_SYNC, /* 0 = free, otherwise a note value at the tempo */
    TANDEM_FX_REVERB_TYPE, /* 0 = room, 1 = hall, 2 = plate */
    TANDEM_FX_REVERB_PREDELAY,
    TANDEM_FX_REVERB_MOD,
    TANDEM_FX_REVERB_FREEZE, /* 1 = the tail holds and takes no new input */
    TANDEM_FX_PARAM_COUNT
} tandem_fx_param;

/* Parameter table, with the same meaning as the synth's. Thread safe. */
const tandem_param_info *tandem_fx_get_param_info(int param);
float tandem_fx_param_to_normalised(int param, float value);
float tandem_fx_param_from_normalised(int param, float normalised);
void tandem_fx_param_format(int param, float value, char *text, size_t size);

/* Echo time of a sync setting at a tempo in quarter notes per minute, or 0 for
 * the free setting. */
float tandem_fx_sync_seconds(int sync, float bpm);

typedef struct tandem_fx tandem_fx;

tandem_fx *tandem_fx_create(double sample_rate);
void tandem_fx_destroy(tandem_fx *fx);
/* Empties delay and reverb and applies parameter values without gliding. */
void tandem_fx_reset(tandem_fx *fx);
void tandem_fx_set_param(tandem_fx *fx, int param, float value);
/* Used by the synced delay settings. */
void tandem_fx_set_tempo(tandem_fx *fx, float bpm);

/* Mono in, interleaved stereo out (2 * frames values). With both mix controls
 * at zero the input passes through unchanged. */
void tandem_fx_process(tandem_fx *fx, const float *in, float *out, int frames);

#ifdef __cplusplus
}
#endif

#endif
