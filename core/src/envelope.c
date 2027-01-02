#include "dsp.h"
#include "tandem/synth.h"

#include <math.h>

/* The attack charges towards a point above full level and stops at 1, and the
 * decay discharges towards a point just below zero, like an RC circuit. */
#define ATTACK_TARGET 1.3
#define DECAY_TARGET (-0.001)

/* The amp decay was fitted to a recording of the hardware: it stays loud longer
 * than a plain exponential and then drops away faster. With u running from 0 to
 * 1 over the decay time, the level is exp(-(LINEAR * u + LATE * u^POWER)),
 * which ends 82 dB down. */
#define AMP_DECAY_LINEAR 3.93
#define AMP_DECAY_LATE 5.50
#define AMP_DECAY_POWER 4.85

void td_env_reset(td_env *env)
{
    env->stage = TD_ENV_IDLE;
    env->level = 0.0;
    env->decay_phase = 0.0;
    env->hold = 0;
    env->loop = 0;
}

void td_env_set_times(td_env *env, double attack_seconds, double decay_seconds, double rate)
{
    env->attack_coef = 1.0 - exp(-log(ATTACK_TARGET / (ATTACK_TARGET - 1.0)) / (attack_seconds * rate));
    env->decay_coef = 1.0 - exp(-log((1.0 - DECAY_TARGET) / -DECAY_TARGET) / (decay_seconds * rate));
    env->decay_step = 1.0 / (decay_seconds * rate);
}

void td_env_trigger(td_env *env)
{
    if (env->stage != TD_ENV_ATTACK)
        env->stage = TD_ENV_ATTACK;
}

void td_env_set_hold(td_env *env, int hold)
{
    hold = hold != 0;
    if (hold == env->hold)
        return;
    env->hold = hold;
    if (hold)
        td_env_trigger(env);
    else if (env->stage == TD_ENV_HOLD) {
        env->stage = TD_ENV_DECAY;
        env->decay_phase = 0.0;
    }
}

void td_env_set_loop(td_env *env, int loop)
{
    loop = loop != 0;
    if (loop == env->loop)
        return;
    env->loop = loop;
    if (loop && env->stage == TD_ENV_HOLD) {
        env->stage = TD_ENV_DECAY;
        env->decay_phase = 0.0;
    } else if (loop ? env->stage == TD_ENV_IDLE : env->hold) {
        td_env_trigger(env);
    }
}

/* The decay has reached silence. */
static void end_decay(td_env *env)
{
    env->level = 0.0;
    env->stage = env->loop ? TD_ENV_ATTACK : TD_ENV_IDLE;
}

double td_env_next(td_env *env)
{
    switch (env->stage) {
    case TD_ENV_ATTACK:
        env->level += (ATTACK_TARGET - env->level) * env->attack_coef;
        if (env->level >= 1.0) {
            env->level = 1.0;
            env->stage = env->hold && !env->loop ? TD_ENV_HOLD : TD_ENV_DECAY;
            env->decay_phase = 0.0;
        }
        break;
    case TD_ENV_DECAY:
        env->level += (DECAY_TARGET - env->level) * env->decay_coef;
        if (env->level <= 0.0)
            end_decay(env);
        break;
    default:
        break;
    }
    return env->level;
}

double td_env_next_amp(td_env *env)
{
    double u;
    if (env->stage != TD_ENV_DECAY)
        return td_env_next(env);
    env->decay_phase += env->decay_step;
    u = env->decay_phase;
    if (u >= 1.0) {
        end_decay(env);
    } else {
        env->level = exp(-(AMP_DECAY_LINEAR * u + AMP_DECAY_LATE * pow(u, AMP_DECAY_POWER)));
    }
    return env->level;
}
