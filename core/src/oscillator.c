#include "dsp.h"
#include "tandem/synth.h"

/* Width moves from 50 % towards 90 % along the divided sawtooth. */
#define PWM_DEPTH 0.4

/* Polynomial band-limited step: removes most of the aliasing of a jump. */
static double poly_blep(double t, double dt)
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

double td_pwm_width(int cycle, int divide)
{
    /* The pulse falls where the phase p meets the width
     * 0.5 + depth * (cycle + p) / divide. Solved for p. */
    return (0.5 + PWM_DEPTH * cycle / divide) / (1.0 - PWM_DEPTH / divide);
}

double td_osc_next(td_osc *osc, double dt, int wave, int divide)
{
    const double p = osc->phase;
    double out;

    if (divide < 1)
        divide = 1;
    if (osc->cycle >= divide)
        osc->cycle %= divide;

    if (wave == TANDEM_WAVE_SAW) {
        out = 2.0 * p - 1.0 - poly_blep(p, dt);
    } else {
        const double width = wave == TANDEM_WAVE_PWM ? td_pwm_width(osc->cycle, divide) : 0.5;
        double fall = p - width + 1.0;
        if (fall >= 1.0)
            fall -= 1.0;
        out = (p < width ? 1.0 : -1.0) + poly_blep(p, dt) - poly_blep(fall, dt);
    }

    osc->phase += dt;
    if (osc->phase >= 1.0) {
        osc->phase -= 1.0;
        osc->cycle = (osc->cycle + 1) % divide;
    }
    return out;
}
