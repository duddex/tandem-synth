#include "tandem/fx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; \
    printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define SR 48000
#define LEN (SR * 8)
static float in[LEN], out[2 * LEN];

static tandem_fx *make(float delay_mix, float reverb_mix)
{
    tandem_fx *fx = tandem_fx_create(SR);
    tandem_fx_set_param(fx, TANDEM_FX_DELAY_MIX, delay_mix);
    tandem_fx_set_param(fx, TANDEM_FX_REVERB_MIX, reverb_mix);
    tandem_fx_set_param(fx, TANDEM_FX_DELAY_WOW, 0.0f);
    tandem_fx_set_param(fx, TANDEM_FX_DELAY_SYNC, 0.0f);
    tandem_fx_reset(fx);
    return fx;
}

static void impulse(void)
{
    int i;
    for (i = 0; i < LEN; ++i) in[i] = 0.0f;
    in[0] = 0.8f;
}

static double peak(int from, int to)
{
    double p = 0;
    int i;
    for (i = 2 * from; i < 2 * to; ++i)
        if (fabs(out[i]) > p) p = fabs(out[i]);
    return p;
}

static void test_bypass(void)
{
    tandem_fx *fx = make(0.0f, 0.0f);
    int i, different = 0;
    for (i = 0; i < SR; ++i) in[i] = (float)(0.7 * sin(i * 0.05));
    tandem_fx_process(fx, in, out, SR);
    for (i = 0; i < SR; ++i)
        if (out[2 * i] != in[i] || out[2 * i + 1] != in[i]) ++different;
    CHECK(different == 0, "%d samples changed with both mixes at zero", different);
    tandem_fx_destroy(fx);
}

static void test_echo_timing(void)
{
    tandem_fx *fx = make(0.5f, 0.0f);
    int i, first = -1;
    tandem_fx_set_param(fx, TANDEM_FX_DELAY_TIME, 0.25f);
    tandem_fx_reset(fx);
    impulse();
    tandem_fx_process(fx, in, out, SR);
    for (i = 100; i < SR && first < 0; ++i)
        if (fabs(out[2 * i]) > 0.02) first = i;
    CHECK(abs(first - SR / 4) < SR / 500, "first echo at sample %d", first);
    CHECK(peak(SR / 4 * 2 - 100, SR / 4 * 2 + 400) > 0.01, "no second echo");
    CHECK(peak(2000, SR / 4 - 100) < 1e-6, "sound before the first echo");
    tandem_fx_destroy(fx);
}

static void test_sync(void)
{
    /* setting, tempo, expected seconds */
    static const float cases[][3] = {
        { 5, 120, 0.375f }, { 5, 90, 0.5f }, { 3, 120, 0.25f }, { 2, 100, 0.2f }, { 8, 60, 2.0f }
    };
    int c;
    for (c = 0; c < 5; ++c) {
        tandem_fx *fx = make(0.5f, 0.0f);
        const int expected = (int)(cases[c][2] * SR + 0.5f);
        int i, first = -1;
        tandem_fx_set_param(fx, TANDEM_FX_DELAY_SYNC, cases[c][0]);
        tandem_fx_set_tempo(fx, cases[c][1]);
        tandem_fx_reset(fx);
        impulse();
        tandem_fx_process(fx, in, out, SR * 3);
        for (i = 100; i < SR * 3 && first < 0; ++i)
            if (fabs(out[2 * i]) > 0.02) first = i;
        CHECK(abs(first - expected) < SR / 500, "sync %g at %g BPM: echo at %d, expected %d",
              cases[c][0], cases[c][1], first, expected);
        tandem_fx_destroy(fx);
    }
}

static void test_repeats(void)
{
    int high;
    for (high = 0; high < 2; ++high) {
        tandem_fx *fx = make(1.0f, 0.0f);
        tandem_fx_set_param(fx, TANDEM_FX_DELAY_TIME, 0.2f);
        tandem_fx_set_param(fx, TANDEM_FX_DELAY_REPEATS, high ? 1.0f : 0.0f);
        tandem_fx_reset(fx);
        impulse();
        tandem_fx_process(fx, in, out, LEN);
        if (high) {
            CHECK(peak(SR * 7, LEN) > 0.05, "full repeats should keep going: %g", peak(SR * 7, LEN));
            CHECK(peak(0, LEN) <= 1.0, "runaway: %g", peak(0, LEN));
        } else {
            CHECK(peak(SR / 5 * 2, LEN) < 0.001, "no repeats at zero: %g", peak(SR / 5 * 2, LEN));
        }
        tandem_fx_destroy(fx);
    }
}

