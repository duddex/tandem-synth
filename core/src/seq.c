#include "tandem/seq.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static const tandem_param_info infos[TANDEM_SEQ_PARAM_COUNT] = {
    { "seq_tempo", "Tempo", 60.0f, 200.0f, 110.0f, TANDEM_CURVE_STEPPED },
    { "seq_rate", "Step Rate", 0.0f, 2.0f, 1.0f, TANDEM_CURVE_STEPPED },
    { "seq_length", "Loop Length", 1.0f, (float)TANDEM_SEQ_STEPS, (float)TANDEM_SEQ_STEPS, TANDEM_CURVE_STEPPED },
};

struct tandem_seq {
    double sample_rate;
    float param[TANDEM_SEQ_PARAM_COUNT];
    int offset[TANDEM_SEQ_STEPS];
    int on[TANDEM_SEQ_STEPS];
    int root;
    int playing;
    int position;     /* sounding step, -1 before the first */
    double countdown; /* samples until the next step */
};

const tandem_param_info *tandem_seq_get_param_info(int param)
{
    if (param < 0 || param >= TANDEM_SEQ_PARAM_COUNT)
        return NULL;
    return &infos[param];
}

static float clampf(float x, float lo, float hi)
{
    if (!(x > lo))
        return lo;
    return x > hi ? hi : x;
}

float tandem_seq_param_to_normalised(int param, float value)
{
    const tandem_param_info *info = tandem_seq_get_param_info(param);
    if (info == NULL)
        return 0.0f;
    return (clampf(value, info->min_value, info->max_value) - info->min_value) / (info->max_value - info->min_value);
}

float tandem_seq_param_from_normalised(int param, float normalised)
{
    const tandem_param_info *info = tandem_seq_get_param_info(param);
    if (info == NULL)
        return 0.0f;
    return floorf(info->min_value + clampf(normalised, 0.0f, 1.0f) * (info->max_value - info->min_value) + 0.5f);
}

void tandem_seq_param_format(int param, float value, char *text, size_t size)
{
    static const char *const rates[] = { "1/4", "1/8", "1/16" };
    const tandem_param_info *info = tandem_seq_get_param_info(param);
    int whole;
    if (text == NULL || size == 0)
        return;
    text[0] = '\0';
    if (info == NULL)
        return;
    whole = (int)floorf(clampf(value, info->min_value, info->max_value) + 0.5f);
    if (param == TANDEM_SEQ_TEMPO)
        snprintf(text, size, "%d BPM", whole);
    else if (param == TANDEM_SEQ_RATE)
        snprintf(text, size, "%s", rates[whole]);
    else
        snprintf(text, size, "%d", whole);
}

tandem_seq *tandem_seq_create(double sample_rate)
{
    tandem_seq *seq;
    int i;
    if (!(sample_rate >= 8000.0 && sample_rate <= 768000.0))
        return NULL;
    seq = (tandem_seq *)calloc(1, sizeof *seq);
    if (seq == NULL)
        return NULL;
    seq->sample_rate = sample_rate;
    for (i = 0; i < TANDEM_SEQ_PARAM_COUNT; ++i)
        seq->param[i] = infos[i].default_value;
    for (i = 0; i < TANDEM_SEQ_STEPS; ++i)
        seq->on[i] = 1;
    seq->root = TANDEM_SEQ_DEFAULT_ROOT;
    seq->position = -1;
    return seq;
}

void tandem_seq_destroy(tandem_seq *seq)
{
    free(seq);
}

void tandem_seq_set_param(tandem_seq *seq, int param, float value)
{
    const tandem_param_info *info = tandem_seq_get_param_info(param);
    if (info == NULL || value != value)
        return;
    seq->param[param] = floorf(clampf(value, info->min_value, info->max_value) + 0.5f);
}

void tandem_seq_set_tempo(tandem_seq *seq, double bpm)
{
    if (bpm >= 20.0 && bpm <= 400.0)
        seq->param[TANDEM_SEQ_TEMPO] = (float)bpm;
}

void tandem_seq_set_step(tandem_seq *seq, int step, int offset, int on)
{
    if (step < 0 || step >= TANDEM_SEQ_STEPS)
        return;
    if (offset < -TANDEM_SEQ_MAX_OFFSET) offset = -TANDEM_SEQ_MAX_OFFSET;
    if (offset > TANDEM_SEQ_MAX_OFFSET) offset = TANDEM_SEQ_MAX_OFFSET;
    seq->offset[step] = offset;
    seq->on[step] = on != 0;
}

void tandem_seq_set_root(tandem_seq *seq, int midi_note)
{
    if (midi_note >= 0 && midi_note <= 127)
        seq->root = midi_note;
}

int tandem_seq_get_root(const tandem_seq *seq)
{
    return seq->root;
}

void tandem_seq_set_playing(tandem_seq *seq, int playing)
{
    playing = playing != 0;
    if (playing == seq->playing)
        return;
    seq->playing = playing;
    seq->position = -1;
    seq->countdown = 0.0;
}

int tandem_seq_position(const tandem_seq *seq)
{
    return seq->playing ? seq->position : -1;
}

void tandem_seq_key(tandem_seq *seq, tandem_synth *synth, int midi_note)
{
    if (seq->playing)
        tandem_seq_set_root(seq, midi_note);
    else
        tandem_note_on(synth, midi_note);
}

static double step_samples(const tandem_seq *seq)
{
    static const double beats[] = { 1.0, 0.5, 0.25 };
    return seq->sample_rate * 60.0 / seq->param[TANDEM_SEQ_TEMPO] * beats[(int)seq->param[TANDEM_SEQ_RATE]];
}

static void next_step(tandem_seq *seq, tandem_synth *synth)
{
    int note;
    seq->position = (seq->position + 1) % (int)seq->param[TANDEM_SEQ_LENGTH];
    if (!seq->on[seq->position])
        return;
    note = seq->root + seq->offset[seq->position];
    while (note < 0) note += 12;
    while (note > 127) note -= 12;
    tandem_step_on(synth, seq->root, note - seq->root);
}

void tandem_seq_render(tandem_seq *seq, tandem_synth *synth, float *out, int frames)
{
    while (frames > 0) {
        int n = frames;
        if (seq->playing) {
            /* The countdown keeps its fraction, so steps do not drift. */
            if (seq->countdown <= 0.0) {
                next_step(seq, synth);
                seq->countdown += step_samples(seq);
            }
            if (seq->countdown < n)
                n = (int)ceil(seq->countdown);
            seq->countdown -= n;
        }
        tandem_process(synth, out, n);
        out += n;
        frames -= n;
    }
}
