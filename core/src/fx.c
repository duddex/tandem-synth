#include "tandem/fx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979323846

#define SMOOTHING_SECONDS 0.02
#define TAPE_INERTIA_SECONDS 0.12 /* time changes glide, bending the pitch */
#define MAX_FREE_SECONDS 1.2
#define TAPE_SECONDS 2.05 /* a half note at 60 BPM */
#define SYNC_COUNT 9
#define MAX_FEEDBACK 1.1 /* above unity the echoes build up, held by the saturation */
#define HEAD_LOWPASS_HZ 3500.0
#define HEAD_HIGHPASS_HZ 120.0
#define WOW_HZ 0.6
#define WOW_SECONDS 0.002
#define FLUTTER_HZ 6.3
#define FLUTTER_SECONDS 0.00015

#define LINES 8
#define DIFFUSERS 4
#define REVERB_INPUT_GAIN 0.3
#define REVERB_OUTPUT_GAIN 0.6
#define REVERB_TYPES 3
#define MAX_PREDELAY_SECONDS 0.25
#define MOD_SECONDS 0.0006 /* how far modulation moves the end of a line */

static const double line_seconds[LINES] = {
    0.0297, 0.0371, 0.0411, 0.0437, 0.0530, 0.0599, 0.0673, 0.0731
};
static const double diffuser_seconds[DIFFUSERS] = { 0.0048, 0.0036, 0.0127, 0.0093 };
/* Room, hall and plate: the size of the tank against the hall's, and how
 * strongly the input is smeared. */
static const char *const type_names[REVERB_TYPES] = { "Room", "Hall", "Plate" };
static const double type_size[REVERB_TYPES] = { 0.42, 1.0, 0.62 };
static const double diffuser_gain[REVERB_TYPES][DIFFUSERS] = {
    { 0.70, 0.70, 0.625, 0.625 },
    { 0.70, 0.70, 0.625, 0.625 },
    { 0.75, 0.75, 0.70, 0.70 }
};
/* Each line wanders at its own speed, so they never move together. */
static const double mod_hz[LINES] = { 0.50, 0.61, 0.73, 0.83, 0.97, 1.07, 1.19, 1.31 };
/* Two uncorrelated mixes of the lines make the stereo image. */
static const double left_sign[LINES] = { 1, -1, 1, -1, 1, -1, 1, -1 };
static const double right_sign[LINES] = { 1, 1, -1, -1, 1, 1, -1, -1 };

/* Note values in quarter notes, shortest first; 0 is the free setting. */
static const double sync_beats[SYNC_COUNT] = {
    0.0, 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 0.75, 1.0, 1.5, 2.0
};
static const char *const sync_names[SYNC_COUNT] = {
    "Free", "1/16", "1/8 tri", "1/8", "1/4 tri", "1/8 dot", "1/4", "1/4 dot", "1/2"
};

/* ---- Parameters ---- */

static const tandem_param_info infos[TANDEM_FX_PARAM_COUNT] = {
    { "fx_delay_time", "Delay Time", 0.04f, (float)MAX_FREE_SECONDS, 0.35f, TANDEM_CURVE_LOG },
    { "fx_delay_repeats", "Delay Repeats", 0.0f, 1.0f, 0.4f, TANDEM_CURVE_LINEAR },
    { "fx_delay_wow", "Delay Wow", 0.0f, 1.0f, 0.3f, TANDEM_CURVE_LINEAR },
    { "fx_delay_mix", "Delay Mix", 0.0f, 1.0f, 0.0f, TANDEM_CURVE_LINEAR },
    { "fx_reverb_decay", "Reverb Decay", 0.3f, 12.0f, 2.5f, TANDEM_CURVE_LOG },
    { "fx_reverb_tone", "Reverb Tone", 1000.0f, 12000.0f, 5000.0f, TANDEM_CURVE_LOG },
    { "fx_reverb_mix", "Reverb Mix", 0.0f, 1.0f, 0.0f, TANDEM_CURVE_LINEAR },
    { "fx_delay_sync", "Delay Sync", 0.0f, SYNC_COUNT - 1, 5.0f, TANDEM_CURVE_STEPPED }, /* dotted eighth */
    { "fx_reverb_type", "Reverb Type", 0.0f, REVERB_TYPES - 1, 1.0f, TANDEM_CURVE_STEPPED }, /* hall */
    { "fx_reverb_predelay", "Reverb Pre-delay", 0.0f, (float)MAX_PREDELAY_SECONDS, 0.0f, TANDEM_CURVE_LINEAR },
    { "fx_reverb_mod", "Reverb Modulation", 0.0f, 1.0f, 0.0f, TANDEM_CURVE_LINEAR },
    { "fx_reverb_freeze", "Reverb Freeze", 0.0f, 1.0f, 0.0f, TANDEM_CURVE_STEPPED },
};

