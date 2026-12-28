package com.duddex.tandemsynth

/**
 * Picks the notes and control changes out of a MIDI byte stream. Handles running
 * status, messages split between packets, real-time bytes and system exclusive.
 * A note-on with velocity 0 is a note off.
 */
class MidiParser(
    private val onControl: (controller: Int, value: Int) -> Unit = { _, _ -> },
    private val onKey: (channel: Int, note: Int, down: Boolean) -> Unit,
) {
    private var status = 0
    private var first = -1 // first data byte: a note or controller number

    fun parse(data: ByteArray, offset: Int, count: Int) {
        for (i in offset until offset + count) {
            val byte = data[i].toInt() and 0xff
            when {
                byte >= 0xf8 -> Unit // real time: may appear anywhere
                byte >= 0x80 -> {
                    status = if (byte < 0xf0) byte else 0 // system messages end running status
                    first = -1
                }
                status and 0xf0 in intArrayOf(0x80, 0x90, 0xb0) -> {
                    if (first < 0) {
                        first = byte
                    } else {
                        if (status and 0xf0 == 0xb0) {
                            onControl(first, byte)
                        } else {
                            onKey(status and 0x0f, first, status and 0xf0 == 0x90 && byte > 0)
                        }
                        first = -1
                    }
                }
            }
        }
    }
}
