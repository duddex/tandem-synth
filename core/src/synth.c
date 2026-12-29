#include "tandem/synth.h"
#include "dsp.h"

#include <math.h>
#include <stdlib.h>

#define SMOOTHING_SECONDS 0.005
#define EG_RANGE_OCTAVES 10.0
#define MAX_RESONANCE_FEEDBACK 4.4
#define MIXER_GAIN 0.6
/* Makes up part of the level a ladder loses as resonance rises. Applied before
 * the saturation, so the output stays bounded. */
#define BASS_COMPENSATION 0.5
#define DC_BLOCK_HZ 3.0
#define NOISE_LEVEL 1.0e-5 /* starts self-oscillation, avoids denormals */
/* Like analog oscillators, each one wanders slowly around its pitch: to a new
 * random offset every few seconds, never further than this. */
#define DRIFT_CENTS 3.0
#define DRIFT_MIN_SECONDS 1.5
#define DRIFT_MAX_SECONDS 4.0

/* Values that glide to their target to avoid zipper noise. Frequencies are
 * held as log2(Hz). */
enum {
    S_FREQ1, S_FREQ2, S_LEVEL1, S_LEVEL2, S_CUTOFF, S_RESONANCE, S_AMOUNT, S_VOLUME, S_COUNT
};

/* One oscillator's glide from one pitch offset to the next. */
typedef struct drift {
    double from, to; /* cents */
    double phase, step; /* 0..1 through the glide */
} drift;

struct tandem_synth {
    double rate; /* output sample rate */
    int oversampling;
    float param[TANDEM_PARAM_COUNT];
    double smooth[S_COUNT];
    double target[S_COUNT];
    double smooth_coef;
    double note_ratio;
    int step; /* semitones a sequencer step adds to the knobs */
    td_osc osc[2];
    td_ladder ladder;
    td_env vcf_env;
    td_env vca_env;
    int hold, gate; /* either one holds the envelopes */
    td_decimator decimator[2];
    double dc_coef, dc_in, dc_out;
    unsigned int noise;
    drift drift[2];
    unsigned int drift_random;
};

static void update_param(tandem_synth *s, int param)
{
    const double v = s->param[param];
    const double internal_rate = s->rate * s->oversampling;

    switch (param) {
    case TANDEM_VCO1_FREQ:  s->target[S_FREQ1] = log2(v); break;
    case TANDEM_VCO2_FREQ:  s->target[S_FREQ2] = log2(v); break;
    case TANDEM_VCO1_LEVEL: s->target[S_LEVEL1] = v; break;
    case TANDEM_VCO2_LEVEL: s->target[S_LEVEL2] = v; break;
    case TANDEM_CUTOFF:     s->target[S_CUTOFF] = log2(v); break;
    case TANDEM_RESONANCE:  s->target[S_RESONANCE] = v; break;
    case TANDEM_EG_AMOUNT:  s->target[S_AMOUNT] = v; break;
    case TANDEM_VOLUME:     s->target[S_VOLUME] = v * v; break; /* audio taper */
    case TANDEM_VCF_ATTACK:
    case TANDEM_VCF_DECAY:
        td_env_set_times(&s->vcf_env, s->param[TANDEM_VCF_ATTACK], s->param[TANDEM_VCF_DECAY], internal_rate);
        break;
    case TANDEM_VCA_ATTACK:
    case TANDEM_VCA_DECAY:
        td_env_set_times(&s->vca_env, s->param[TANDEM_VCA_ATTACK], s->param[TANDEM_VCA_DECAY], internal_rate);
        break;
    default:
        break; /* wave and PWM divide are read directly */
    }
}

tandem_synth *tandem_create(double sample_rate, int oversampling)
{
    tandem_synth *s;
    double internal_rate;
    int i;

    if (!(sample_rate >= 8000.0 && sample_rate <= 768000.0))
        return NULL;
    s = (tandem_synth *)calloc(1, sizeof *s);
    if (s == NULL)
        return NULL;

    if (oversampling != 1 && oversampling != 2 && oversampling != 4)
        oversampling = sample_rate < 80000.0 ? 2 : 1;
    s->rate = sample_rate;
    s->oversampling = oversampling;
    internal_rate = sample_rate * oversampling;
    s->smooth_coef = 1.0 - exp(-1.0 / (SMOOTHING_SECONDS * sample_rate));
    s->dc_coef = exp(-2.0 * TD_PI * DC_BLOCK_HZ / internal_rate);
    s->note_ratio = 1.0;
    s->noise = 0x12345678u;
    td_decimator_init(&s->decimator[0]);
    td_decimator_init(&s->decimator[1]);

    for (i = 0; i < TANDEM_PARAM_COUNT; ++i)
        s->param[i] = tandem_get_param_info(i)->default_value;
    for (i = 0; i < TANDEM_PARAM_COUNT; ++i)
        update_param(s, i);
    tandem_reset(s);
    return s;
}