/* Seconds for 60 dB, from the backward-integrated energy between -5 and -25 dB. */
static double decay_time(void)
{
    static double energy[LEN + 1];
    int i, at5 = -1, at25 = -1;
    energy[LEN] = 0;
    for (i = LEN - 1; i >= 0; --i)
        energy[i] = energy[i + 1] + (double)out[2 * i] * out[2 * i];
    for (i = 0; i < LEN; ++i) {
        const double db = 10 * log10(energy[i] / energy[0]);
        if (at5 < 0 && db <= -5) at5 = i;
        if (at25 < 0 && db <= -25) at25 = i;
    }
    return 3.0 * (at25 - at5) / SR;
}

static void test_reverb(void)
{
    const float times[] = { 1.0f, 3.0f };
    int t, i;
    for (t = 0; t < 2; ++t) {
        tandem_fx *fx = make(0.0f, 1.0f);
        double measured, same = 0, ll = 0, rr = 0;
        tandem_fx_set_param(fx, TANDEM_FX_REVERB_DECAY, times[t]);
        tandem_fx_set_param(fx, TANDEM_FX_REVERB_TONE, 12000.0f);
        tandem_fx_reset(fx);
        impulse();
        tandem_fx_process(fx, in, out, LEN);
        measured = decay_time();
        printf("     reverb decay set %.1f s, measured %.2f s\n", times[t], measured);
        CHECK(measured > 0.7 * times[t] && measured < 1.2 * times[t], "decay time");
        for (i = 0; i < SR; ++i) {
            same += (double)out[2 * i] * out[2 * i + 1];
            ll += (double)out[2 * i] * out[2 * i];
            rr += (double)out[2 * i + 1] * out[2 * i + 1];
        }
        CHECK(fabs(same / sqrt(ll * rr)) < 0.5, "channels correlate %g", same / sqrt(ll * rr));
        tandem_fx_destroy(fx);
    }
}

/* Level of the reverb next to the dry sound, for a steady noise. */
static void test_reverb_level(void)
{
    tandem_fx *fx = make(0.0f, 1.0f);
    double dry = 0, wet = 0;
    int i;
    srand(2);
    for (i = 0; i < SR * 4; ++i) in[i] = (float)((rand() % 2001 - 1000) / 5000.0);
    tandem_fx_process(fx, in, out, SR * 4);
    for (i = SR * 2; i < SR * 4; ++i) {
        dry += (double)in[i] * in[i];
        wet += (double)out[2 * i] * out[2 * i];
    }
    printf("     reverb level against dry: %+.1f dB\n", 10 * log10(wet / dry));
    CHECK(fabs(10 * log10(wet / dry)) < 6.0, "reverb level");
    tandem_fx_destroy(fx);
}

static void noise(int frames)
{
    int i;
    srand(4);
    for (i = 0; i < LEN; ++i)
        in[i] = i < frames ? (float)((rand() % 2001 - 1000) / 5000.0) : 0.0f;
}

static double energy(int from, int to)
{
    double e = 0;
    int i;
    for (i = 2 * from; i < 2 * to; ++i)
        e += (double)out[i] * out[i];
    return e;
}

/* Every type keeps about the same level and decay, with or without modulation. */
static void test_reverb_types(void)
{
    int type, mod, i;
    for (type = 0; type < 3; ++type) {
        for (mod = 0; mod < 2; ++mod) {
            tandem_fx *fx = make(0.0f, 1.0f);
            double measured, level;
            tandem_fx_set_param(fx, TANDEM_FX_REVERB_TYPE, (float)type);
            tandem_fx_set_param(fx, TANDEM_FX_REVERB_MOD, (float)mod);
            tandem_fx_set_param(fx, TANDEM_FX_REVERB_DECAY, 2.0f);
            tandem_fx_set_param(fx, TANDEM_FX_REVERB_TONE, 12000.0f);
            tandem_fx_reset(fx);
            impulse();
            tandem_fx_process(fx, in, out, LEN);
            measured = decay_time();
            tandem_fx_reset(fx);
            noise(SR * 4);
            tandem_fx_process(fx, in, out, SR * 4);
            level = 0;
            for (i = SR * 2; i < SR * 4; ++i)
                level += (double)in[i] * in[i];
            level = 10 * log10(energy(SR * 2, SR * 4) / 2 / level);
            printf("     type %d mod %d: decay %.2f s, level %+.1f dB\n", type, mod, measured, level);
            CHECK(measured > 1.2 && measured < 2.4, "decay time");
            CHECK(fabs(level) < 6.0, "reverb level");
            tandem_fx_destroy(fx);
        }
    }
}

