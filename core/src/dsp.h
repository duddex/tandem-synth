/* Internal building blocks. Shared with the tests, not part of the API. */
#ifndef TANDEM_DSP_H
#define TANDEM_DSP_H

#define TD_PI 3.14159265358979323846

/* ---- Attack/decay envelope ---- */

typedef enum td_env_stage {
    TD_ENV_IDLE,
    TD_ENV_ATTACK,
    TD_ENV_DECAY,
    TD_ENV_HOLD
} td_env_stage;

typedef struct td_env {
    td_env_stage stage;
    double level;
    double attack_coef;
    double decay_coef;
    double decay_step;  /* share of the amp decay passed per sample */
    double decay_phase; /* 0..1 through the amp decay */
    int hold;
    int loop; /* restarts the attack when the decay ends; overrides hold */
} td_env;

void td_env_reset(td_env *env);
void td_env_set_times(td_env *env, double attack_seconds, double decay_seconds, double rate);
/* Ignored during the attack. Otherwise the attack restarts from the
 * current level. */
void td_env_trigger(td_env *env);
void td_env_set_hold(td_env *env, int hold);
void td_env_set_loop(td_env *env, int loop);
double td_env_next(td_env *env);
/* The same, with the amp envelope's decay: see envelope.c. */
double td_env_next_amp(td_env *env);

/* ---- Oscillator ---- */

typedef struct td_osc {
    double phase; /* 0..1 */
    int cycle;    /* counts periods for the divided PWM sawtooth */
} td_osc;

/* dt is frequency divided by sample rate. */
double td_osc_next(td_osc *osc, double dt, int wave, int divide);
/* Duty cycle of the PWM pulse during the given period of the divided saw. */
double td_pwm_width(int cycle, int divide);

/* ---- Ladder filter ---- */

typedef struct td_ladder {
    double s[4];
} td_ladder;

/* g = tan(pi * cutoff / rate); k is the feedback gain (4 = oscillation). */
double td_ladder_process(td_ladder *filter, double x, double g, double k);

/* ---- Half-band decimator (2:1) ---- */

#define TD_HB_PAIRS 12
#define TD_HB_TAPS (4 * TD_HB_PAIRS - 1)

typedef struct td_decimator {
    double coeff[TD_HB_PAIRS];
    double history[TD_HB_TAPS];
    int pos;
} td_decimator;

void td_decimator_init(td_decimator *d);
void td_decimator_reset(td_decimator *d);
double td_decimator_process(td_decimator *d, double first, double second);

#endif