const tandem_param_info *tandem_fx_get_param_info(int param)
{
    if (param < 0 || param >= TANDEM_FX_PARAM_COUNT)
        return NULL;
    return &infos[param];
}

static float clampf(float x, float lo, float hi)
{
    if (!(x > lo)) /* also catches NaN */
        return lo;
    return x > hi ? hi : x;
}

float tandem_fx_param_to_normalised(int param, float value)
{
    const tandem_param_info *info = tandem_fx_get_param_info(param);
    if (info == NULL)
        return 0.0f;
    value = clampf(value, info->min_value, info->max_value);
    if (info->curve == TANDEM_CURVE_LOG)
        return clampf(logf(value / info->min_value) / logf(info->max_value / info->min_value), 0.0f, 1.0f);
    return (value - info->min_value) / (info->max_value - info->min_value);
}

float tandem_fx_param_from_normalised(int param, float normalised)
{
    const tandem_param_info *info = tandem_fx_get_param_info(param);
    float value;
    if (info == NULL)
        return 0.0f;
    normalised = clampf(normalised, 0.0f, 1.0f);
    if (info->curve == TANDEM_CURVE_LOG)
        value = info->min_value * powf(info->max_value / info->min_value, normalised);
    else
        value = info->min_value + normalised * (info->max_value - info->min_value);
    if (info->curve == TANDEM_CURVE_STEPPED)
        value = floorf(value + 0.5f);
    return clampf(value, info->min_value, info->max_value);
}

void tandem_fx_param_format(int param, float value, char *text, size_t size)
{
    const tandem_param_info *info = tandem_fx_get_param_info(param);
    if (text == NULL || size == 0)
        return;
    text[0] = '\0';
    if (info == NULL)
        return;
    value = clampf(value, info->min_value, info->max_value);

    if (param == TANDEM_FX_DELAY_SYNC) {
        snprintf(text, size, "%s", sync_names[(int)(value + 0.5f)]);
    } else if (param == TANDEM_FX_REVERB_TYPE) {
        snprintf(text, size, "%s", type_names[(int)(value + 0.5f)]);
    } else if (param == TANDEM_FX_REVERB_FREEZE) {
        snprintf(text, size, "%s", value >= 0.5f ? "On" : "Off");
    } else if (param == TANDEM_FX_DELAY_TIME || param == TANDEM_FX_REVERB_DECAY
               || param == TANDEM_FX_REVERB_PREDELAY) {
        if (value < 0.9995f)
            snprintf(text, size, "%d ms", (int)(value * 1000.0f + 0.5f));
        else
            snprintf(text, size, "%.2f s", value);
    } else if (param == TANDEM_FX_REVERB_TONE) {
        if (value < 999.95f)
            snprintf(text, size, "%.1f Hz", value);
        else
            snprintf(text, size, "%.2f kHz", value / 1000.0f);
    } else {
        snprintf(text, size, "%d %%", (int)(value * 100.0f + 0.5f));
    }
}

/* ---- Processing ---- */

typedef struct ring {
    float *data;
    int size;
    int pos; /* next write, which is also the oldest value */
} ring;

struct tandem_fx {
    double rate;
    float param[TANDEM_FX_PARAM_COUNT];
    float tempo;
    double smooth_coef, inertia_coef;

    /* current values of the gliding controls */
    double delay_samples, repeats, wow, delay_mix, reverb_mix;

    ring tape;
    double lowpass_coef, highpass_coef, lowpass, highpass;
    double wow_phase, flutter_phase;

    ring diffuser[DIFFUSERS];
    ring line[LINES];
    ring predelay;
    double predelay_samples, mod, freeze;
    double line_length[LINES], line_target[LINES]; /* in samples */
    double mod_phase[LINES];
    double line_gain[LINES];
    double line_damped[LINES];
    double tone_coef;
};

static int ring_alloc(ring *r, int size)
{
    r->size = size;
    r->pos = 0;
    r->data = (float *)calloc((size_t)size, sizeof *r->data);
    return r->data != NULL;
}

static void ring_push(ring *r, double x)
{
    /* Flush tiny values: decaying tails would otherwise become denormals. */
    r->data[r->pos] = fabs(x) < 1.0e-15 ? 0.0f : (float)x;
    r->pos = r->pos + 1 == r->size ? 0 : r->pos + 1;
}

