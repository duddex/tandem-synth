#include "tandem/synth.h"

#include <math.h>
#include <stdio.h>

#define MIDDLE_C_HZ 261.6256f
/* Two octaves either way, so that middle C is the centre of the knob. */
#define LOWEST_FREQ_HZ (MIDDLE_C_HZ / 4.0f)
#define HIGHEST_FREQ_HZ (MIDDLE_C_HZ * 4.0f)

#define FREQ(id, name) { id, name, LOWEST_FREQ_HZ, HIGHEST_FREQ_HZ, MIDDLE_C_HZ, TANDEM_CURVE_LOG }
#define WAVE(id, name) { id, name, 0.0f, 2.0f, 0.0f, TANDEM_CURVE_STEPPED }
#define LEVEL(id, name, def) { id, name, 0.0f, 1.0f, def, TANDEM_CURVE_LINEAR }
#define DIVIDE(id, name) { id, name, 1.0f, 16.0f, 2.0f, TANDEM_CURVE_STEPPED }
#define ATTACK(id, name, def) { id, name, 0.001f, 10.0f, def, TANDEM_CURVE_CUBIC }
#define DECAY(id, name, def) { id, name, 0.005f, 10.0f, def, TANDEM_CURVE_CUBIC }

static const tandem_param_info infos[TANDEM_PARAM_COUNT] = {
    FREQ("vco1_freq", "VCO 1 Frequency"),
    WAVE("vco1_wave", "VCO 1 Wave"),
    LEVEL("vco1_level", "VCO 1 Level", 0.8f),
    DIVIDE("vco1_pwm_divide", "VCO 1 PWM Divide"),
    FREQ("vco2_freq", "VCO 2 Frequency"),
    WAVE("vco2_wave", "VCO 2 Wave"),
    LEVEL("vco2_level", "VCO 2 Level", 0.65f),
    DIVIDE("vco2_pwm_divide", "VCO 2 PWM Divide"),
    { "cutoff", "Cutoff", 20.0f, 20000.0f, 1200.0f, TANDEM_CURVE_LOG },
    LEVEL("resonance", "Resonance", 0.3f),
    { "eg_amount", "Filter EG Amount", -1.0f, 1.0f, 0.4f, TANDEM_CURVE_LINEAR },
    ATTACK("vcf_attack", "Filter Attack", 0.012f),
    DECAY("vcf_decay", "Filter Decay", 0.64f),
    ATTACK("vca_attack", "Amp Attack", 0.004f),
    DECAY("vca_decay", "Amp Decay", 1.2f),
    LEVEL("volume", "Volume", 0.8f),
    { "scale", "Scale", 0.0f, TANDEM_SCALE_COUNT - 1, 0.0f, TANDEM_CURVE_STEPPED },
};

const tandem_param_info *tandem_get_param_info(int param)
{
    if (param < 0 || param >= TANDEM_PARAM_COUNT)
        return NULL;
    return &infos[param];
}

static float clampf(float x, float lo, float hi)
{
    /* The negated test also sends NaN to the lower bound. */
    if (!(x > lo))
        return lo;
    return x > hi ? hi : x;
}

float tandem_param_to_normalised(int param, float value)
{
    const tandem_param_info *info = tandem_get_param_info(param);
    if (info == NULL)
        return 0.0f;
    value = clampf(value, info->min_value, info->max_value);
    if (info->curve == TANDEM_CURVE_LOG)
        return clampf(logf(value / info->min_value) / logf(info->max_value / info->min_value), 0.0f, 1.0f);
    if (info->curve == TANDEM_CURVE_CUBIC)
        return clampf(cbrtf((value - info->min_value) / (info->max_value - info->min_value)), 0.0f, 1.0f);
    return (value - info->min_value) / (info->max_value - info->min_value);
}

float tandem_param_from_normalised(int param, float normalised)
{
    const tandem_param_info *info = tandem_get_param_info(param);
    float value;
    if (info == NULL)
        return 0.0f;
    normalised = clampf(normalised, 0.0f, 1.0f);
    if (info->curve == TANDEM_CURVE_LOG)
        value = info->min_value * powf(info->max_value / info->min_value, normalised);
    else if (info->curve == TANDEM_CURVE_CUBIC)
        value = info->min_value + (info->max_value - info->min_value) * normalised * normalised * normalised;
    else
        value = info->min_value + normalised * (info->max_value - info->min_value);
    if (info->curve == TANDEM_CURVE_STEPPED)
        value = floorf(value + 0.5f);
    return clampf(value, info->min_value, info->max_value);
}

int tandem_cc_param(int controller)
{
    switch (controller) {
    case 7:  return TANDEM_VOLUME;
    case 22: return TANDEM_EG_AMOUNT;
    case 23: return TANDEM_VCF_ATTACK;
    case 24: return TANDEM_VCF_DECAY;
    case 28: return TANDEM_VCA_ATTACK;
    case 29: return TANDEM_VCA_DECAY;
    case 71: return TANDEM_RESONANCE;
    case 74: return TANDEM_CUTOFF;
    default: return -1;
    }
}

