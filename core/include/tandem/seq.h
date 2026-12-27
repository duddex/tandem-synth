/* Tandem step sequencer. Plain C99.
 *
 * Sixteen steps, each a pitch in semitones above the root and on or off. The
 * synth's envelopes are attack/decay, so a step is just a note on; a step that
 * is off is a rest. Like the synth, an instance belongs to one thread.
 */
#ifndef TANDEM_SEQ_H
#define TANDEM_SEQ_H

#include "tandem/synth.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TANDEM_SEQ_STEPS 16
#define TANDEM_SEQ_MAX_OFFSET 24
#define TANDEM_SEQ_DEFAULT_ROOT 48

typedef enum tandem_seq_param {
    TANDEM_SEQ_TEMPO,  /* quarter notes per minute */
    TANDEM_SEQ_RATE,   /* length of a step: 0 = 1/4, 1 = 1/8, 2 = 1/16 */
    TANDEM_SEQ_LENGTH, /* steps in the loop */
    TANDEM_SEQ_PARAM_COUNT
} tandem_seq_param;

const tandem_param_info *tandem_seq_get_param_info(int param);
float tandem_seq_param_to_normalised(int param, float value);
float tandem_seq_param_from_normalised(int param, float normalised);
void tandem_seq_param_format(int param, float value, char *text, size_t size);

typedef struct tandem_seq tandem_seq;

tandem_seq *tandem_seq_create(double sample_rate);
void tandem_seq_destroy(tandem_seq *seq);
void tandem_seq_set_param(tandem_seq *seq, int param, float value);
/* A tempo from outside, such as a plugin host's: 20 to 400 and not rounded to
 * whole numbers. It lasts until the tempo parameter is set again. */
void tandem_seq_set_tempo(tandem_seq *seq, double bpm);
void tandem_seq_set_step(tandem_seq *seq, int step, int offset, int on);
void tandem_seq_set_root(tandem_seq *seq, int midi_note);
int tandem_seq_get_root(const tandem_seq *seq);
/* Starting plays the first step at the next rendered sample. */
void tandem_seq_set_playing(tandem_seq *seq, int playing);
/* The step that is sounding, or -1 when stopped. */
int tandem_seq_position(const tandem_seq *seq);

/* A key from the keyboard or MIDI: while the sequencer runs it moves the root,
 * otherwise it plays the synth. */
void tandem_seq_key(tandem_seq *seq, tandem_synth *synth, int midi_note);

/* Renders the synth, starting each step on its exact sample. */
void tandem_seq_render(tandem_seq *seq, tandem_synth *synth, float *out, int frames);

#ifdef __cplusplus
}
#endif

#endif
