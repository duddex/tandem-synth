package org.tandemsynth.app

import android.content.SharedPreferences
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue

const val MAX_OCTAVE_SHIFT = 2

/** Panel state, kept in step with the engine and saved between runs. */
class SynthState(val synth: SynthApi, private val preferences: SharedPreferences?) {
    private val values = List(Param.COUNT) { mutableFloatStateOf(synth.paramDefault(it)) }

    var hold by mutableStateOf(false)
        private set
    private var octaveState by mutableIntStateOf(0)
    var octave: Int
        get() = octaveState
        set(shift) {
            octaveState = shift.coerceIn(-MAX_OCTAVE_SHIFT, MAX_OCTAVE_SHIFT)
        }
    /** Whether the effects page covers the oscillators. */
    var showEffects by mutableStateOf(false)
    val effectsOn: Boolean
        get() = value(Param.DELAY_MIX) > 0f || value(Param.REVERB_MIX) > 0f
    var midiActive by mutableStateOf(false)
    var bufferBursts by mutableIntStateOf(2)

    init {
        preferences?.let { saved ->
            for (i in 0 until Param.COUNT) {
                values[i].floatValue = saved.getFloat(synth.paramId(i), values[i].floatValue)
            }
            octave = saved.getInt("octave", 0)
            bufferBursts = saved.getInt("buffer_bursts", 2)
        }
        for (i in 0 until Param.COUNT) synth.setParam(i, values[i].floatValue)
        // The engine outlives the screen; a new screen starts with Hold off.
        synth.setHold(false)
    }

    fun value(param: Int): Float = values[param].floatValue

    fun set(param: Int, value: Float) {
        values[param].floatValue = value
        synth.setParam(param, value)
    }

    fun toggleHold() {
        hold = !hold
        synth.setHold(hold)
    }

    fun save() {
        val editor = preferences?.edit() ?: return
        for (i in 0 until Param.COUNT) editor.putFloat(synth.paramId(i), values[i].floatValue)
        editor.putInt("octave", octave).putInt("buffer_bursts", bufferBursts).apply()
    }
}
