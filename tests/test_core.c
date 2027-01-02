#include "tandem/synth.h"
#include "dsp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; \
    printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define SR 48000.0

/* Amplitude of one frequency in a Blackman-Harris windowed signal. */
static double amplitude(const float *x, int n, double hz, double rate)
{
    double re = 0, im = 0, sum = 0;
    int i;
    for (i = 0; i < n; ++i) {
        const double t = 2.0 * TD_PI * i / (n - 1);
        const double w = 0.35875 - 0.48829 * cos(t) + 0.14128 * cos(2 * t) - 0.01168 * cos(3 * t);
        re += w * x[i] * cos(2.0 * TD_PI * hz * i / rate);
        im += w * x[i] * sin(2.0 * TD_PI * hz * i / rate);
        sum += w;
    }
    return 2.0 * sqrt(re * re + im * im) / sum;
}

/* Frequency from upward zero crossings. */
static double measure_hz(const float *x, int n, double rate)
{
    double first = -1, last = 0;
    int count = 0, i;
    for (i = 1; i < n; ++i) {
        if (x[i - 1] < 0 && x[i] >= 0) {
            const double at = i - 1 + x[i - 1] / (x[i - 1] - x[i]);
            if (first < 0) first = at; else ++count;
            last = at;
        }
    }
    return count > 0 ? count * rate / (last - first) : 0.0;
}

/* One oscillator, open filter, held envelopes. */
static tandem_synth *plain_synth(void)
{
    tandem_synth *s = tandem_create(SR, 2);
    tandem_set_param(s, TANDEM_VCO2_LEVEL, 0.0f);
    tandem_set_param(s, TANDEM_VCO1_LEVEL, 0.3f);
    tandem_set_param(s, TANDEM_CUTOFF, 20000.0f);
    tandem_set_param(s, TANDEM_RESONANCE, 0.0f);
    tandem_set_param(s, TANDEM_EG_AMOUNT, 0.0f);
    tandem_set_param(s, TANDEM_VOLUME, 1.0f);
    tandem_reset(s);
    tandem_set_gate(s, 1);
    return s;
}

static void render(tandem_synth *s, float *x, int n)
{
    static float skip[9600];
    tandem_process(s, skip, 9600); /* settle */
    tandem_process(s, x, n);
}

#define N 48000
static float buf[N];

static void test_pitch(void)
{
    tandem_synth *s = plain_synth();
    render(s, buf, N);
    CHECK(fabs(measure_hz(buf, N, SR) - 261.63) < 0.5, "knob default: %f Hz", measure_hz(buf, N, SR));

    for (int knob = 0; knob < 2; knob++) {
        const int param = knob == 0 ? TANDEM_VCO1_FREQ : TANDEM_VCO2_FREQ;
        const float centre = tandem_param_from_normalised(param, 0.5f);
        CHECK(fabs(centre - 261.63) < 0.01, "knob centre: %f Hz", centre);
    }

    tandem_note_on(s, 72);
    render(s, buf, N);
    CHECK(fabs(measure_hz(buf, N, SR) - 523.25) < 1.0, "note 72: %f Hz", measure_hz(buf, N, SR));

    tandem_note_on(s, 36);
    render(s, buf, N);
    CHECK(fabs(measure_hz(buf, N, SR) - 65.41) < 0.2, "note 36: %f Hz", measure_hz(buf, N, SR));
    tandem_destroy(s);

    /* VCO 2 keeps its knob interval when transposed. */
    s = plain_synth();
    tandem_set_param(s, TANDEM_VCO1_LEVEL, 0.0f);
    tandem_set_param(s, TANDEM_VCO2_LEVEL, 0.3f);
    tandem_set_param(s, TANDEM_VCO2_FREQ, 392.0f);
    tandem_reset(s);
    tandem_set_gate(s, 1);
    tandem_note_on(s, 48);
    render(s, buf, N);
    CHECK(fabs(measure_hz(buf, N, SR) - 196.0) < 0.5, "vco2 note 48: %f Hz", measure_hz(buf, N, SR));
    tandem_destroy(s);
}

