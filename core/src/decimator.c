/* Kaiser-windowed half-band FIR: every second coefficient is zero. */
#include "dsp.h"

#include <math.h>
#include <string.h>

#define KAISER_BETA 7.0
#define CENTRE (TD_HB_TAPS / 2)

static double bessel_i0(double x)
{
    double sum = 1.0, term = 1.0;
    int i;
    for (i = 1; i < 32; ++i) {
        term *= (x / (2.0 * i)) * (x / (2.0 * i));
        sum += term;
    }
    return sum;
}

void td_decimator_init(td_decimator *d)
{
    double sum = 0.0;
    int i;
    for (i = 0; i < TD_HB_PAIRS; ++i) {
        const int m = 2 * i + 1; /* distance from the centre tap */
        const double r = (double)m / (CENTRE + 1);
        const double window = bessel_i0(KAISER_BETA * sqrt(1.0 - r * r)) / bessel_i0(KAISER_BETA);
        d->coeff[i] = sin(TD_PI * m / 2.0) / (TD_PI * m) * window;
        sum += 2.0 * d->coeff[i];
    }
    /* Unity gain at DC: the centre tap is 0.5, the others add up to 0.5. */
    for (i = 0; i < TD_HB_PAIRS; ++i)
        d->coeff[i] *= 0.5 / sum;
    td_decimator_reset(d);
}

void td_decimator_reset(td_decimator *d)
{
    memset(d->history, 0, sizeof d->history);
    d->pos = 0;
}

static void push(td_decimator *d, double x)
{
    d->history[d->pos] = x;
    d->pos = d->pos + 1 == TD_HB_TAPS ? 0 : d->pos + 1;
}

static double tap(const td_decimator *d, int age)
{
    int i = d->pos - 1 - age;
    return d->history[i < 0 ? i + TD_HB_TAPS : i];
}

double td_decimator_process(td_decimator *d, double first, double second)
{
    double out;
    int i;
    push(d, first);
    push(d, second);
    out = 0.5 * tap(d, CENTRE);
    for (i = 0; i < TD_HB_PAIRS; ++i)
        out += d->coeff[i] * (tap(d, CENTRE - 2 * i - 1) + tap(d, CENTRE + 2 * i + 1));
    return out;
}