/* In semitones above C. */
static double snap(int scale, double semitones)
{
    static const int chromatic[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    static const int major[] = { 0, 2, 4, 5, 7, 9, 11, 12 };
    static const int minor[] = { 0, 2, 3, 5, 7, 8, 10, 12 };
    /* The just ratio of each of the twelve notes, five-limit. */
    static const double ratio[] = { 1.0, 16.0 / 15, 9.0 / 8, 6.0 / 5, 5.0 / 4, 4.0 / 3, 45.0 / 32,
                                    3.0 / 2, 8.0 / 5, 5.0 / 3, 9.0 / 5, 15.0 / 8, 2.0 };
    const int is_major = scale == TANDEM_SCALE_MAJOR || scale == TANDEM_SCALE_PURE_MAJOR;
    const int is_minor = scale == TANDEM_SCALE_MINOR || scale == TANDEM_SCALE_PURE_MINOR;
    const int *degrees = is_major ? major : is_minor ? minor : chromatic;
    const int count = is_major || is_minor ? 8 : 13;
    const double octave = floor(semitones / 12.0);
    const double within = semitones - 12.0 * octave;
    int i, best = degrees[0];

    for (i = 1; i < count; ++i)
        if (fabs(within - degrees[i]) < fabs(within - best))
            best = degrees[i];
    if (scale >= TANDEM_SCALE_PURE) /* the just scales come last */
        return 12.0 * (octave + log(ratio[best]) / log(2.0));
    return 12.0 * octave + best;
}

float tandem_quantize(int scale, float hz, int semitones)
{
    double note;
    if (!(hz > 0.0f))
        return hz;
    note = 12.0 * log((double)hz / MIDDLE_C_HZ) / log(2.0) + semitones;
    if (scale > TANDEM_SCALE_OFF && scale < TANDEM_SCALE_COUNT)
        note = snap(scale, note);
    return (float)(MIDDLE_C_HZ * pow(2.0, note / 12.0));
}

float tandem_cc_value(int param, int setting)
{
    if (setting < 0) setting = 0;
    if (setting > 127) setting = 127;
    /* 127 has no middle step, so the two halves differ by one. */
    if (param == TANDEM_EG_AMOUNT)
        return (float)(setting - 64) / (setting < 64 ? 64.0f : 63.0f);
    return tandem_param_from_normalised(param, (float)setting / 127.0f);
}

void tandem_param_format(int param, float value, char *text, size_t size)
{
    static const char *const waves[] = { "Saw", "Pulse", "PWM" };
    const tandem_param_info *info = tandem_get_param_info(param);
    if (text == NULL || size == 0)
        return;
    text[0] = '\0';
    if (info == NULL)
        return;
    value = clampf(value, info->min_value, info->max_value);

    switch (param) {
    case TANDEM_VCO1_FREQ:
    case TANDEM_VCO2_FREQ:
    case TANDEM_CUTOFF:
        if (value < 999.95f)
            snprintf(text, size, "%.1f Hz", value);
        else
            snprintf(text, size, "%.2f kHz", value / 1000.0f);
        break;
    case TANDEM_VCO1_WAVE:
    case TANDEM_VCO2_WAVE:
        snprintf(text, size, "%s", waves[(int)(value + 0.5f)]);
        break;
    case TANDEM_VCO1_PWM_DIVIDE:
    case TANDEM_VCO2_PWM_DIVIDE:
        snprintf(text, size, "%d", (int)(value + 0.5f));
        break;
    case TANDEM_RESONANCE:
        snprintf(text, size, "%d %%", (int)(value * 100.0f + 0.5f));
        break;
    case TANDEM_EG_AMOUNT: {
        int percent = (int)floorf(value * 100.0f + 0.5f);
        snprintf(text, size, percent > 0 ? "+%d %%" : "%d %%", percent);
        break;
    }
    case TANDEM_SCALE: {
        static const char *const scales[] = { "Off", "Chrom", "Major", "Minor", "Pure", "Pure Maj", "Pure Min" };
        snprintf(text, size, "%s", scales[(int)(value + 0.5f)]);
        break;
    }
    case TANDEM_VCF_ATTACK:
    case TANDEM_VCF_DECAY:
    case TANDEM_VCA_ATTACK:
    case TANDEM_VCA_DECAY:
        if (value < 0.9995f)
            snprintf(text, size, "%d ms", (int)(value * 1000.0f + 0.5f));
        else
            snprintf(text, size, "%.2f s", value);
        break;
    default:
        snprintf(text, size, "%.1f", value * 10.0f);
        break;
    }
}