static double flush(double x)
{
    return fabs(x) < 1.0e-15 ? 0.0 : x;
}

/* Value written `delay` pushes ago, with cubic interpolation. delay >= 2. */
static double ring_read(const ring *r, double delay)
{
    double at = r->pos - delay;
    double frac, ym1, y0, y1, y2;
    int i;
    if (at < 0.0)
        at += r->size;
    i = (int)at;
    frac = at - i;
    ym1 = r->data[(i + r->size - 1) % r->size];
    y0 = r->data[i % r->size];
    y1 = r->data[(i + 1) % r->size];
    y2 = r->data[(i + 2) % r->size];
    return y0 + 0.5 * frac * (y1 - ym1
           + frac * (2.0 * ym1 - 5.0 * y0 + 4.0 * y1 - y2
           + frac * (3.0 * (y0 - y1) + y2 - ym1)));
}

static void update_reverb(tandem_fx *fx)
{
    const double size = type_size[(int)fx->param[TANDEM_FX_REVERB_TYPE]];
    int i;
    /* Each pass through a line loses its share of 60 dB per decay time. */
    for (i = 0; i < LINES; ++i) {
        fx->line_target[i] = floor(line_seconds[i] * size * fx->rate);
        fx->line_gain[i] = pow(10.0, -3.0 * (fx->line_target[i] / fx->rate) / fx->param[TANDEM_FX_REVERB_DECAY]);
    }
    fx->tone_coef = 1.0 - exp(-2.0 * PI * fx->param[TANDEM_FX_REVERB_TONE] / fx->rate);
}

tandem_fx *tandem_fx_create(double sample_rate)
{
    tandem_fx *fx;
    int i, ok;

    if (!(sample_rate >= 8000.0 && sample_rate <= 768000.0))
        return NULL;
    fx = (tandem_fx *)calloc(1, sizeof *fx);
    if (fx == NULL)
        return NULL;
    fx->rate = sample_rate;

    ok = ring_alloc(&fx->tape, (int)(TAPE_SECONDS * sample_rate) + 8);
    for (i = 0; i < DIFFUSERS; ++i)
        ok &= ring_alloc(&fx->diffuser[i], (int)(diffuser_seconds[i] * sample_rate));
    for (i = 0; i < LINES; ++i)
        /* Room to spare for modulation and interpolation. */
        ok &= ring_alloc(&fx->line[i], (int)((line_seconds[i] + 2.0 * MOD_SECONDS) * sample_rate) + 8);
    ok &= ring_alloc(&fx->predelay, (int)(MAX_PREDELAY_SECONDS * sample_rate) + 8);
    if (!ok) {
        tandem_fx_destroy(fx);
        return NULL;
    }

    for (i = 0; i < TANDEM_FX_PARAM_COUNT; ++i)
        fx->param[i] = infos[i].default_value;
    fx->tempo = 110.0f;
    fx->smooth_coef = 1.0 - exp(-1.0 / (SMOOTHING_SECONDS * sample_rate));
    fx->inertia_coef = 1.0 - exp(-1.0 / (TAPE_INERTIA_SECONDS * sample_rate));
    fx->lowpass_coef = 1.0 - exp(-2.0 * PI * HEAD_LOWPASS_HZ / sample_rate);
    fx->highpass_coef = 1.0 - exp(-2.0 * PI * HEAD_HIGHPASS_HZ / sample_rate);
    update_reverb(fx);
    tandem_fx_reset(fx);
    return fx;
}

void tandem_fx_destroy(tandem_fx *fx)
{
    int i;
    if (fx == NULL)
        return;
    free(fx->tape.data);
    free(fx->predelay.data);
    for (i = 0; i < DIFFUSERS; ++i)
        free(fx->diffuser[i].data);
    for (i = 0; i < LINES; ++i)
        free(fx->line[i].data);
    free(fx);
}

float tandem_fx_sync_seconds(int sync, float bpm)
{
    if (sync <= 0 || sync >= SYNC_COUNT || !(bpm > 0.0f))
        return 0.0f;
    return (float)(sync_beats[sync] * 60.0 / bpm);
}

static double delay_target(const tandem_fx *fx)
{
    double seconds = tandem_fx_sync_seconds((int)fx->param[TANDEM_FX_DELAY_SYNC], fx->tempo);
    if (seconds <= 0.0)
        seconds = fx->param[TANDEM_FX_DELAY_TIME];
    if (seconds > TAPE_SECONDS - 0.04)
        seconds = TAPE_SECONDS - 0.04;
    return seconds * fx->rate;
}

