package com.duddex.tandemsynth

/**
 * Picks the notes out of a MIDI byte stream. Handles running status, messages
 * split between packets, real-time bytes and system exclusive. A note-on with
 * velocity 0 is a note off.
 */
class MidiParser(private val onKey: (channel: Int, note: Int, down: Boolean) -> Unit) {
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
                status and 0xf0 == 0x90 || status and 0xf0 == 0x80 -> {
                    if (note < 0) {
                        note = byte
                    } else {
                        onKey(status and 0x0f, note, status and 0xf0 == 0x90 && byte > 0)
                        note = -1
                    }
                }
            }
        }
    }
}
