package com.duddex.tandemsynth

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxScope
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.displayCutout
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.unit.Density
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.delay

// The panel is designed on a board of at least 814 x 390 units. The board takes
// the screen's shape, so the app fills it with no borders.
private const val MIN_WIDTH = 814
private const val MIN_HEIGHT = 390
private const val MARGIN = 10
/** The octave buttons' column, left of the keys. */
private const val KEYS_LEFT = 62
private const val ENVELOPE_LEDS = 8
private val Green = Color(0xff4be05a)
private val GreenOff = Color(0xff143d1e)

/** The board's size in units, and where the space beyond the minimum goes. */
private class BoardSize(val width: Float, val height: Float) {
    /** Extra width of the left and right panels. */
    val leftExtra = (width - MIN_WIDTH) * 390 / 674
    val rightExtra = width - MIN_WIDTH - leftExtra
    /** Extra height of the panels; the keyboard gets the rest. */
    val topExtra = (height - MIN_HEIGHT) * 0.4f
    val keysTop = 248 + topExtra
}

/** Places a child at board coordinates. */
private fun Modifier.at(x: Int, y: Int): Modifier = offset(x.dp, y.dp)

private fun Modifier.at(x: Float, y: Float): Modifier = offset(x.dp, y.dp)

/** Places a child of the given width with its top centre at x, y. */
private fun Modifier.centredAt(x: Int, y: Int, width: Int): Modifier = at(x - width / 2, y).width(width.dp)

/** A group of controls, moved as one. */
@Composable
private fun Shifted(dx: Float, dy: Float = 0f, content: @Composable BoxScope.() -> Unit) {
    Box(Modifier.fillMaxSize().at(dx, dy), content = content)
}

@Composable
fun TandemScreen(state: SynthState, onSetup: () -> Unit) {
    val fonts = rememberFonts()
    BoxWithConstraints(Modifier.fillMaxSize().background(Enamel)) {
        val density = LocalDensity.current
        val direction = LocalLayoutDirection.current
        // Controls stay clear of a camera cutout; the backgrounds run past it.
        val cutout = WindowInsets.displayCutout
        val left = cutout.getLeft(density, direction)
        val top = cutout.getTop(density)
        val widthPx = (constraints.maxWidth - left - cutout.getRight(density, direction)).toFloat()
        val heightPx = (constraints.maxHeight - top - cutout.getBottom(density)).toFloat()
        // One board unit becomes one dp.
        val scale = minOf(widthPx / MIN_WIDTH, heightPx / MIN_HEIGHT).takeIf { it > 0f } ?: density.density
        val board = BoardSize(widthPx / scale, heightPx / scale)
        // By the screen's real size, not the board's: it decides how wide a key is to a finger.
        val keyboard = keyboardFor(
            (board.width - KEYS_LEFT) * scale / density.density,
            isTablet(constraints.maxWidth / density.density, constraints.maxHeight / density.density),
        )

        Canvas(Modifier.fillMaxSize()) {
            val keys = top + board.keysTop * scale
            drawRect(Color(0xff0b0b0b), Offset(0f, keys), Size(size.width, size.height - keys))
            drawRect(Orange, Offset(0f, keys), Size(size.width, 3 * scale))
        }

        CompositionLocalProvider(LocalDensity provides Density(scale, 1f)) {
            Box(Modifier.offset { IntOffset(left, top) }) {
                Board(state, fonts, board, keyboard, onSetup)
            }
        }
    }
}