/* Both oscillators wander a little, each on its own. */
static void test_drift(void)
{
    double cents[2][60], apart = 0.0;
    int osc, i;
    for (osc = 0; osc < 2; ++osc) {
        tandem_synth *s = plain_synth();
        double low = 100.0, high = -100.0;
        tandem_set_param(s, TANDEM_VCO1_LEVEL, osc == 0 ? 0.3f : 0.0f);
        tandem_set_param(s, TANDEM_VCO2_LEVEL, osc == 1 ? 0.3f : 0.0f);
        tandem_reset(s);
        tandem_set_gate(s, 1);
        for (i = 0; i < 60; ++i) {
            render(s, buf, N);
            cents[osc][i] = 1200.0 * log2(measure_hz(buf, N, SR) / 261.6256);
            if (cents[osc][i] < low) low = cents[osc][i];
            if (cents[osc][i] > high) high = cents[osc][i];
        }
        CHECK(low > -3.2 && high < 3.2, "VCO %d drifts from %.2f to %.2f cents", osc + 1, low, high);
        CHECK(high - low > 2.0, "VCO %d moves only %.2f cents", osc + 1, high - low);
        tandem_destroy(s);
    }
    for (i = 0; i < 60; ++i)
        apart += fabs(cents[0][i] - cents[1][i]) / 60.0;
    printf("     oscillators apart by %.2f cents on average\n", apart);
    CHECK(apart > 1.0 && apart < 3.0, "apart by %.2f cents", apart);
}

static int near_hz(double hz, double expected)
{
    return fabs(hz / expected - 1.0) < 1e-4;
}

static void test_scales(void)
{
    const double c = 261.6256;
    const float e_flat_plus = (float)(c * pow(2.0, 3.2 / 12.0));
    tandem_synth *s;
    int scale;

    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_OFF, e_flat_plus, 0), e_flat_plus), "off leaves the knob");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_OFF, (float)c, 12), 2 * c), "off moves by semitones");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_CHROMATIC, e_flat_plus, 0), c * pow(2.0, 3.0 / 12.0)), "chromatic");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_MAJOR, e_flat_plus, 0), c * pow(2.0, 4.0 / 12.0)), "major");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_PURE, e_flat_plus, 0), c * 6 / 5), "pure minor third");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_PURE_MAJOR, e_flat_plus, 0), c * 5 / 4), "pure major third");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_PURE, (float)c, 7), c * 3 / 2), "pure fifth");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_MINOR, (float)c, 4), c * pow(2.0, 3.0 / 12.0)) ||
          near_hz(tandem_quantize(TANDEM_SCALE_MINOR, (float)c, 4), c * pow(2.0, 5.0 / 12.0)), "no major third in minor");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_MINOR, e_flat_plus, 0), c * pow(2.0, 3.0 / 12.0)), "minor third");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_PURE_MINOR, e_flat_plus, 0), c * 6 / 5), "pure minor scale");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_PURE_MINOR, (float)c, 8), c * 8 / 5), "pure minor sixth");
    CHECK(near_hz(tandem_quantize(TANDEM_SCALE_PURE, (float)c, -5), c * 3 / 4), "below C");
    for (scale = TANDEM_SCALE_CHROMATIC; scale < TANDEM_SCALE_COUNT; ++scale) {
        CHECK(near_hz(tandem_quantize(scale, (float)c, 0), c), "C stays C in scale %d", scale);
        CHECK(near_hz(tandem_quantize(scale, (float)(c * 1.999), 0), 2 * c), "just under C in scale %d", scale);
    }

    /* A step snaps the knob and its offset together; a key then moves freely. */
    s = plain_synth();
    tandem_set_param(s, TANDEM_SCALE, TANDEM_SCALE_PURE);
    tandem_reset(s);
    tandem_set_gate(s, 1);
    tandem_step_on(s, TANDEM_REFERENCE_NOTE, 7);
    render(s, buf, N);
    CHECK(fabs(measure_hz(buf, N, SR) - c * 1.5) < 1.0, "pure fifth step: %f Hz", measure_hz(buf, N, SR));
    tandem_note_on(s, TANDEM_REFERENCE_NOTE + 12);
    render(s, buf, N);
    CHECK(fabs(measure_hz(buf, N, SR) - c * 2) < 1.5, "a key forgets the step: %f Hz", measure_hz(buf, N, SR));
    tandem_set_param(s, TANDEM_SCALE, TANDEM_SCALE_OFF);
    tandem_step_on(s, TANDEM_REFERENCE_NOTE, 7);
    render(s, buf, N);
    CHECK(fabs(measure_hz(buf, N, SR) - c * pow(2.0, 7.0 / 12.0)) < 1.0, "step unsnapped: %f Hz", measure_hz(buf, N, SR));
    tandem_destroy(s);
}