void tandem_fx_set_tempo(tandem_fx *fx, float bpm)
{
    if (bpm >= 20.0f && bpm <= 400.0f)
        fx->tempo = bpm;
}

static void ring_clear(ring *r)
{
    memset(r->data, 0, (size_t)r->size * sizeof *r->data);
    r->pos = 0;
}

void tandem_fx_reset(tandem_fx *fx)
{
    int i;
    fx->delay_samples = delay_target(fx);
    fx->repeats = fx->param[TANDEM_FX_DELAY_REPEATS];
    fx->wow = fx->param[TANDEM_FX_DELAY_WOW];
    fx->delay_mix = fx->param[TANDEM_FX_DELAY_MIX];
    fx->reverb_mix = fx->param[TANDEM_FX_REVERB_MIX];
    fx->lowpass = fx->highpass = 0.0;
    fx->wow_phase = fx->flutter_phase = 0.0;
    ring_clear(&fx->tape);
    ring_clear(&fx->predelay);
    fx->predelay_samples = fx->param[TANDEM_FX_REVERB_PREDELAY] * fx->rate;
    fx->mod = fx->param[TANDEM_FX_REVERB_MOD];
    fx->freeze = fx->param[TANDEM_FX_REVERB_FREEZE];
    for (i = 0; i < DIFFUSERS; ++i)
        ring_clear(&fx->diffuser[i]);
    for (i = 0; i < LINES; ++i) {
        ring_clear(&fx->line[i]);
        fx->line_damped[i] = 0.0;
        fx->line_length[i] = fx->line_target[i];
        fx->mod_phase[i] = 2.0 * PI * i / LINES;
    }
}

void tandem_fx_set_param(tandem_fx *fx, int param, float value)
{
    const tandem_param_info *info = tandem_fx_get_param_info(param);
    if (info == NULL || value != value)
        return;
    value = clampf(value, info->min_value, info->max_value);
    if (info->curve == TANDEM_CURVE_STEPPED)
        value = floorf(value + 0.5f);
    if (value == fx->param[param])
        return;
    fx->param[param] = value;
    if (param == TANDEM_FX_REVERB_DECAY || param == TANDEM_FX_REVERB_TONE || param == TANDEM_FX_REVERB_TYPE)
        update_reverb(fx);
}

/* Untouched below 0.9, then bending towards 1. */
static float limit(double x)
{
    const double knee = 0.9;
    const double a = fabs(x);
    if (a <= knee)
        return (float)x;
    return (float)copysign(knee + (1.0 - knee) * tanh((a - knee) / (1.0 - knee)), x);
}

/* Dry stays full up to the middle of a mix control, wet is full from there. */
static double dry_gain(double mix) { return mix < 0.5 ? 1.0 : 2.0 * (1.0 - mix); }
static double wet_gain(double mix) { return mix > 0.5 ? 1.0 : 2.0 * mix; }

static double tape_delay(tandem_fx *fx, double in)
{
    double modulation, delay, head;

    fx->wow_phase += 2.0 * PI * WOW_HZ / fx->rate;
    if (fx->wow_phase > 2.0 * PI) fx->wow_phase -= 2.0 * PI;
    fx->flutter_phase += 2.0 * PI * FLUTTER_HZ / fx->rate;
    if (fx->flutter_phase > 2.0 * PI) fx->flutter_phase -= 2.0 * PI;

    modulation = fx->wow * fx->rate
                 * (WOW_SECONDS * sin(fx->wow_phase) + FLUTTER_SECONDS * sin(fx->flutter_phase));
    delay = fx->delay_samples + modulation;
    if (delay < 2.0) delay = 2.0;
    if (delay > fx->tape.size - 4) delay = fx->tape.size - 4;

    /* Playback head: loses treble and low bass on every pass. */
    head = ring_read(&fx->tape, delay);
    fx->lowpass = flush(fx->lowpass + fx->lowpass_coef * (head - fx->lowpass));
    fx->highpass = flush(fx->highpass + fx->highpass_coef * (fx->lowpass - fx->highpass));
    head = fx->lowpass - fx->highpass;

    ring_push(&fx->tape, tanh(in + fx->repeats * MAX_FEEDBACK * head));
    return head;
}

/* Moves value towards target and lands on it exactly. */
static void glide(double *value, double target, double coef, double close)
{
    *value += (target - *value) * coef;
    if (fabs(target - *value) < close)
        *value = target;
}

static double predelay(tandem_fx *fx, double in)
{
    const ring *r = &fx->predelay;
    double at, frac;
    int i;

    ring_push(&fx->predelay, in);
    at = r->pos - 1 - fx->predelay_samples;
    if (at < 0.0)
        at += r->size;
    i = (int)at;
    frac = at - i;
    return r->data[i % r->size] + frac * (r->data[(i + 1) % r->size] - r->data[i % r->size]);
}