@Composable
private fun Board(state: SynthState, fonts: Fonts, board: BoardSize, keyboard: KeyboardLayout, onSetup: () -> Unit) {
    Box(Modifier.size(board.width.dp, board.height.dp)) {
        Canvas(Modifier.fillMaxSize()) { drawFrames(board) }

        LaunchedEffect(state.playing) {
            while (state.playing) {
                state.followSequencer()
                delay(15)
            }
        }

        LaunchedEffect(Unit) {
            while (true) {
                state.followEnvelopes()
                delay(30)
            }
        }

        val title = when (state.page) {
            Page.OSCILLATORS -> "OSCILLATORS"
            Page.EFFECTS -> "TAPE DELAY · REVERB"
            Page.SEQUENCER -> "SEQUENCER · ROOT ${noteName(state.seqRoot)}"
        }
        val leftShift = MARGIN - 23 + board.leftExtra / 2
        val rightShift = MARGIN - 23 + board.leftExtra + board.rightExtra / 2
        val lower = board.topExtra / 2

        Shifted(leftShift) { SectionTitle(title, 218, fonts) }
        Shifted(rightShift) { SectionTitle("FILTER · ENVELOPES", 563, fonts) }

        Shifted(leftShift, lower) {
            when (state.page) {
                Page.OSCILLATORS -> {
                    Oscillator(state, fonts, 1, Param.VCO1_FREQ, 77)
                    Oscillator(state, fonts, 2, Param.VCO2_FREQ, 181)
                }
                Page.EFFECTS -> Effects(state, fonts)
                Page.SEQUENCER -> Sequencer(state, fonts)
            }
        }

        Shifted(rightShift, lower) {
            Knob(state, Param.CUTOFF, "CUTOFF", 62, 80, fonts, Modifier.centredAt(482, 35, 80))
            Knob(state, Param.RESONANCE, "RESO", 62, 80, fonts, Modifier.centredAt(563, 35, 80))
            Knob(state, Param.EG_AMOUNT, "EG AMT", 62, 80, fonts, Modifier.centredAt(644, 35, 80))
            Knob(state, Param.VCF_ATTACK, "VCF ATT", 54, 68, fonts, Modifier.centredAt(461, 141, 68))
            Knob(state, Param.VCF_DECAY, "VCF DEC", 54, 68, fonts, Modifier.centredAt(529, 141, 68))
            Knob(state, Param.VCA_ATTACK, "VCA ATT", 54, 68, fonts, Modifier.centredAt(597, 141, 68))
            Knob(state, Param.VCA_DECAY, "VCA DEC", 54, 68, fonts, Modifier.centredAt(665, 141, 68))
            // One row under each envelope's pair of knobs.
            EnvelopeLeds({ state.envelope(0) }, Modifier.centredAt(495, 227, 104))
            EnvelopeLeds({ state.envelope(1) }, Modifier.centredAt(631, 227, 104))
        }

        Shifted(board.width - MARGIN - 817, lower) {
            Label("TANDEM", 13f, fonts.wide, Modifier.centredAt(767, 10, 108), color = Orange, spacing = 2f)
            Knob(state, Param.VOLUME, "VOLUME", 54, 80, fonts, Modifier.centredAt(767, 31, 80))
            // Two columns of three. FX lamp: an effect is audible. SETUP lamp: a MIDI
            // note arrived.
            fun cell(column: Int, row: Int) = Modifier.at(717 + 51 * column, 116 + 42 * row).size(49.dp, 40.dp)
            PushButton(
                if (state.playing) "STOP" else "PLAY", cell(0, 0), fonts,
                lamp = state.playing, textSize = 11.5f, description = "Play", narrow = true,
            ) { state.play(!state.playing) }
            PushButton(
                "TRIG", cell(1, 0), fonts, lamp = false, textSize = 11.5f, description = "Trigger", narrow = true,
                onRelease = { state.gate.set("TRIG", false) },
            ) {
                state.synth.trigger()
                state.gate.set("TRIG", true)
            }
            PushButton("LOOP", cell(0, 1), fonts, lamp = state.loop, textSize = 11.5f, narrow = true) {
                state.toggleLoop()
            }
            PushButton(
                "SETUP", cell(1, 1), fonts,
                lamp = state.midiActive, textSize = 10.5f, description = "MIDI SETUP", narrow = true, onPress = onSetup,
            )
            fun show(page: Page) {
                state.page = if (state.page == page) Page.OSCILLATORS else page
            }
            PushButton(
                "SEQ", cell(0, 2), fonts, lamp = state.page == Page.SEQUENCER, textSize = 11.5f,
                description = "Sequencer page", narrow = true,
            ) { show(Page.SEQUENCER) }
            PushButton(
                "FX", cell(1, 2), fonts, lamp = state.effectsOn, textSize = 11.5f,
                description = "Effects page", narrow = true,
            ) { show(Page.EFFECTS) }
        }

        // The octave and scale buttons sit centred beside the keys, which reach the edges.
        val octaveTop = board.keysTop + (board.height - board.keysTop - 134) / 2
        PushButton("+", Modifier.at(8f, octaveTop).size(48.dp, 38.dp), fonts, textSize = 22f, description = "Octave up") {
            state.octave += 1
        }
        val shift = state.octave
        Label(
            "OCT ${if (shift > 0) "+$shift" else shift.toString()}", 12f, fonts.condensed,
            Modifier.at(2f, octaveTop + 41).width(60.dp),
        )
        PushButton(
            "−", Modifier.at(8f, octaveTop + 58).size(48.dp, 38.dp), fonts,
            textSize = 22f, description = "Octave down",
        ) { state.octave -= 1 }
        // Each press moves to the next scale.
        val scale = state.value(Param.SCALE).toInt()
        PushButton(
            state.synth.format(Param.SCALE, scale.toFloat()).uppercase(),
            Modifier.at(6f, octaveTop + 96 + 4).size(52.dp, 38.dp), fonts,
            textSize = 10.5f, description = "Scale", caption = "SCALE",
        ) { state.set(Param.SCALE, ((scale + 1) % SCALE_COUNT).toFloat()) }
        val keys = board.keysTop + 7
        Keyboard(state, keyboard, Modifier.at(KEYS_LEFT.toFloat(), keys).size((board.width - KEYS_LEFT).dp, (board.height - keys).dp))
    }
}