static void test_aliasing(void)
{
    const double f0 = 2793.83;
    tandem_synth *s = plain_synth();
    double fundamental, worst = 0, hz;
    /* Above the knob's range, so reached with a note two octaves up. */
    tandem_set_param(s, TANDEM_VCO1_FREQ, (float)(f0 / 4.0));
    tandem_reset(s);
    tandem_note_on(s, TANDEM_REFERENCE_NOTE + 24);
    tandem_set_gate(s, 1);
    render(s, buf, 8192);
    fundamental = amplitude(buf, 8192, f0, SR);
    for (hz = 100.0; hz < 15000.0; hz += 20.0) {
        const double nearest = floor(hz / f0 + 0.5) * f0;
        double a;
        if (fabs(hz - nearest) < 80.0)
            continue;
        a = amplitude(buf, 8192, hz, SR);
        if (a > worst) worst = a;
    }
    printf("     worst alias below 15 kHz: %.1f dB\n", 20 * log10(worst / fundamental));
    CHECK(worst < fundamental * 0.01, "aliasing above -40 dB");
    tandem_destroy(s);
}

static void test_waves(void)
{
    const double f0 = 261.6256;
    double sub[3];
    int i;
    /* The divided PWM sawtooth adds partials at f0/N. */
    for (i = 0; i < 3; ++i) {
        tandem_synth *s = plain_synth();
        tandem_set_param(s, TANDEM_VCO1_WAVE, i == 0 ? TANDEM_WAVE_PULSE : TANDEM_WAVE_PWM);
        tandem_set_param(s, TANDEM_VCO1_PWM_DIVIDE, i == 1 ? 1.0f : 2.0f);
        render(s, buf, N);
        sub[i] = amplitude(buf, N, f0 / 2, SR) / amplitude(buf, N, f0, SR);
        tandem_destroy(s);
    }
    CHECK(sub[0] < 0.01, "pulse has no half frequency: %f", sub[0]);
    CHECK(sub[1] < 0.01, "divide 1 has no half frequency: %f", sub[1]);
    CHECK(sub[2] > 0.05, "divide 2 adds half frequency: %f", sub[2]);
    for (i = 0; i < 16; ++i) {
        CHECK(td_pwm_width(i, 16) > 0.49 && td_pwm_width(i, 16) < 0.95, "width %f", td_pwm_width(i, 16));
    }
}

static double ladder_gain(double hz, double cutoff)
{
    const double rate = 96000.0;
    td_ladder f = { { 0, 0, 0, 0 } };
    double peak = 0;
    int i;
    for (i = 0; i < 96000; ++i) {
        /* Small signal, so tanh stays linear. */
        const double x = 0.001 * sin(2 * TD_PI * hz * i / rate);
        const double y = td_ladder_process(&f, x, tan(TD_PI * cutoff / rate), 0.0);
        if (i > 48000 && fabs(y) > peak) peak = fabs(y);
    }
    return 20 * log10(peak / 0.001);
}

static void test_filter(void)
{
    const double at_fc = ladder_gain(1000, 1000);
    const double slope = ladder_gain(4000, 500) - ladder_gain(8000, 500);
    const double cutoffs[] = { 100, 1000, 5000 };
    int c, i;
    CHECK(fabs(at_fc + 12.0) < 0.3, "gain at cutoff %f dB", at_fc);
    CHECK(slope > 23.0 && slope < 28.0, "slope %f dB/oct", slope);

    for (c = 0; c < 3; ++c) { /* self-oscillation from silence */
        tandem_synth *s = plain_synth();
        double hz, peak = 0;
        tandem_set_param(s, TANDEM_VCO1_LEVEL, 0.0f);
        tandem_set_param(s, TANDEM_RESONANCE, 1.0f);
        tandem_set_param(s, TANDEM_CUTOFF, (float)cutoffs[c]);
        tandem_reset(s);
        tandem_set_gate(s, 1);
        for (i = 0; i < 4; ++i) render(s, buf, N);
        hz = measure_hz(buf, N, SR);
        for (i = 0; i < N; ++i) if (fabs(buf[i]) > peak) peak = fabs(buf[i]);
        CHECK(peak > 0.1, "no self-oscillation at %f Hz (peak %f)", cutoffs[c], peak);
        CHECK(fabs(hz / cutoffs[c] - 1.0) < 0.03, "oscillates at %f, cutoff %f", hz, cutoffs[c]);
        tandem_destroy(s);
    }
}

