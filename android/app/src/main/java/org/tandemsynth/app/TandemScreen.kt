package org.tandemsynth.app

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.wrapContentSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clipToBounds
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.clipRect
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.unit.Density
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.delay

// The screen is laid out on an 844 x 390 board and scaled to fit the phone.
private const val BOARD_WIDTH = 844
private const val BOARD_HEIGHT = 390
private const val WOOD = 10

/** Places a child at board coordinates. */
private fun Modifier.at(x: Int, y: Int): Modifier = offset(x.dp, y.dp)

/** Places a child of the given width with its top centre at x, y. */
private fun Modifier.centredAt(x: Int, y: Int, width: Int): Modifier = at(x - width / 2, y).width(width.dp)

@Composable
fun TandemScreen(state: SynthState, onSetup: () -> Unit) {
    val fonts = rememberFonts()
    BoxWithConstraints(Modifier.fillMaxSize().background(Color.Black)) {
        val density = LocalDensity.current
        val widthPx = constraints.maxWidth.toFloat()
        val heightPx = constraints.maxHeight.toFloat()
        // One board unit becomes one dp.
        val scale = minOf(widthPx / BOARD_WIDTH, heightPx / BOARD_HEIGHT)

        // Wood fills whatever the board does not cover on wide screens.
        Canvas(Modifier.fillMaxSize()) { drawWood(Offset.Zero, size, 1.dp.toPx()) }

        CompositionLocalProvider(LocalDensity provides Density(if (scale > 0f) scale else density.density, 1f)) {
            Box(Modifier.fillMaxSize().wrapContentSize(Alignment.Center)) {
                Board(state, fonts, onSetup)
            }
        }
    }
}

@Composable
private fun Board(state: SynthState, fonts: Fonts, onSetup: () -> Unit) {
    Box(Modifier.size(BOARD_WIDTH.dp, BOARD_HEIGHT.dp).clipToBounds()) {
        Canvas(Modifier.fillMaxSize()) { drawBoard() }

        LaunchedEffect(state.playing) {
            while (state.playing) {
                state.followSequencer()
                delay(15)
            }
        }

        val title = when (state.page) {
            Page.OSCILLATORS -> "OSCILLATORS"
            Page.EFFECTS -> "TAPE DELAY · REVERB"
            Page.SEQUENCER -> "SEQUENCER · ROOT ${noteName(state.seqRoot)}"
        }
        SectionTitle(title, 218, fonts)
        SectionTitle("FILTER · ENVELOPES", 563, fonts)

        when (state.page) {
            Page.OSCILLATORS -> {
                Oscillator(state, fonts, 1, Param.VCO1_FREQ, 77)
                Oscillator(state, fonts, 2, Param.VCO2_FREQ, 181)
            }
            Page.EFFECTS -> Effects(state, fonts)
            Page.SEQUENCER -> Sequencer(state, fonts)
        }

        Knob(state, Param.CUTOFF, "CUTOFF", 62, 80, fonts, Modifier.centredAt(482, 35, 80))
        Knob(state, Param.RESONANCE, "RESO", 62, 80, fonts, Modifier.centredAt(563, 35, 80))
        Knob(state, Param.EG_AMOUNT, "EG AMT", 62, 80, fonts, Modifier.centredAt(644, 35, 80))
        Knob(state, Param.VCF_ATTACK, "VCF ATT", 54, 68, fonts, Modifier.centredAt(461, 141, 68))
        Knob(state, Param.VCF_DECAY, "VCF DEC", 54, 68, fonts, Modifier.centredAt(529, 141, 68))
        Knob(state, Param.VCA_ATTACK, "VCA ATT", 54, 68, fonts, Modifier.centredAt(597, 141, 68))
        Knob(state, Param.VCA_DECAY, "VCA DEC", 54, 68, fonts, Modifier.centredAt(665, 141, 68))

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
        ) { state.synth.trigger() }
        PushButton("HOLD", cell(0, 1), fonts, lamp = state.hold, textSize = 11.5f, narrow = true) {
            state.toggleHold()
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

        PushButton("+", Modifier.at(16, 260).size(48.dp, 46.dp), fonts, textSize = 24f, description = "Octave up") {
            state.octave += 1
        }
        val shift = state.octave
        Label(
            "OCT ${if (shift > 0) "+$shift" else shift.toString()}", 12f, fonts.condensed,
            Modifier.centredAt(40, 314, 60),
        )
        PushButton("−", Modifier.at(16, 336).size(48.dp, 46.dp), fonts, textSize = 24f, description = "Octave down") {
            state.octave -= 1
        }
        Keyboard(state, Modifier.at(70, 255).size(764.dp, 135.dp))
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
    Knob(state, base, "FREQUENCY", 62, 70, fonts, Modifier.centredAt(101, centreY - 45, 70))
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

    RowName("DELAY", 77, fonts)
    FxKnob(Param.DELAY_SYNC, "SYNC", 0, 77)
    FxKnob(Param.DELAY_TIME, "TIME", 1, 77, dimmed = synced, readout = if (synced) "synced" else null)
    FxKnob(Param.DELAY_REPEATS, "REPEATS", 2, 77)
    FxKnob(Param.DELAY_WOW, "WOW", 3, 77)
    FxKnob(Param.DELAY_MIX, "MIX", 4, 77)

    RowName("REVERB", 181, fonts)
    FxKnob(Param.REVERB_DECAY, "DECAY", 0, 181)
    FxKnob(Param.REVERB_TONE, "TONE", 1, 181)
    FxKnob(Param.REVERB_MIX, "MIX", 4, 181) // under the delay's mix
}

private fun DrawScope.drawWood(origin: Offset, area: Size, unit: Float) {
    val colours = longArrayOf(0xff4a2a16, 0xff6a3f22, 0xff54301a, 0xff764a2a)
    val widths = floatArrayOf(7f, 4f, 8f, 8f)
    clipRect(origin.x, origin.y, origin.x + area.width, origin.y + area.height) {
        var x = origin.x
        var i = 0
        while (x < origin.x + area.width) {
            drawRect(Color(colours[i % 4]), Offset(x, origin.y), Size(widths[i % 4] * unit, area.height))
            x += widths[i % 4] * unit
            ++i
        }
    }
}

private fun DrawScope.drawBoard() {
    val unit = 1.dp.toPx()
    drawRect(Enamel)
    drawWood(Offset.Zero, Size(WOOD * unit, size.height), unit)
    drawWood(Offset((BOARD_WIDTH - WOOD) * unit, 0f), Size(WOOD * unit, size.height), unit)

    for ((x, width) in listOf(23 to 390, 421 to 284)) {
        drawRoundRect(
            Frame, Offset(x * unit, 9 * unit), Size(width * unit, 232 * unit),
            CornerRadius(8 * unit), style = Stroke(1.5f * unit),
        )
    }
    val keysTop = 248 * unit
    val inner = Size((BOARD_WIDTH - 2 * WOOD) * unit, size.height - keysTop)
    drawRect(Color(0xff0b0b0b), Offset(WOOD * unit, keysTop), inner)
    drawRect(Orange, Offset(WOOD * unit, keysTop), Size(inner.width, 3 * unit))
}
