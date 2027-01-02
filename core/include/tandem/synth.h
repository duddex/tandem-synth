/* Tandem: a two-oscillator monophonic synthesizer core.
 *
 * Plain C99 with no dependencies beyond libm. A synth instance is not
 * thread safe: the host passes changes to the audio thread itself and calls
 * every function below from there (create and destroy excepted).
 */
#ifndef TANDEM_SYNTH_H
#define TANDEM_SYNTH_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* MIDI note that plays the pitches shown on the frequency knobs. */
#define TANDEM_REFERENCE_NOTE 60
/* Range of the on-screen keyboard at octave shift 0. */
#define TANDEM_KEYBOARD_LOW_NOTE 36
#define TANDEM_KEYBOARD_HIGH_NOTE 72

typedef enum tandem_param {
    TANDEM_VCO1_FREQ,
    TANDEM_VCO1_WAVE,
    TANDEM_VCO1_LEVEL,
    TANDEM_VCO1_PWM_DIVIDE,
    TANDEM_VCO2_FREQ,
    TANDEM_VCO2_WAVE,
    TANDEM_VCO2_LEVEL,
    TANDEM_VCO2_PWM_DIVIDE,
    TANDEM_CUTOFF,
    TANDEM_RESONANCE,
    TANDEM_EG_AMOUNT,
    TANDEM_VCF_ATTACK,
    TANDEM_VCF_DECAY,
    TANDEM_VCA_ATTACK,
    TANDEM_VCA_DECAY,
    TANDEM_VOLUME,
    TANDEM_SCALE, /* tandem_scale */
    TANDEM_PARAM_COUNT
} tandem_param;

typedef enum tandem_wave {
    TANDEM_WAVE_SAW,
    TANDEM_WAVE_PULSE,
    TANDEM_WAVE_PWM
} tandem_wave;

/* What the oscillator knobs and the sequencer steps snap to. Scales start on C:
 * in equal temperament, or in just intonation (simple ratios above C). */
typedef enum tandem_scale {
    TANDEM_SCALE_OFF,
    TANDEM_SCALE_CHROMATIC,
    TANDEM_SCALE_MAJOR,
    TANDEM_SCALE_MINOR, /* natural minor */
    TANDEM_SCALE_PURE,
    TANDEM_SCALE_PURE_MAJOR,
    TANDEM_SCALE_PURE_MINOR,
    TANDEM_SCALE_COUNT
} tandem_scale;

typedef enum tandem_curve {
    TANDEM_CURVE_LINEAR,
    TANDEM_CURVE_LOG,
    TANDEM_CURVE_STEPPED,
    TANDEM_CURVE_CUBIC /* min + (max - min) * position^3, for the synth's times */
} tandem_curve;

typedef struct tandem_param_info {
    const char *id;   /* stable key for saved state */
    const char *name;
    float min_value;
    float max_value;
    float default_value;
    tandem_curve curve;
} tandem_param_info;

/* Parameter table. Thread safe. Returns NULL for an unknown parameter. */
const tandem_param_info *tandem_get_param_info(int param);
float tandem_param_to_normalised(int param, float value);
float tandem_param_from_normalised(int param, float normalised);
/* Writes the panel readout for a value, such as "1.20 kHz". */
void tandem_param_format(int param, float value, char *text, size_t size);

/* The pitch heard for an oscillator knob at hz, moved by a number of semitones
 * and snapped to the scale. With the scale off it only moves. */
float tandem_quantize(int scale, float hz, int semitones);

/* MIDI control changes. The parameter a controller number sets, or -1, and the
 * value its 7-bit setting stands for: the knob's curve, with 64 as the centre
 * of the filter envelope amount. */
int tandem_cc_param(int controller);
float tandem_cc_value(int param, int setting);

typedef struct tandem_synth tandem_synth;

/* oversampling: 1, 2 or 4, or 0 to choose from the sample rate. */
tandem_synth *tandem_create(double sample_rate, int oversampling);
void tandem_destroy(tandem_synth *synth);
/* Silences the synth and applies parameter values without smoothing. */
void tandem_reset(tandem_synth *synth);

void tandem_set_param(tandem_synth *synth, int param, float value);
float tandem_get_param(const tandem_synth *synth, int param);

/* Sets the pitch and triggers both envelopes. A trigger alone runs attack then
 * decay; the gate below is what sustains a note. */
void tandem_note_on(tandem_synth *synth, int midi_note);
/* A sequencer step: a note on at the root, its pitch moved by the offset. The
 * scale, if one is on, snaps knob and offset together, before the root moves the
 * result. */
void tandem_step_on(tandem_synth *synth, int root_note, int offset);
/* Triggers both envelopes at the current pitch. */
void tandem_trigger(tandem_synth *synth);
/* While looping, each envelope restarts its attack when its own decay ends, so
 * the two run at their own rates. */
void tandem_set_loop(tandem_synth *synth, int loop);
/* Sustains both envelopes for as long as a key or button is down. Opening it
 * triggers; closing it starts the decay, after the attack has finished. Looping
 * envelopes keep looping. */
void tandem_set_gate(tandem_synth *synth, int open);

typedef enum tandem_envelope {
    TANDEM_ENVELOPE_FILTER,
    TANDEM_ENVELOPE_AMP
} tandem_envelope;

/* Where an envelope stands now, 0..1, for displays. */
float tandem_envelope_level(const tandem_synth *synth, int envelope);

/* Renders mono audio, replacing the contents of out. */
void tandem_process(tandem_synth *synth, float *out, int frames);

/* Delay of the oversampling filter, in output samples. */
int tandem_latency_samples(const tandem_synth *synth);

#ifdef __cplusplus
}
#endif

#endif
