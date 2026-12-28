package com.duddex.tandemsynth

/**
 * Keeps the engine's gate open while anything is held down: a finger on a key,
 * a MIDI note or TRIG. Called from the UI and MIDI threads.
 */
class Gate(private val synth: SynthApi) {
    private val held = mutableSetOf<Any>()

    @Synchronized
    fun set(source: Any, down: Boolean) {
        val changed = if (down) held.add(source) else held.remove(source)
        if (changed) synth.setGate(held.isNotEmpty())
    }

    @Synchronized
    fun releaseIf(matches: (Any) -> Boolean) {
        if (held.removeAll(matches)) synth.setGate(held.isNotEmpty())
    }

    fun releaseAll() = releaseIf { true }
}