/* 0..1 */
static double drift_random(tandem_synth *s)
{
    s->drift_random = s->drift_random * 1664525u + 1013904223u;
    return (double)(s->drift_random >> 8) / 16777216.0;
}

static void drift_aim(tandem_synth *s, drift *d)
{
    const double seconds = DRIFT_MIN_SECONDS + (DRIFT_MAX_SECONDS - DRIFT_MIN_SECONDS) * drift_random(s);
    d->from = d->to;
    d->to = DRIFT_CENTS * (2.0 * drift_random(s) - 1.0);
    d->phase = 0.0;
    d->step = 1.0 / (seconds * s->rate);
}

/* The offset in octaves for the next output sample. */
static double drift_next(tandem_synth *s, drift *d)
{
    double p;
    d->phase += d->step;
    if (d->phase >= 1.0)
        drift_aim(s, d);
    p = d->phase;
    return (d->from + (d->to - d->from) * p * p * (3.0 - 2.0 * p)) / 1200.0;
}

void tandem_destroy(tandem_synth *synth)
{
    free(synth);
}

void tandem_reset(tandem_synth *s)
{
    int i;
    for (i = 0; i < S_COUNT; ++i)
        s->smooth[i] = s->target[i];
    for (i = 0; i < 2; ++i) {
        s->osc[i].phase = 0.0;
        s->osc[i].cycle = 0;
        td_decimator_reset(&s->decimator[i]);
    }
    s->drift_random = 0x2545f491u;
    for (i = 0; i < 2; ++i) {
        s->drift[i].to = DRIFT_CENTS * (2.0 * drift_random(s) - 1.0);
        drift_aim(s, &s->drift[i]);
    }
    for (i = 0; i < 4; ++i)
        s->ladder.s[i] = 0.0;
    td_env_reset(&s->vcf_env);
    td_env_reset(&s->vca_env);
    s->hold = s->gate = 0;
    s->step = 0;
    s->dc_in = s->dc_out = 0.0;
}

void tandem_set_param(tandem_synth *s, int param, float value)
{
    const tandem_param_info *info = tandem_get_param_info(param);
    if (info == NULL || value != value) /* NaN */
        return;
    if (value < info->min_value)
        value = info->min_value;
    if (value > info->max_value)
        value = info->max_value;
    if (info->curve == TANDEM_CURVE_STEPPED)
        value = floorf(value + 0.5f);
    if (value == s->param[param])
        return;
    s->param[param] = value;
    update_param(s, param);
}

float tandem_get_param(const tandem_synth *s, int param)
{
    return tandem_get_param_info(param) != NULL ? s->param[param] : 0.0f;
}

void tandem_trigger(tandem_synth *s)
{
    td_env_trigger(&s->vcf_env);
    td_env_trigger(&s->vca_env);
}

void tandem_note_on(tandem_synth *s, int midi_note)
{
    if (midi_note < 0 || midi_note > 127)
        return;
    s->note_ratio = pow(2.0, (midi_note - TANDEM_REFERENCE_NOTE) / 12.0);
    s->step = 0;
    tandem_trigger(s);
}

void tandem_step_on(tandem_synth *s, int root_note, int offset)
{
    if (root_note < 0 || root_note > 127)
        return;
    tandem_note_on(s, root_note);
    s->step = offset;
}

static void update_hold(tandem_synth *s)
{
    td_env_set_hold(&s->vcf_env, s->hold || s->gate);
    td_env_set_hold(&s->vca_env, s->hold || s->gate);
}

void tandem_set_hold(tandem_synth *s, int hold)
{
    s->hold = hold != 0;
    update_hold(s);
}

void tandem_set_gate(tandem_synth *s, int open)
{
    s->gate = open != 0;
    update_hold(s);
}

