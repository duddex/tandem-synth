package com.duddex.tandemsynth

object NativeSynth : SynthApi {
    init {
        System.loadLibrary("tandem_jni")
        check(paramCount() == Param.COUNT) { "Parameter list is out of step with the C code" }
    }

    external fun start(): Boolean
    external fun stop()
    external fun setBufferBursts(bursts: Int)
    external fun streamInfo(): String
    private external fun paramCount(): Int

    external override fun setParam(param: Int, value: Float)
    external override fun noteOn(note: Int)
    external override fun trigger()
    external override fun setLoop(loop: Boolean)
    external override fun envelopeLevel(envelope: Int): Float
    external override fun setGate(open: Boolean)
    external override fun setPlaying(playing: Boolean)
    external override fun setStep(step: Int, offset: Int, on: Boolean)
    external override fun seqPosition(): Int
    external override fun seqRoot(): Int
    external override fun quantize(scale: Int, hz: Float): Float
    external override fun ccParam(controller: Int): Int
    external override fun ccValue(param: Int, setting: Int): Float
    external override fun paramId(param: Int): String
    external override fun paramName(param: Int): String
    external override fun paramDefault(param: Int): Float
    external override fun toNormalised(param: Int, value: Float): Float
    external override fun fromNormalised(param: Int, normalised: Float): Float
    external override fun format(param: Int, value: Float): String
}
