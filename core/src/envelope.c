#include "dsp.h"
#include "tandem/synth.h"

#include <math.h>

/* The attack charges towards a point above full level and stops at 1, and the
 * decay discharges towards a point just below zero, like an RC circuit. */
#define ATTACK_TARGET 1.3
#define DECAY_TARGET (-0.001)

void td_env_reset(td_env *env)
{
    env->stage = TD_ENV_IDLE;
    env->level = 0.0;
    env->hold = 0;
}

void td_env_set_times(td_env *env, double attack_seconds, double decay_seconds, double rate)
{
    env->attack_coef = 1.0 - exp(-log(ATTACK_TARGET / (ATTACK_TARGET - 1.0)) / (attack_seconds * rate));
    env->decay_coef = 1.0 - exp(-log((1.0 - DECAY_TARGET) / -DECAY_TARGET) / (decay_seconds * rate));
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
    else if (env->stage == TD_ENV_HOLD)
        env->stage = TD_ENV_DECAY;
}

double td_env_next(td_env *env)
{
    switch (env->stage) {
    case TD_ENV_ATTACK:
        env->level += (ATTACK_TARGET - env->level) * env->attack_coef;
        if (env->level >= 1.0) {
            env->level = 1.0;
            env->stage = env->hold ? TD_ENV_HOLD : TD_ENV_DECAY;
        }
        break;
    case TD_ENV_DECAY:
        env->level += (DECAY_TARGET - env->level) * env->decay_coef;
        if (env->level <= 0.0) {
            env->level = 0.0;
            env->stage = TD_ENV_IDLE;
        }
        break;
    default:
        break;
    }
    return env->level;
}
