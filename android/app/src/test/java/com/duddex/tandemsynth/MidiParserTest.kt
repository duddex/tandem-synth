package com.duddex.tandemsynth

import org.junit.Assert.assertEquals
import org.junit.Test

class MidiParserTest {
    private val notes = mutableListOf<Int>()
    private val released = mutableListOf<Int>()
    private val parser = MidiParser { _, note, down -> (if (down) notes else released).add(note) }

    private fun send(vararg bytes: Int) {
        val data = ByteArray(bytes.size) { bytes[it].toByte() }
        parser.parse(data, 0, data.size)
    }

    @Test
    fun noteOnOnAnyChannel() {
        send(0x90, 60, 100, 0x9f, 62, 1)
        assertEquals(listOf(60, 62), notes)
    }

    @Test
    fun velocityZeroAndNoteOffReleaseTheKey() {
        send(0x90, 60, 0, 0x80, 61, 64, 62, 0)
        assertEquals(emptyList<Int>(), notes)
        assertEquals(listOf(60, 61, 62), released)
    }

    @Test
    fun runningStatusAcrossPackets() {
        send(0x90, 40, 90, 41)
        send(90, 42, 90)
        assertEquals(listOf(40, 41, 42), notes)
    }

    @Test
    fun realTimeBytesInsideAMessage() {
        send(0x90, 0xf8, 50, 0xfe, 80)
        assertEquals(listOf(50), notes)
    }

    @Test
    fun systemExclusiveAndControllersAreSkipped() {
        send(0xf0, 1, 2, 3, 0xf7, 4, 5, 0xb0, 7, 127, 0x90, 45, 10)
        assertEquals(listOf(45), notes)
    }
}
