package com.duddex.tandemsynth

import androidx.compose.ui.geometry.Offset
import org.junit.Assert.assertEquals
import org.junit.Test

class KeyboardTest {
    private val width = 22 * 30f
    private val height = 100f

    @Test
    fun endsAreC() {
        assertEquals(0, keyAt(Offset(1f, 90f), width, height))
        assertEquals(36, keyAt(Offset(width - 1f, 90f), width, height))
    }

    @Test
    fun blackKeysLieOnTop() {
        assertEquals(1, keyAt(Offset(30f, 20f), width, height))
        assertEquals(2, keyAt(Offset(32f, 90f), width, height))
    }

    @Test
    fun outsideIsNoKey() {
        assertEquals(-1, keyAt(Offset(-5f, 50f), width, height))
        assertEquals(-1, keyAt(Offset(10f, 120f), width, height))
    }
}