/** Eight LEDs that fill as an envelope rises and empty as it falls. */
@Composable
private fun EnvelopeLeds(level: () -> Float, modifier: Modifier) {
    Canvas(modifier.size(104.dp, 10.dp)) {
        val lit = level() * ENVELOPE_LEDS // read here, so that only the drawing repeats
        val spacing = size.width / ENVELOPE_LEDS
        for (i in 0 until ENVELOPE_LEDS) {
            val share = (lit - i).coerceIn(0f, 1f)
            val centre = Offset((i + 0.5f) * spacing, size.height / 2)
            drawCircle(Green.copy(alpha = 0.3f * share), 5.dp.toPx(), centre) // glow
            drawCircle(lerp(GreenOff, Green, share), 3.dp.toPx(), centre)
        }
    }
}

@Composable
private fun SectionTitle(title: String, centreX: Int, fonts: Fonts) {
    Box(Modifier.centredAt(centreX, 2, 200), contentAlignment = Alignment.TopCenter) {
        Label(
            title, 9f, fonts.wide,
            Modifier.background(Enamel), color = Orange, spacing = 1.8f,
        )
    }
}

@Composable
private fun Oscillator(state: SynthState, fonts: Fonts, number: Int, base: Int, centreY: Int) {
    val wave = base + (Param.VCO1_WAVE - Param.VCO1_FREQ)
    val level = base + (Param.VCO1_LEVEL - Param.VCO1_FREQ)
    val divide = base + (Param.VCO1_PWM_DIVIDE - Param.VCO1_FREQ)

    RowName("VCO $number", centreY, fonts)
    // With a scale on, the readout shows the pitch that is heard.
    val scale = state.value(Param.SCALE).toInt()
    val heard = if (scale == 0) null else state.synth.format(base, state.synth.quantize(scale, state.value(base)))
    Knob(state, base, "FREQUENCY", 62, 70, fonts, Modifier.centredAt(101, centreY - 45, 70), readoutOverride = heard)
    WaveSwitch(state, wave, fonts, Modifier.at(141, centreY - 26))
    Knob(state, level, "LEVEL", 52, 58, fonts, Modifier.centredAt(297, centreY - 40, 58))
    Knob(
        state, divide, "PWM ÷", 52, 58, fonts, Modifier.centredAt(359, centreY - 40, 58),
        dimmed = state.value(wave).toInt() != WAVE_PWM,
    )
}

