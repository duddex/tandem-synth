package com.duddex.tandemsynth

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.onClick
import androidx.compose.ui.semantics.role
import androidx.compose.ui.semantics.selected
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.setProgress
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.sin

private const val DRAG_RANGE_DP = 220f
private const val FINE_DISTANCE_DP = 50f
private const val DOUBLE_TAP_MS = 300L

/**
 * Label, knob and readout. Drag up or down to turn; move the finger sideways
 * while dragging for finer steps; double tap for the default.
 */
@Composable
fun Knob(
    state: SynthState,
    param: Int,
    label: String,
    size: Int,
    width: Int,
    fonts: Fonts,
    modifier: Modifier = Modifier,
    dimmed: Boolean = false,
    readoutOverride: String? = null,
) {
    val synth = state.synth
    val value = state.value(param)
    val position = synth.toNormalised(param, value)
    val readout = readoutOverride ?: synth.format(param, value)
    val name = remember(param) { synth.paramName(param) }

    Column(modifier.width(width.dp), horizontalAlignment = Alignment.CenterHorizontally) {
        Label(label, 11f, fonts.condensed, Modifier.height(14.dp))
        Canvas(
            Modifier
                .size(size.dp)
                .alpha(if (dimmed) 0.4f else 1f)
                .semantics {
                    contentDescription = name
                    stateDescription = readout
                    setProgress { target ->
                        state.set(param, synth.fromNormalised(param, target))
                        true
                    }
                }
                .pointerInput(param) {
                    var lastTap = 0L
                    awaitEachGesture {
                        val down = awaitFirstDown()
                        down.consume()
                        // Tracked apart from the value so stepped knobs can
                        // collect small movements.
                        var drag = synth.toNormalised(param, state.value(param))
                        var lastY = down.position.y
                        var moved = false
                        var upTime = down.uptimeMillis
                        while (true) {
                            val change = awaitPointerEvent().changes.firstOrNull { it.id == down.id } ?: break
                            upTime = change.uptimeMillis
                            if (!change.pressed) break
                            val dy = change.position.y - lastY
                            lastY = change.position.y
                            if (abs(change.position.y - down.position.y) > viewConfiguration.touchSlop) moved = true
                            val sideways = abs(change.position.x - down.position.x).toDp().value
                            val fine = 1f + (sideways / FINE_DISTANCE_DP).let { it * it }
                            drag = (drag - dy.toDp().value / DRAG_RANGE_DP / fine).coerceIn(0f, 1f)
                            state.set(param, synth.fromNormalised(param, drag))
                            change.consume()
                        }
                        if (!moved && upTime - down.uptimeMillis < DOUBLE_TAP_MS) {
                            if (down.uptimeMillis - lastTap < DOUBLE_TAP_MS) {
                                state.set(param, synth.paramDefault(param))
                            }
                            lastTap = down.uptimeMillis
                        }
                    }
                },
        ) { drawKnob(position) }
        Label(readout, 11f, fonts.condensed, color = Amber, spacing = 0.6f)
    }
}

private fun DrawScope.drawKnob(position: Float) {
    val unit = size.minDimension / 100f
    fun at(radius: Float, degrees: Float): Offset {
        val a = degrees * PI.toFloat() / 180f
        return Offset(center.x + radius * unit * sin(a), center.y - radius * unit * cos(a))
    }
    for (i in 0..10) {
        val major = i % 5 == 0
        val degrees = -135f + 27f * i
        drawLine(Cream, at(if (major) 41f else 43f, degrees), at(49f, degrees), (if (major) 2.4f else 1.4f) * unit)
    }
    drawCircle(Color(0x59000000), 36 * unit, center + Offset(0f, 3 * unit))
    drawCircle(Color(0xff121212), 36 * unit)
    drawCircle(Color(0xff4a4a4a), 36 * unit, style = Stroke(1.5f * unit))
    drawCircle(Color(0xff232323), 30 * unit)
    for (i in 0 until 30) drawLine(Color.Black, at(26f, i * 12f), at(31f, i * 12f), 3f * unit)
    drawCircle(Color(0xffcfc9b8), 21 * unit)
    drawCircle(Color(0xff8d877a), 21 * unit, style = Stroke(2f * unit))
    val degrees = -135f + 270f * position
    drawLine(Color(0xfffff8e4), at(20f, degrees), at(34f, degrees), 5f * unit, StrokeCap.Round)
    drawLine(Color(0xff121212), at(2f, degrees), at(19f, degrees), 5f * unit, StrokeCap.Round)
}