static int run_until(td_env *e, td_env_stage stage, int limit)
{
    int i;
    for (i = 0; i < limit && e->stage != stage; ++i) td_env_next(e);
    return i;
}

static void test_envelope(void)
{
    td_env e;
    int i, n;
    double before;
    td_env_reset(&e);
    td_env_set_times(&e, 0.1, 0.5, 1000.0);

    td_env_trigger(&e);
    n = run_until(&e, TD_ENV_DECAY, 5000);
    CHECK(abs(n - 100) <= 2, "attack took %d", n);
    n = run_until(&e, TD_ENV_IDLE, 5000);
    CHECK(abs(n - 500) <= 3, "decay took %d", n);

    /* A trigger during the attack is ignored, not queued. */
    td_env_trigger(&e);
    for (i = 0; i < 50; ++i) td_env_next(&e);
    before = e.level;
    td_env_trigger(&e);
    CHECK(e.level == before && e.stage == TD_ENV_ATTACK, "attack restarted");
    n = run_until(&e, TD_ENV_DECAY, 5000);
    CHECK(abs(n - 50) <= 2, "attack continued for %d", n);

    /* During the decay it restarts from the current level. */
    for (i = 0; i < 100; ++i) td_env_next(&e);
    before = e.level;
    td_env_trigger(&e);
    CHECK(e.stage == TD_ENV_ATTACK && td_env_next(&e) > before && e.level < before + 0.05, "no soft restart");

    td_env_set_hold(&e, 1);
    for (i = 0; i < 2000; ++i) td_env_next(&e);
    CHECK(e.stage == TD_ENV_HOLD && e.level == 1.0, "hold");
    td_env_trigger(&e);
    for (i = 0; i < 200; ++i) td_env_next(&e);
    CHECK(e.level == 1.0, "hold after trigger");
    td_env_set_hold(&e, 0);
    n = run_until(&e, TD_ENV_IDLE, 5000);
    CHECK(abs(n - 500) <= 3, "release of hold took %d", n);

    /* A loop: attack and decay, over and over, each cycle the same length. */
    td_env_set_loop(&e, 1);
    CHECK(e.stage == TD_ENV_ATTACK, "loop did not start");
    for (i = 0; i < 3; ++i) {
        n = run_until(&e, TD_ENV_DECAY, 5000);
        n += run_until(&e, TD_ENV_ATTACK, 5000);
        CHECK(abs(n - 600) <= 5, "cycle %d took %d", i, n);
    }
    td_env_set_loop(&e, 0);
    run_until(&e, TD_ENV_IDLE, 5000);
    CHECK(e.stage == TD_ENV_IDLE, "loop did not end");
}

/* Level of the loudest sample in the next tenth of a second. */
static double loudness(tandem_synth *s)
{
    static float x[4800];
    double peak = 0;
    int i;
    tandem_process(s, x, 4800);
    for (i = 0; i < 4800; ++i) if (fabs(x[i]) > peak) peak = fabs(x[i]);
    return peak;
}

static tandem_synth *short_synth(float attack)
{
    tandem_synth *s = tandem_create(SR, 2);
    tandem_set_param(s, TANDEM_VCA_ATTACK, attack);
    tandem_set_param(s, TANDEM_VCA_DECAY, 0.02f);
    tandem_set_param(s, TANDEM_EG_AMOUNT, 0.0f);
    tandem_reset(s);
    return s;
}

static void skip(tandem_synth *s, int tenths)
{
    while (tenths-- > 0) loudness(s);
}