static void reverb(tandem_fx *fx, double in, double *left, double *right)
{
    double out[LINES], mix[LINES];
    const int type = (int)fx->param[TANDEM_FX_REVERB_TYPE];
    int i, step;

    glide(&fx->predelay_samples, fx->param[TANDEM_FX_REVERB_PREDELAY] * fx->rate, fx->inertia_coef, 0.01);
    glide(&fx->mod, fx->param[TANDEM_FX_REVERB_MOD], fx->smooth_coef, 1.0e-5);
    glide(&fx->freeze, fx->param[TANDEM_FX_REVERB_FREEZE], fx->smooth_coef, 1.0e-5);
    in = predelay(fx, in);

    /* All-pass chain smears the input before it reaches the tank. */
    for (i = 0; i < DIFFUSERS; ++i) {
        ring *r = &fx->diffuser[i];
        const double delayed = r->data[r->pos];
        const double w = in + diffuser_gain[type][i] * delayed;
        in = delayed - diffuser_gain[type][i] * w;
        ring_push(r, w);
    }

    *left = *right = 0.0;
    for (i = 0; i < LINES; ++i) {
        double delay, held;

        glide(&fx->line_length[i], fx->line_target[i], fx->inertia_coef, 0.01);
        delay = fx->line_length[i];
        /* A frozen tail stands still: moving it would slowly wear it away. */
        if (fx->mod > 0.0 && fx->freeze < 1.0) {
            fx->mod_phase[i] += 2.0 * PI * mod_hz[i] / fx->rate;
            if (fx->mod_phase[i] > 2.0 * PI) fx->mod_phase[i] -= 2.0 * PI;
            delay += fx->mod * (1.0 - fx->freeze) * MOD_SECONDS * fx->rate * sin(fx->mod_phase[i]);
        }
        out[i] = ring_read(&fx->line[i], delay);
        *left += left_sign[i] * out[i];
        *right += right_sign[i] * out[i];
        fx->line_damped[i] = flush(fx->line_damped[i] + fx->tone_coef * (out[i] - fx->line_damped[i]));
        /* Freezing takes away the damping and the decay. */
        held = fx->line_damped[i] + fx->freeze * (out[i] - fx->line_damped[i]);
        mix[i] = (fx->line_gain[i] + fx->freeze * (1.0 - fx->line_gain[i])) * held;
    }
    *left *= REVERB_OUTPUT_GAIN;
    *right *= REVERB_OUTPUT_GAIN;

    /* Hadamard feedback matrix: energy preserving. */
    for (step = 1; step < LINES; step *= 2) {
        for (i = 0; i < LINES; ++i) {
            if ((i & step) == 0) {
                const double a = mix[i], b = mix[i + step];
                mix[i] = a + b;
                mix[i + step] = a - b;
            }
        }
    }
    for (i = 0; i < LINES; ++i)
        ring_push(&fx->line[i], mix[i] * 0.35355339059327373
                                 + in * REVERB_INPUT_GAIN * (1.0 - fx->freeze));
}

void tandem_fx_process(tandem_fx *fx, const float *in, float *out, int frames)
{
    const double target = delay_target(fx);
    int n;

    for (n = 0; n < frames; ++n) {
        double echo, mono, left, right;

        fx->delay_samples += (target - fx->delay_samples) * fx->inertia_coef;
        fx->repeats += (fx->param[TANDEM_FX_DELAY_REPEATS] - fx->repeats) * fx->smooth_coef;
        fx->wow += (fx->param[TANDEM_FX_DELAY_WOW] - fx->wow) * fx->smooth_coef;
        fx->delay_mix = flush(fx->delay_mix + (fx->param[TANDEM_FX_DELAY_MIX] - fx->delay_mix) * fx->smooth_coef);
        fx->reverb_mix = flush(fx->reverb_mix + (fx->param[TANDEM_FX_REVERB_MIX] - fx->reverb_mix) * fx->smooth_coef);

        echo = tape_delay(fx, in[n]);
        mono = in[n] * dry_gain(fx->delay_mix) + echo * wet_gain(fx->delay_mix);
        reverb(fx, mono, &left, &right);

        out[2 * n] = limit(mono * dry_gain(fx->reverb_mix) + left * wet_gain(fx->reverb_mix));
        out[2 * n + 1] = limit(mono * dry_gain(fx->reverb_mix) + right * wet_gain(fx->reverb_mix));
    }
}
