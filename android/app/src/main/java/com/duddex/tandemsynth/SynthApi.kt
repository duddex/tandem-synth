package com.duddex.tandemsynth

/** Parameter indices: `tandem_param`, then `tandem_fx_param`, then `tandem_seq_param`. */
object Param {
    const val VCO1_FREQ = 0
    const val VCO1_WAVE = 1
    const val VCO1_LEVEL = 2
    const val VCO1_PWM_DIVIDE = 3
    const val VCO2_FREQ = 4
    const val VCO2_WAVE = 5
    const val VCO2_LEVEL = 6
    const val VCO2_PWM_DIVIDE = 7
    const val CUTOFF = 8
    const val RESONANCE = 9
    const val EG_AMOUNT = 10
    const val VCF_ATTACK = 11
    const val VCF_DECAY = 12
    const val VCA_ATTACK = 13
    const val VCA_DECAY = 14
    const val VOLUME = 15

    const val DELAY_TIME = 16
    const val DELAY_REPEATS = 17
    const val DELAY_WOW = 18
    const val DELAY_MIX = 19
    const val REVERB_DECAY = 20
    const val REVERB_TONE = 21
    const val REVERB_MIX = 22
    const val DELAY_SYNC = 23

    const val REVERB_TYPE = 24
    const val REVERB_PREDELAY = 25
    const val REVERB_MOD = 26
    const val REVERB_FREEZE = 27

    const val TEMPO = 28
    const val STEP_RATE = 29
    const val LOOP_LENGTH = 30
    const val COUNT = 31
}

const val SEQ_STEPS = 16
const val SEQ_MAX_OFFSET = 24

const val WAVE_PWM = 2

/** What the user interface needs from the sound engine. */
interface SynthApi {
    fun setParam(param: Int, value: Float)
    fun noteOn(note: Int)
    fun trigger()
    fun setHold(hold: Boolean)
    /** Open while a key or TRIG is down, which sustains the envelopes. */
    fun setGate(open: Boolean)
    fun setPlaying(playing: Boolean)
    fun setStep(step: Int, offset: Int, on: Boolean)
    /** The sounding step, or -1 when stopped. */
    fun seqPosition(): Int
    /** The note the step offsets count from; keys move it while playing. */
    fun seqRoot(): Int

    /** The parameter a MIDI controller number sets, or -1. */
    fun ccParam(controller: Int): Int
    /** The value a controller's 7-bit setting stands for. */
    fun ccValue(param: Int, setting: Int): Float

    fun paramId(param: Int): String
    fun paramName(param: Int): String
    fun paramDefault(param: Int): Float
    fun toNormalised(param: Int, value: Float): Float
    fun fromNormalised(param: Int, normalised: Float): Float
    fun format(param: Int, value: Float): String
}
