package com.duddex.tandemsynth

/**
 * Picks the note-on messages out of a MIDI byte stream. Handles running status,
 * messages split between packets, real-time bytes and system exclusive.
 * Velocity 0 means note off, which this synth ignores.
 */
class MidiParser(private val onNoteOn: (Int) -> Unit) {
    private var status = 0
    private var note = -1

    fun parse(data: ByteArray, offset: Int, count: Int) {
        for (i in offset until offset + count) {
            val byte = data[i].toInt() and 0xff
            when {
                byte >= 0xf8 -> Unit // real time: may appear anywhere
                byte >= 0x80 -> {
                    status = if (byte < 0xf0) byte else 0 // system messages end running status
                    note = -1
                }
                status and 0xf0 == 0x90 -> {
                    if (note < 0) {
                        note = byte
                    } else {
                        if (byte > 0) onNoteOn(note)
                        note = -1
                    }
                }
            }
        }
    }
}
