/* Four-pole transistor ladder low-pass, zero-delay feedback form
 * (V. Zavalishin, "The Art of VA Filter Design"), with a saturating input. */
#include "dsp.h"

#include <math.h>

double td_ladder_process(td_ladder *f, double x, double g, double k)
{
    const double G = g / (1.0 + g);
    const double G2 = G * G;
    const double G4 = G2 * G2;
    /* Output of the four stages that does not depend on this input. */
    const double S = (G2 * G * f->s[0] + G2 * f->s[1] + G * f->s[2] + f->s[3]) / (1.0 + g);
    double u = tanh((x - k * S) / (1.0 + k * G4));
    double y;
    int i;

    /* Newton steps for u = tanh(x - k * (G4 * u + S)). */
    for (i = 0; i < 2; ++i) {
        const double t = tanh(x - k * (G4 * u + S));
        u -= (u - t) / (1.0 + k * G4 * (1.0 - t * t));
    }

    y = u;
    for (i = 0; i < 4; ++i) {
        const double v = (y - f->s[i]) * G;
        y = v + f->s[i];
        f->s[i] = y + v;
    }
    return y;
}
