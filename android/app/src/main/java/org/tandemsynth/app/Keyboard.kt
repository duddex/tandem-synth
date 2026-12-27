package org.tandemsynth.app

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.runtime.Composable
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.drawIntoCanvas
import androidx.compose.ui.graphics.nativeCanvas
import androidx.compose.ui.graphics.toArgb
import androidx.compose.ui.input.pointer.PointerId
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

/** MIDI note of the leftmost key at octave shift 0, as in the C core's header. */
const val KEYBOARD_LOW_NOTE = 36
const val KEYBOARD_KEYS = 37 // three octaves, C to C
private const val WHITE_KEYS = 22

fun isBlackKey(key: Int): Boolean = key % 12 in intArrayOf(1, 3, 6, 8, 10)

private fun whiteKeysBelow(key: Int): Int = (0 until key).count { !isBlackKey(it) }

/** Outline of a key, counted from the leftmost one. */
fun keyRect(key: Int, width: Float, height: Float): Rect {
    val white = width / WHITE_KEYS
    val x = whiteKeysBelow(key) * white
    return if (isBlackKey(key)) {
        Rect(x - white * 0.32f, 0f, x + white * 0.32f, height * 0.6f)
    } else {
        Rect(x, 0f, x + white, height)
    }
}

/** The key under a point, or -1. Black keys lie on top. */
fun keyAt(point: Offset, width: Float, height: Float): Int {
    for (black in booleanArrayOf(true, false)) {
        for (key in 0 until KEYBOARD_KEYS) {
            if (isBlackKey(key) == black && keyRect(key, width, height).contains(point)) return key
        }
    }
    return -1
}

/** Multi-touch keys; sliding across them plays each one. */
@Composable
fun Keyboard(state: SynthState, modifier: Modifier = Modifier) {
    val touches = remember { mutableStateMapOf<PointerId, Int>() }
    val assets = LocalContext.current.assets
    val labelFace = remember {
        android.graphics.Typeface.createFromAsset(assets, "fonts/BarlowCondensed-SemiBold.ttf")
    }

    Canvas(
        modifier
            .semantics { contentDescription = "Keyboard" }
            .pointerInput(Unit) {
                awaitEachGesture {
                    do {
                        val event = awaitPointerEvent()
                        for (change in event.changes) {
                            if (!change.pressed) {
                                touches.remove(change.id)
                                continue
                            }
                            val key = keyAt(change.position, size.width.toFloat(), size.height.toFloat())
                            if (key != (touches[change.id] ?: -1)) {
                                if (key < 0) {
                                    touches.remove(change.id)
                                } else {
                                    touches[change.id] = key
                                    state.synth.noteOn(KEYBOARD_LOW_NOTE + 12 * state.octave + key)
                                }
                            }
                            change.consume()
                        }
                    } while (event.changes.any { it.pressed })
                    touches.clear()
                }
            },
    ) {
        val down = touches.values.toSet()
        val radius = CornerRadius(5.dp.toPx())
        val gap = 2.dp.toPx()
        drawRect(Color(0xff0b0b0b))
        val paint = android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG).apply {
            color = Color(0xff4a4434).toArgb()
            textAlign = android.graphics.Paint.Align.CENTER
            textSize = 12.sp.toPx()
            typeface = labelFace
        }
        for (key in 0 until KEYBOARD_KEYS) {
            if (isBlackKey(key)) continue
            val r = keyRect(key, size.width, size.height)
            drawRoundRect(
                if (key in down) Orange else Color(0xfff4eeda),
                Offset(r.left, -radius.y), Size(r.width - gap, r.height + radius.y), radius,
            )
            drawRect(Color(0x22000000), Offset(r.left, r.bottom - 6.dp.toPx()), Size(r.width - gap, 3.dp.toPx()))
            if (key % 12 == 0) {
                drawIntoCanvas {
                    it.nativeCanvas.drawText("C${2 + state.octave + key / 12}", r.center.x - gap / 2, r.bottom - 9.dp.toPx(), paint)
                }
            }
        }
        for (key in 0 until KEYBOARD_KEYS) {
            if (!isBlackKey(key)) continue
            val r = keyRect(key, size.width, size.height)
            drawRoundRect(
                if (key in down) Color(0xffa86c34) else Color(0xff161616),
                Offset(r.left, -radius.y), Size(r.width, r.height + radius.y), radius,
            )
            drawRect(Color(0xff333333), Offset(r.left + 1.dp.toPx(), r.bottom - 8.dp.toPx()), Size(r.width - 2.dp.toPx(), 5.dp.toPx()))
        }
    }
}