static void test_gate(void)
{
    tandem_synth *s = short_synth(0.001f);

    tandem_note_on(s, 60); /* a trigger alone dies away */
    skip(s, 3);
    CHECK(loudness(s) < 1e-4, "trigger sustained");

    tandem_note_on(s, 60);
    tandem_set_gate(s, 1);
    skip(s, 20);
    CHECK(loudness(s) > 0.05, "gate does not sustain");
    tandem_set_gate(s, 0);
    skip(s, 3);
    CHECK(loudness(s) < 1e-4, "no decay after the gate");

    tandem_destroy(s);

    /* A loop restarts the envelopes again and again, until it is switched off.
     * Keys do not park a looping envelope at the top. */
    s = short_synth(0.001f);
    tandem_note_on(s, 60);
    tandem_set_loop(s, 1);
    skip(s, 20);
    CHECK(loudness(s) > 0.05, "loop died away");
    tandem_set_gate(s, 1);
    skip(s, 3);
    tandem_set_gate(s, 0);
    CHECK(loudness(s) > 0.05, "the gate ended the loop");
    tandem_set_loop(s, 0);
    skip(s, 3);
    CHECK(loudness(s) < 1e-4, "still looping");
    CHECK(tandem_envelope_level(s, TANDEM_ENVELOPE_AMP) == 0.0f, "idle level");

    /* Ending the loop with a key down sustains the note. */
    tandem_set_loop(s, 1);
    tandem_set_gate(s, 1);
    tandem_set_loop(s, 0);
    skip(s, 3);
    CHECK(tandem_envelope_level(s, TANDEM_ENVELOPE_AMP) == 1.0f, "no sustain after the loop");
    tandem_destroy(s);

    /* Released during a long attack: it finishes, then decays. */
    s = short_synth(0.5f);
    tandem_set_gate(s, 1);
    skip(s, 1);
    tandem_set_gate(s, 0);
    skip(s, 3);
    CHECK(loudness(s) > 0.05, "release cut the attack short");
    skip(s, 3);
    CHECK(loudness(s) < 1e-4, "stuck after the attack");
    tandem_destroy(s);

    CHECK(tandem_get_param_info(TANDEM_VCA_DECAY)->min_value == 0.005f, "shortest decay");
    CHECK(tandem_get_param_info(TANDEM_VCF_DECAY)->min_value == 0.005f, "shortest filter decay");
}

static void test_silence_and_stress(void)
{
    static float x[4096];
    const double rates[] = { 8000, 44100, 96000, 192000 };
    int r, block, i, p, bad = 0;
    tandem_synth *s = tandem_create(44100, 0);
    float peak = 0;
    tandem_process(s, x, 4096);
    for (i = 0; i < 4096; ++i) if (fabsf(x[i]) > peak) peak = fabsf(x[i]);
    CHECK(peak == 0.0f, "not silent before a trigger: %g", peak);
    tandem_destroy(s);

    srand(1);
    for (r = 0; r < 4; ++r) {
        for (i = 1; i <= 4; i *= 2) {
            s = tandem_create(rates[r], i);
            for (block = 0; block < 200; ++block) {
                int frames = 1 + rand() % 256, k;
                for (p = 0; p < TANDEM_PARAM_COUNT; ++p)
                    if (rand() % 4 == 0)
                        tandem_set_param(s, p, tandem_param_from_normalised(p, (float)(rand() % 101) / 100.0f));
                if (rand() % 3 == 0) tandem_note_on(s, rand() % 140 - 6);
                if (rand() % 9 == 0) tandem_set_loop(s, rand() % 2);
                tandem_process(s, x, frames);
                for (k = 0; k < frames; ++k)
                    if (!(fabsf(x[k]) <= 1.0f)) ++bad;
            }
            tandem_destroy(s);
        }
    }
    CHECK(bad == 0, "%d samples out of range or NaN", bad);
    CHECK(tandem_create(0, 0) == NULL, "invalid sample rate accepted");
}

static void test_params(void)
{
    char text[32];
    int p;
    for (p = 0; p < TANDEM_PARAM_COUNT; ++p) {
        const tandem_param_info *info = tandem_get_param_info(p);
        const float back = tandem_param_from_normalised(p, tandem_param_to_normalised(p, info->default_value));
        CHECK(fabsf(back - info->default_value) <= 0.001f * (fabsf(info->default_value) + 0.001f),
              "%s round trip %f", info->id, back);
    }
    tandem_param_format(TANDEM_CUTOFF, 1200, text, sizeof text);
    CHECK(strcmp(text, "1.20 kHz") == 0, "%s", text);
    tandem_param_format(TANDEM_EG_AMOUNT, 0.4f, text, sizeof text);
    CHECK(strcmp(text, "+40 %") == 0, "%s", text);
    tandem_param_format(TANDEM_VCA_ATTACK, 0.004f, text, sizeof text);
    CHECK(strcmp(text, "4 ms") == 0, "%s", text);
}

/* The amp decay against levels read off a recording of the hardware at its
 * longest decay. */