static double noise(tandem_synth *s)
{
    s->noise = s->noise * 1664525u + 1013904223u;
    return ((double)(s->noise >> 8) / 8388608.0 - 1.0) * NOISE_LEVEL;
}

void tandem_process(tandem_synth *s, float *out, int frames)
{
    const int os = s->oversampling;
    const double internal_rate = s->rate * os;
    const double max_cutoff = internal_rate * 0.45 < 20000.0 ? internal_rate * 0.45 : 20000.0;
    const int wave1 = (int)s->param[TANDEM_VCO1_WAVE];
    const int wave2 = (int)s->param[TANDEM_VCO2_WAVE];
    const int divide1 = (int)s->param[TANDEM_VCO1_PWM_DIVIDE];
    const int divide2 = (int)s->param[TANDEM_VCO2_PWM_DIVIDE];
    const int scale = (int)s->param[TANDEM_SCALE];
    const double step_octaves = s->step / 12.0;
    double snapped[2] = { 0.0, 0.0 }; /* log2(Hz), used while a scale is on */
    int n, i;

    if (scale != TANDEM_SCALE_OFF) {
        snapped[0] = log2(tandem_quantize(scale, s->param[TANDEM_VCO1_FREQ], s->step));
        snapped[1] = log2(tandem_quantize(scale, s->param[TANDEM_VCO2_FREQ], s->step));
    }

    for (n = 0; n < frames; ++n) {
        double dt1, dt2, y[4] = { 0.0, 0.0, 0.0, 0.0 };

        for (i = 0; i < S_COUNT; ++i)
            s->smooth[i] += (s->target[i] - s->smooth[i]) * s->smooth_coef;

        dt1 = pow(2.0, (scale ? snapped[0] : s->smooth[S_FREQ1] + step_octaves) + drift_next(s, &s->drift[0])) * s->note_ratio / internal_rate;
        dt2 = pow(2.0, (scale ? snapped[1] : s->smooth[S_FREQ2] + step_octaves) + drift_next(s, &s->drift[1])) * s->note_ratio / internal_rate;
        if (dt1 > 0.45) dt1 = 0.45;
        if (dt2 > 0.45) dt2 = 0.45;

        for (i = 0; i < os; ++i) {
            const double vcf = td_env_next(&s->vcf_env);
            const double vca = td_env_next_amp(&s->vca_env);
            const double o1 = td_osc_next(&s->osc[0], dt1, wave1, divide1);
            const double o2 = td_osc_next(&s->osc[1], dt2, wave2, divide2);
            const double mix = MIXER_GAIN * (o1 * s->smooth[S_LEVEL1] + o2 * s->smooth[S_LEVEL2]);
            const double feedback = s->smooth[S_RESONANCE] * MAX_RESONANCE_FEEDBACK;
            double cutoff;

            /* AC coupling: narrow pulses carry a DC offset. */
            s->dc_out = mix - s->dc_in + s->dc_coef * s->dc_out;
            s->dc_in = mix;

            cutoff = pow(2.0, s->smooth[S_CUTOFF] + s->smooth[S_AMOUNT] * vcf * EG_RANGE_OCTAVES);
            if (cutoff < 20.0) cutoff = 20.0;
            if (cutoff > max_cutoff) cutoff = max_cutoff;

            y[i] = vca * td_ladder_process(&s->ladder,
                                           s->dc_out * (1.0 + BASS_COMPENSATION * feedback) + noise(s),
                                           tan(TD_PI * cutoff / internal_rate), feedback);
        }

        if (os == 4) {
            y[0] = td_decimator_process(&s->decimator[1], y[0], y[1]);
            y[1] = td_decimator_process(&s->decimator[1], y[2], y[3]);
        }
        if (os > 1)
            y[0] = td_decimator_process(&s->decimator[0], y[0], y[1]);

        y[0] *= s->smooth[S_VOLUME];
        if (y[0] > 1.0) y[0] = 1.0;
        if (y[0] < -1.0) y[0] = -1.0;
        out[n] = (float)y[0];
    }
}

int tandem_latency_samples(const tandem_synth *s)
{
    /* Group delay of each stage is (taps - 1) / 2 samples at its input rate. */
    if (s->oversampling == 4)
        return (TD_HB_TAPS / 2) * 3 / 4;
    return s->oversampling == 2 ? TD_HB_TAPS / 4 : 0;
}