private val waveNames = listOf("Saw", "Pulse", "PWM")
private val waveShapes = listOf(
    listOf(2 to 15, 13 to 3, 13 to 15, 24 to 3, 24 to 15),
    listOf(2 to 15, 2 to 3, 8 to 3, 8 to 15, 14 to 15, 14 to 3, 20 to 3, 20 to 15, 26 to 15),
    listOf(2 to 15, 2 to 3, 4 to 3, 4 to 15, 8 to 15, 8 to 3, 17 to 3, 17 to 15, 20 to 15, 20 to 3, 22 to 3, 22 to 15, 26 to 15),
)

@Composable
fun WaveSwitch(state: SynthState, param: Int, fonts: Fonts, modifier: Modifier = Modifier) {
    val selected = state.value(param).toInt()
    val name = remember(param) { state.synth.paramName(param) }
    Row(
        modifier.background(Frame, RoundedCornerShape(5.dp)).padding(3.dp),
        horizontalArrangement = Arrangement.spacedBy(2.dp),
    ) {
        waveNames.forEachIndexed { index, wave ->
            val on = index == selected
            val foreground = if (on) Ink else Cream
            Column(
                Modifier
                    .size(38.dp, 46.dp)
                    .background(if (on) Cream else Ink)
                    .semantics {
                        contentDescription = "$name $wave"
                        role = Role.RadioButton
                        this.selected = on
                        onClick { state.set(param, index.toFloat()); true }
                    }
                    .pointerInput(param, index) {
                        awaitEachGesture {
                            awaitFirstDown().consume()
                            state.set(param, index.toFloat())
                        }
                    },
                horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.Center,
            ) {
                Canvas(Modifier.size(28.dp, 18.dp)) {
                    val path = Path()
                    waveShapes[index].forEachIndexed { i, (x, y) ->
                        if (i == 0) path.moveTo(x.dp.toPx(), y.dp.toPx()) else path.lineTo(x.dp.toPx(), y.dp.toPx())
                    }
                    drawPath(path, foreground, style = Stroke(2.dp.toPx()))
                }
                Label(wave.uppercase(), 11f, fonts.condensed, color = foreground, spacing = 0.8f)
            }
        }
    }
}

fun DrawScope.drawLamp(centre: Offset, diameter: Float, on: Boolean, color: Color = Amber) {
    val dark = if (color == Red) Color(0xff4a1f1c) else Color(0xff4a3520)
    if (on) {
        drawCircle(
            Brush.radialGradient(listOf(color.copy(alpha = 0.7f), color.copy(alpha = 0f)), centre, diameter * 1.3f),
            diameter * 1.3f,
            centre,
        )
    }
    drawCircle(if (on) color else dark, diameter / 2, centre)
}

/** Cream push button that acts as soon as it is touched. */
@Composable
fun PushButton(
    text: String,
    modifier: Modifier,
    fonts: Fonts,
    lamp: Boolean? = null,
    lampColor: Color = Red,
    textSize: Float = 14f,
    description: String = text,
    narrow: Boolean = false,
    caption: String? = null,
    onRelease: () -> Unit = {},
    onPress: () -> Unit,
) {
    var down by remember { mutableStateOf(false) }
    val press by rememberUpdatedState(onPress)
    val release by rememberUpdatedState(onRelease)
    Box(
        modifier
            .semantics {
                contentDescription = description
                role = Role.Button
                onClick { press(); release(); true }
            }
            .pointerInput(Unit) {
                awaitEachGesture {
                    awaitFirstDown().consume()
                    down = true
                    press()
                    try {
                        do {
                            val event = awaitPointerEvent()
                        } while (event.changes.any { it.pressed })
                    } finally {
                        down = false
                        release()
                    }
                }
            },
        contentAlignment = Alignment.Center,
    ) {
        Canvas(Modifier.matchParentSize()) {
            val face = Size(size.width, size.height - 3.dp.toPx())
            val radius = CornerRadius(5.dp.toPx())
            val top = Offset(0f, if (down) 2.dp.toPx() else 0f)
            drawRoundRect(Color.Black, Offset(0f, 3.dp.toPx()), face, radius)
            drawRoundRect(Cream, top, face, radius)
            drawRoundRect(Color.Black, top, face, radius, style = Stroke(2.dp.toPx()))
            if (lamp != null) {
                drawLamp(Offset((if (narrow) 9 else 18).dp.toPx(), top.y + face.height / 2), 9.dp.toPx(), lamp || down, lampColor)
            }
        }
        val start = if (lamp == null) 0.dp else if (narrow) 12.dp else 16.dp
        Column(Modifier.padding(start = start, bottom = 3.dp), horizontalAlignment = Alignment.CenterHorizontally) {
            if (caption != null) Label(caption, 8f, fonts.condensed, color = Ink, spacing = 0.4f)
            Label(
                text, textSize, fonts.condensed,
                color = Ink, weight = FontWeight.Bold, spacing = if (narrow || caption != null) 0.4f else 1.6f,
            )
        }
    }
}