static void test_amp_decay(void)
{
    const double at[] = { 1.5, 3.0, 4.5, 6.0, 7.5, 9.0 };
    const double db[] = { -5.1, -10.4, -16.4, -24.5, -37.0, -58.9 };
    td_env e;
    int i, n = 0, k = 0;
    td_env_reset(&e);
    td_env_set_times(&e, 0.001, 10.0, 1000.0);
    td_env_trigger(&e);
    while (e.stage != TD_ENV_DECAY) td_env_next_amp(&e);
    while (e.stage == TD_ENV_DECAY && n < 20000) {
        const double level = td_env_next_amp(&e);
        ++n;
        if (k < 6 && n == (int)(at[k] * 1000.0 + 0.5)) {
            CHECK(fabs(20.0 * log10(level) - db[k]) < 0.5, "%.1f dB at %.1f s", 20.0 * log10(level), at[k]);
            ++k;
        }
    }
    CHECK(k == 6, "%d points", k);
    CHECK(abs(n - 10000) <= 2, "silent after %d", n);
}

/* The time knobs: fine at the short end without crowding the long one. */
static void test_time_curve(void)
{
    const int times[] = { TANDEM_VCF_ATTACK, TANDEM_VCF_DECAY, TANDEM_VCA_ATTACK, TANDEM_VCA_DECAY };
    int i, step;
    for (i = 0; i < 4; ++i) {
        const int p = times[i];
        const tandem_param_info *info = tandem_get_param_info(p);
        const float half = info->min_value + (10.0f - info->min_value) * 0.125f;
        float last = 0.0f;
        CHECK(info->curve == TANDEM_CURVE_CUBIC, "%s curve", info->id);
        CHECK(fabsf(tandem_param_from_normalised(p, 0.5f) - half) < 1e-4f, "%s half way", info->id);
        CHECK(tandem_param_from_normalised(p, 0.0f) == info->min_value, "%s bottom", info->id);
        CHECK(fabsf(tandem_param_from_normalised(p, 1.0f) - 10.0f) < 1e-4f, "%s top", info->id);
        CHECK(10.0f - tandem_param_from_normalised(p, 0.99f) < 0.31f, "%s last percent", info->id);
        for (step = 0; step <= 100; ++step) {
            const float value = tandem_param_from_normalised(p, step / 100.0f);
            CHECK(value > last, "%s not rising at %d", info->id, step);
            CHECK(fabsf(tandem_param_to_normalised(p, value) - step / 100.0f) < 0.002f,
                  "%s reverse at %d", info->id, step);
            last = value;
        }
    }
}

static void test_cc(void)
{
    const int cc[] = { 7, 22, 23, 24, 28, 29, 71, 74 };
    const int param[] = { TANDEM_VOLUME, TANDEM_EG_AMOUNT, TANDEM_VCF_ATTACK, TANDEM_VCF_DECAY,
                          TANDEM_VCA_ATTACK, TANDEM_VCA_DECAY, TANDEM_RESONANCE, TANDEM_CUTOFF };
    int i, mapped = 0;
    for (i = 0; i < 8; ++i) {
        const tandem_param_info *info = tandem_get_param_info(param[i]);
        CHECK(tandem_cc_param(cc[i]) == param[i], "CC %d", cc[i]);
        CHECK(fabsf(tandem_cc_value(param[i], 0) - info->min_value) < 1e-4f, "CC %d at 0", cc[i]);
        CHECK(fabsf(tandem_cc_value(param[i], 127) - info->max_value) < info->max_value * 1e-4f, "CC %d at 127", cc[i]);
    }
    for (i = -1; i < 129; ++i)
        if (tandem_cc_param(i) >= 0) ++mapped;
    CHECK(mapped == 8, "%d controllers mapped", mapped);
    CHECK(tandem_cc_value(TANDEM_EG_AMOUNT, 64) == 0.0f, "no envelope effect at 64");
    CHECK(tandem_cc_value(TANDEM_CUTOFF, 64) == tandem_param_from_normalised(TANDEM_CUTOFF, 64.0f / 127.0f),
          "cutoff follows the knob curve");
}

int main(void)
{
    test_time_curve();
    test_cc();
    test_params();
    test_envelope();
    test_amp_decay();
    test_gate();
    test_pitch();
    test_drift();
    test_scales();
    test_waves();
    test_aliasing();
    test_filter();
    test_silence_and_stress();
    printf(failures ? "%d check(s) failed\n" : "all core tests passed\n", failures);
    return failures != 0;
}
