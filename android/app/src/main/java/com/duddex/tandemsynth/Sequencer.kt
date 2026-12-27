package com.duddex.tandemsynth

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.onClick
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.unit.dp
import kotlin.math.abs
import kotlin.math.roundToInt

private const val DP_PER_SEMITONE = 4f
private val noteNames = listOf("C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B")

/** Name of a MIDI note, with middle C (60) as C4. */
fun noteName(note: Int): String = "${noteNames[note.mod(12)]}${note / 12 - 1}"

private fun signed(offset: Int) = if (offset > 0) "+$offset" else offset.toString().replace('-', '−')

/**
 * The sequencer page: tempo, step length and loop length beside two rows of
 * eight steps. Tap a step to switch it on or off; drag up or down for its pitch.
 */
@Composable
fun Sequencer(state: SynthState, fonts: Fonts) {
    listOf(Param.TEMPO to "TEMPO", Param.STEP_RATE to "STEP", Param.LOOP_LENGTH to "LENGTH")
        .forEachIndexed { row, (param, label) ->
            Knob(state, param, label, 44, 62, fonts, Modifier.offset(28.dp, (17 + 74 * row).dp))
        }
    val length = state.value(Param.LOOP_LENGTH).roundToInt()
    for (i in 0 until SEQ_STEPS) {
        StepCell(
            state, i, fonts,
            sounding = state.seqPosition == i,
            outside = i >= length,
            Modifier.offset((94 + 40 * (i % 8)).dp, (21 + 108 * (i / 8)).dp).size(36.dp, 104.dp),
        )
    }
}

@Composable
private fun StepCell(
    state: SynthState,
    index: Int,
    fonts: Fonts,
    sounding: Boolean,
    outside: Boolean,
    modifier: Modifier,
) {
    val step = state.step(index)
    val text = if (step.on) signed(step.offset) else "off"
    fun toggle() = state.setStep(index, state.step(index).let { it.copy(on = !it.on) })

    Box(
        modifier
            .alpha(if (outside) 0.3f else 1f)
            .semantics {
                contentDescription = "Step ${index + 1}"
                stateDescription = text
                onClick { toggle(); true }
            }
            .pointerInput(index) {
                awaitEachGesture {
                    val down = awaitFirstDown()
                    down.consume()
                    val start = state.step(index).offset
                    var dragging = false
                    var cancelled = true
                    while (true) {
                        val change = awaitPointerEvent().changes.firstOrNull { it.id == down.id } ?: break
                        if (!change.pressed) {
                            cancelled = false
                            break
                        }
                        val dy = change.position.y - down.position.y
                        if (abs(dy) > viewConfiguration.touchSlop) dragging = true
                        if (dragging) {
                            val semitones = (-dy.toDp().value / DP_PER_SEMITONE).roundToInt()
                            state.setStep(index, Step(start + semitones, true))
                        }
                        change.consume()
                    }
                    if (!dragging && !cancelled) toggle()
                }
            },
        contentAlignment = Alignment.TopCenter,
    ) {
        Canvas(Modifier.matchParentSize()) {
            val radius = CornerRadius(4.dp.toPx())
            drawRoundRect(Ink, size = size, cornerRadius = radius)
            drawRoundRect(if (sounding) Amber else Frame, size = size, cornerRadius = radius, style = Stroke(1.5f.dp.toPx()))
            drawLamp(Offset(size.width / 2, 10.dp.toPx()), 7.dp.toPx(), sounding)

            // Pitch: a marker above or below the root line.
            val top = 20.dp.toPx()
            val bottom = size.height - 20.dp.toPx()
            val middle = (top + bottom) / 2
            drawLine(Frame, Offset(8.dp.toPx(), middle), Offset(size.width - 8.dp.toPx(), middle), 1.dp.toPx())
            if (step.on) {
                val y = middle - step.offset / SEQ_MAX_OFFSET.toFloat() * (bottom - top) / 2
                drawRect(
                    Cream.copy(alpha = 0.35f),
                    Offset(size.width / 2 - 2.dp.toPx(), minOf(y, middle)),
                    Size(4.dp.toPx(), abs(y - middle)),
                )
                drawRoundRect(
                    Orange,
                    Offset(6.dp.toPx(), y - 4.dp.toPx()),
                    Size(size.width - 12.dp.toPx(), 8.dp.toPx()),
                    CornerRadius(2.dp.toPx()),
                )
            }
        }
        Label(
            text, 11f, fonts.condensed, Modifier.offset(y = 88.dp).width(36.dp),
            color = if (step.on) Amber else Frame, spacing = 0.4f,
        )
    }
}
