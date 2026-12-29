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

    @Test
    fun aKeyboardForEachWidth() {
        fun keys(widthDp: Int, tablet: Boolean) = keyboardFor(widthDp.toFloat(), tablet).let { it.lowNote to it.keys }
        assertEquals(60 to 13, keys(300, false))
        assertEquals(48 to 18, keys(11 * 38, false))
        assertEquals(48 to 18, keys(15 * 38 - 1, false))
        assertEquals(48 to 25, keys(15 * 38, false))
        assertEquals(36 to 37, keys(22 * 38, false))
        assertEquals(36 to 49, keys(29 * 38, false))
        assertEquals(24 to 61, keys(60 * 38, false))
        assertEquals(48 to 25, keys(21 * 52, true))
        assertEquals(41 to 32, keys(22 * 52, true))
        assertEquals(36 to 49, keys(29 * 52, true))
    }

    @Test
    fun keyboardFromF() {
        val layout = KeyboardLayout(41, 32)
        assertEquals(0, keyAt(Offset(1f, 90f), 190f, 100f, layout)) // F
        assertEquals(31, keyAt(Offset(189f, 90f), 190f, 100f, layout)) // C
        assertEquals(1, keyAt(Offset(10f, 20f), 190f, 100f, layout)) // F sharp
        assertEquals(10f, keyRect(2, 190f, 100f, layout).left) // G
    }
}