/** Name written up the left edge of a row. */
@Composable
private fun RowName(name: String, centreY: Int, fonts: Fonts) {
    Box(Modifier.at(26, centreY - 40).size(52.dp, 80.dp), contentAlignment = Alignment.Center) {
        Label(name, 10f, fonts.wide, Modifier.rotateLayout(), spacing = 1.6f)
    }
}

/** The effects page, in place of the oscillators. */
@Composable
private fun Effects(state: SynthState, fonts: Fonts) {
    @Composable
    fun FxKnob(param: Int, label: String, column: Int, rowCentre: Int, dimmed: Boolean = false, readout: String? = null) {
        Knob(
            state, param, label, 52, 66, fonts, Modifier.centredAt(108 + 66 * column, rowCentre - 40, 66),
            dimmed = dimmed, readoutOverride = readout,
        )
    }
    // A synced delay takes its time from the sequencer's tempo.
    val synced = state.value(Param.DELAY_SYNC) >= 0.5f

    RowName("DELAY", 72, fonts)
    FxKnob(Param.DELAY_SYNC, "SYNC", 0, 72)
    FxKnob(Param.DELAY_TIME, "TIME", 1, 72, dimmed = synced, readout = if (synced) "synced" else null)
    FxKnob(Param.DELAY_REPEATS, "REPEATS", 2, 72)
    FxKnob(Param.DELAY_WOW, "WOW", 3, 72)
    FxKnob(Param.DELAY_MIX, "MIX", 4, 72)

    // The reverb's type and freeze, between the two rows of knobs.
    val type = state.value(Param.REVERB_TYPE).toInt()
    listOf("Room", "Hall", "Plate").forEachIndexed { index, name ->
        PushButton(
            name.uppercase(), Modifier.at(76 + 66 * index, 118).size(62.dp, 32.dp), fonts,
            lamp = type == index, lampColor = Amber, textSize = 11.5f, description = "Reverb $name", narrow = true,
        ) { state.set(Param.REVERB_TYPE, index.toFloat()) }
    }
    val frozen = state.value(Param.REVERB_FREEZE) >= 0.5f
    PushButton(
        "FREEZE", Modifier.at(334, 118).size(62.dp, 32.dp), fonts,
        lamp = frozen, lampColor = Amber, textSize = 11.5f, description = "Freeze", narrow = true,
    ) { state.set(Param.REVERB_FREEZE, if (frozen) 0f else 1f) }

    RowName("REVERB", 193, fonts)
    FxKnob(Param.REVERB_DECAY, "DECAY", 0, 193)
    FxKnob(Param.REVERB_TONE, "TONE", 1, 193)
    FxKnob(Param.REVERB_PREDELAY, "PRE", 2, 193)
    FxKnob(Param.REVERB_MOD, "MOD", 3, 193)
    FxKnob(Param.REVERB_MIX, "MIX", 4, 193) // under the delay's mix
}

private fun DrawScope.drawFrames(board: BoardSize) {
    val unit = 1.dp.toPx()
    val height = (232 + board.topExtra) * unit
    fun frame(x: Float, width: Float) = drawRoundRect(
        Frame, Offset(x * unit, 9 * unit), Size(width * unit, height),
        CornerRadius(8 * unit), style = Stroke(1.5f * unit),
    )
    frame(MARGIN.toFloat(), 390 + board.leftExtra)
    frame(MARGIN + 398 + board.leftExtra, 284 + board.rightExtra)
}