static void test_predelay(void)
{
    tandem_fx *fx = make(0.0f, 1.0f);
    int i, plain = -1, late = -1;
    impulse();
    tandem_fx_process(fx, in, out, SR);
    for (i = 100; i < SR && plain < 0; ++i)
        if (fabs(out[2 * i]) > 0.001) plain = i;
    tandem_fx_set_param(fx, TANDEM_FX_REVERB_PREDELAY, 0.1f);
    tandem_fx_reset(fx);
    tandem_fx_process(fx, in, out, SR);
    for (i = 100; i < SR && late < 0; ++i)
        if (fabs(out[2 * i]) > 0.001) late = i;
    CHECK(plain > 0 && abs(late - plain - SR / 10) <= 2, "pre-delay moved the tail from %d to %d", plain, late);
    tandem_fx_destroy(fx);
}

static void test_freeze(void)
{
    tandem_fx *fx = make(0.0f, 1.0f);
    double early, later;
    tandem_fx_set_param(fx, TANDEM_FX_REVERB_DECAY, 1.0f);
    tandem_fx_set_param(fx, TANDEM_FX_REVERB_MOD, 1.0f);
    tandem_fx_reset(fx);
    noise(SR);
    tandem_fx_process(fx, in, out, SR);
    tandem_fx_set_param(fx, TANDEM_FX_REVERB_FREEZE, 1.0f);
    noise(0);
    tandem_fx_process(fx, in, out, LEN);
    early = energy(SR, SR * 2);
    later = energy(SR * 7, LEN);
    CHECK(early > 1.0 && fabs(10 * log10(later / early)) < 0.5, "frozen tail went from %g to %g", early, later);

    noise(LEN); /* new input stays out, so the dry sound is all that is added */
    tandem_fx_set_param(fx, TANDEM_FX_REVERB_MIX, 1.0f);
    tandem_fx_process(fx, in, out, LEN);
    CHECK(fabs(10 * log10(energy(SR * 7, LEN) / later)) < 0.5, "input got into a frozen tail");

    tandem_fx_set_param(fx, TANDEM_FX_REVERB_FREEZE, 0.0f);
    noise(0);
    tandem_fx_process(fx, in, out, LEN);
    CHECK(energy(SR * 6, LEN) < 1.0e-6, "tail did not end after release");
    tandem_fx_destroy(fx);
}

static void test_stress_and_tail(void)
{
    const double rates[] = { 8000, 44100, 96000, 192000 };
    static float block[256], stereo[512];
    int r, b, i, p, bad = 0;
    srand(3);
    for (r = 0; r < 4; ++r) {
        tandem_fx *fx = tandem_fx_create(rates[r]);
        for (b = 0; b < 400; ++b) {
            const int frames = 1 + rand() % 256;
            for (p = 0; p < TANDEM_FX_PARAM_COUNT; ++p)
                if (rand() % 8 == 0)
                    tandem_fx_set_param(fx, p, tandem_fx_param_from_normalised(p, (float)(rand() % 101) / 100.0f));
            for (i = 0; i < frames; ++i) block[i] = (float)((rand() % 2001 - 1000) / 1000.0);
            tandem_fx_process(fx, block, stereo, frames);
            for (i = 0; i < 2 * frames; ++i)
                if (!(fabsf(stereo[i]) <= 1.0f)) ++bad;
        }
        tandem_fx_destroy(fx);
    }
    CHECK(bad == 0, "%d samples out of range or NaN", bad);
    CHECK(tandem_fx_create(0) == NULL, "invalid sample rate accepted");

    {   /* tails end */
        tandem_fx *fx = make(1.0f, 1.0f);
        tandem_fx_set_param(fx, TANDEM_FX_REVERB_DECAY, 0.3f);
        tandem_fx_set_param(fx, TANDEM_FX_DELAY_TIME, 0.05f);
        tandem_fx_reset(fx);
        impulse();
        tandem_fx_process(fx, in, out, LEN);
        CHECK(peak(SR * 6, LEN) < 1e-6, "tail still at %g", peak(SR * 6, LEN));
        tandem_fx_destroy(fx);
    }
}

int main(void)
{
    test_bypass();
    test_echo_timing();
    test_sync();
    test_repeats();
    test_reverb();
    test_reverb_level();
    test_reverb_types();
    test_predelay();
    test_freeze();
    test_stress_and_tail();
    printf(failures ? "%d check(s) failed\n" : "all effect tests passed\n", failures);
    return failures != 0;
}
