package com.duddex.tandemsynth

import android.content.SharedPreferences
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue

const val MAX_OCTAVE_SHIFT = 2

/** Buffer setting that lets the engine choose. */
const val BUFFER_AUTO = 0

/** What covers the oscillator section. */
enum class Page { OSCILLATORS, EFFECTS, SEQUENCER }

data class Step(val offset: Int, val on: Boolean)

private val DEFAULT_PATTERN = listOf<Int?>(0, 0, 12, null, 7, 0, 3, null, 0, 0, 12, 10, 7, null, -5, 3)
    .map { if (it == null) Step(0, false) else Step(it, true) }

/** Panel state, kept in step with the engine and saved between runs. */
class SynthState(val synth: SynthApi, private val preferences: SharedPreferences?) {
    private val values = List(Param.COUNT) { mutableFloatStateOf(synth.paramDefault(it)) }

    /** Keys and TRIG that are down. */
    val gate = Gate(synth)
    var loop by mutableStateOf(false)
        private set
    private val envelopeValues = List(2) { mutableFloatStateOf(0f) }
    private var octaveState by mutableIntStateOf(0)
    var octave: Int
        get() = octaveState
        set(shift) {
            octaveState = shift.coerceIn(-MAX_OCTAVE_SHIFT, MAX_OCTAVE_SHIFT)
        }
    var page by mutableStateOf(Page.OSCILLATORS)
    private val stepValues = List(SEQ_STEPS) { mutableStateOf(DEFAULT_PATTERN[it]) }
    var playing by mutableStateOf(false)
        private set
    var seqPosition by mutableIntStateOf(-1)
        private set
    var seqRoot by mutableIntStateOf(48)
        private set
    val effectsOn: Boolean
        get() = value(Param.DELAY_MIX) > 0f || value(Param.REVERB_MIX) > 0f
    var midiActive by mutableStateOf(false)
    var bufferBursts by mutableIntStateOf(BUFFER_AUTO)

    init {
        preferences?.let { saved ->
            for (i in 0 until Param.COUNT) {
                // Freeze is not restored: there would be no tail to hold.
                if (i != Param.REVERB_FREEZE) {
                    values[i].floatValue = saved.getFloat(synth.paramId(i), values[i].floatValue)
                }
            }
            saved.getString("steps", null)?.split(",")?.forEachIndexed { i, text ->
                val code = text.toIntOrNull()
                if (i < SEQ_STEPS && code != null) {
                    stepValues[i].value = Step((code shr 1).coerceIn(-SEQ_MAX_OFFSET, SEQ_MAX_OFFSET), code and 1 == 1)
                }
            }
            octave = saved.getInt("octave", 0)
            // Earlier versions always stored their default of 2, so only another size was chosen.
            val old = saved.getInt("buffer_bursts", 2).let { if (it == 2) BUFFER_AUTO else it }
            bufferBursts = saved.getInt("buffer", old)
        }
        for (i in 0 until Param.COUNT) synth.setParam(i, values[i].floatValue)
        for (i in 0 until SEQ_STEPS) send(i)
        // The engine outlives the screen; a new screen starts stopped, Loop off.
        synth.setLoop(false)
        synth.setGate(false)
        synth.setPlaying(false)
        seqRoot = synth.seqRoot()
    }

    fun step(index: Int): Step = stepValues[index].value

    fun setStep(index: Int, step: Step) {
        stepValues[index].value = step.copy(offset = step.offset.coerceIn(-SEQ_MAX_OFFSET, SEQ_MAX_OFFSET))
        send(index)
    }

    private fun send(index: Int) = step(index).let { synth.setStep(index, it.offset, it.on) }

    fun play(start: Boolean) {
        // LOOP and the sequencer exclude each other: starting one ends the other.
        if (start && loop) toggleLoop()
        playing = start
        synth.setPlaying(start)
        if (!start) seqPosition = -1
    }

    /** Reads back what the audio thread is doing. */
    fun followSequencer() {
        seqPosition = if (playing) synth.seqPosition() else -1
        seqRoot = synth.seqRoot()
    }

    fun value(param: Int): Float = values[param].floatValue

    fun set(param: Int, value: Float) {
        values[param].floatValue = value
        synth.setParam(param, value)
    }

    /** A MIDI control change sets its knob, if it has one. */
    fun control(controller: Int, setting: Int) {
        val param = synth.ccParam(controller)
        if (param >= 0) set(param, synth.ccValue(param, setting))
    }

    fun toggleLoop() {
        if (!loop && playing) play(false)
        loop = !loop
        synth.setLoop(loop)
    }

    /** The filter (0) or amp (1) envelope's level, as last read back. */
    fun envelope(index: Int): Float = envelopeValues[index].floatValue

    fun followEnvelopes() {
        envelopeValues.forEachIndexed { i, value -> value.floatValue = synth.envelopeLevel(i) }
    }

    fun save() {
        val editor = preferences?.edit() ?: return
        for (i in 0 until Param.COUNT) editor.putFloat(synth.paramId(i), values[i].floatValue)
        editor.putString("steps", (0 until SEQ_STEPS).joinToString(",") { "${step(it).offset * 2 + if (step(it).on) 1 else 0}" })
        editor.putInt("octave", octave).putInt("buffer", bufferBursts).apply()
    }
}
