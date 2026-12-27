#include "tandem/seq.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; \
    printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define SR 48000

/* Renders one sample at a time and notes when the position changes. */
static int onsets(tandem_seq *seq, tandem_synth *synth, int samples, int *at, int *step, int max)
{
    int i, count = 0, last = -1;
    float x;
    for (i = 0; i < samples; ++i) {
        tandem_seq_render(seq, synth, &x, 1);
        if (tandem_seq_position(seq) != last) {
            last = tandem_seq_position(seq);
            if (count < max) { at[count] = i; step[count] = last; }
            ++count;
        }
    }
    return count;
}

static void test_timing(void)
{
    static int at[600], step[600];
    const float tempos[] = { 60, 110, 137, 200 };
    const double beats[] = { 1.0, 0.5, 0.25 };
    int t, r, i;
    for (t = 0; t < 4; ++t) {
        for (r = 0; r < 3; ++r) {
            tandem_seq *seq = tandem_seq_create(SR);
            tandem_synth *synth = tandem_create(SR, 1);
            const double length = SR * 60.0 / tempos[t] * beats[r];
            int count, wrong = 0;
            tandem_seq_set_param(seq, TANDEM_SEQ_TEMPO, tempos[t]);
            tandem_seq_set_param(seq, TANDEM_SEQ_RATE, (float)r);
            tandem_seq_set_playing(seq, 1);
            count = onsets(seq, synth, (int)(length * 40), at, step, 600);
            CHECK(count == 40, "%d steps", count);
            for (i = 0; i < count && i < 600; ++i) {
                if (fabs(at[i] - i * length) > 1.0) ++wrong;
                if (step[i] != i % 16) ++wrong;
            }
            CHECK(wrong == 0, "tempo %g rate %d: %d steps off", tempos[t], r, wrong);
            tandem_seq_destroy(seq);
            tandem_destroy(synth);
        }
    }
}

/* Frequency of the synth's output from upward zero crossings. */
static double measure_hz(const float *x, int n)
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
    return count > 0 ? count * (double)SR / (last - first) : 0.0;
}

static tandem_synth *plain_synth(void)
{
    tandem_synth *s = tandem_create(SR, 2);
    tandem_set_param(s, TANDEM_VCO2_LEVEL, 0.0f);
    tandem_set_param(s, TANDEM_CUTOFF, 20000.0f);
    tandem_set_param(s, TANDEM_RESONANCE, 0.0f);
    tandem_set_param(s, TANDEM_EG_AMOUNT, 0.0f);
    tandem_set_param(s, TANDEM_VCA_DECAY, 10.0f);
    tandem_reset(s);
    return s;
}

static double peak(const float *x, int n)
{
    double p = 0;
    int i;
    for (i = 0; i < n; ++i) if (fabs(x[i]) > p) p = fabs(x[i]);
    return p;
}

static void test_pitch_rests_and_root(void)
{
    static float x[SR];
    tandem_seq *seq = tandem_seq_create(SR);
    tandem_synth *synth = plain_synth();
    tandem_seq_set_param(seq, TANDEM_SEQ_TEMPO, 60.0f);
    tandem_seq_set_param(seq, TANDEM_SEQ_RATE, 0.0f); /* a step a second */
    tandem_seq_set_param(seq, TANDEM_SEQ_LENGTH, 3.0f);
    tandem_seq_set_step(seq, 0, 0, 0);  /* rest */
    tandem_seq_set_step(seq, 1, 12, 1); /* root + octave */
    tandem_seq_set_step(seq, 2, 7, 1);

    CHECK(tandem_seq_position(seq) == -1, "position while stopped");
    tandem_seq_render(seq, synth, x, SR);
    CHECK(peak(x, SR) == 0.0, "sound while stopped");

    tandem_seq_set_playing(seq, 1);
    tandem_seq_render(seq, synth, x, SR);
    CHECK(peak(x, SR) == 0.0, "a rest made sound");
    tandem_seq_render(seq, synth, x, SR);
    CHECK(fabs(measure_hz(x + 100, SR - 100) - 261.63) < 1.0, "root 48 + 12: %f", measure_hz(x + 100, SR - 100));
    tandem_seq_render(seq, synth, x, SR);
    CHECK(fabs(measure_hz(x + 100, SR - 100) - 196.0) < 1.0, "root 48 + 7: %f", measure_hz(x + 100, SR - 100));

    /* While running, a key moves the root for the following steps. */
    tandem_seq_key(seq, synth, 50);
    CHECK(tandem_seq_get_root(seq) == 50, "root");
    tandem_seq_render(seq, synth, x, SR); /* step 0 again */
    tandem_seq_render(seq, synth, x, SR);
    CHECK(tandem_seq_position(seq) == 1, "loop of three");
    CHECK(fabs(measure_hz(x + 100, SR - 100) - 293.66) < 1.5, "root 50 + 12: %f", measure_hz(x + 100, SR - 100));

    /* Stopped, a key plays the synth and leaves the root. */
    tandem_seq_set_playing(seq, 0);
    tandem_seq_key(seq, synth, 72);
    tandem_seq_render(seq, synth, x, SR);
    CHECK(tandem_seq_get_root(seq) == 50, "root changed while stopped");
    CHECK(fabs(measure_hz(x + 100, SR - 100) - 523.25) < 1.5, "key: %f", measure_hz(x + 100, SR - 100));

    /* Shortening the loop while running stays in range. */
    tandem_seq_set_param(seq, TANDEM_SEQ_LENGTH, 16.0f);
    tandem_seq_set_playing(seq, 1);
    for (;;) { tandem_seq_render(seq, synth, x, 1000); if (tandem_seq_position(seq) == 9) break; }
    tandem_seq_set_param(seq, TANDEM_SEQ_LENGTH, 4.0f);
    tandem_seq_render(seq, synth, x, SR);
    CHECK(tandem_seq_position(seq) >= 0 && tandem_seq_position(seq) < 4, "position %d", tandem_seq_position(seq));
    tandem_seq_destroy(seq);
    tandem_destroy(synth);
}

int main(void)
{
    char text[16];
    test_timing();
    test_pitch_rests_and_root();
    tandem_seq_param_format(TANDEM_SEQ_TEMPO, 110, text, sizeof text);
    CHECK(tandem_seq_param_from_normalised(TANDEM_SEQ_LENGTH, 1.0f) == 16.0f, "length range");
    printf(failures ? "%d check(s) failed\n" : "all sequencer tests passed\n", failures);
    return failures != 0;
}
