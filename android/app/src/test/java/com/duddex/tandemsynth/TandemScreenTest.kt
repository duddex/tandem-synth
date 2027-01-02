package com.duddex.tandemsynth

import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.test.click
import androidx.compose.ui.test.doubleClick
import androidx.compose.ui.test.down
import androidx.compose.ui.test.junit4.createComposeRule
import androidx.compose.ui.test.moveBy
import androidx.compose.ui.test.onNodeWithContentDescription
import androidx.compose.ui.test.onRoot
import androidx.compose.ui.test.performTouchInput
import androidx.compose.ui.test.up
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** Stands in for the native engine and records what the panel asks of it. */
private class FakeSynth : SynthApi {
    val values = FloatArray(Param.COUNT) { paramDefault(it) }
    val notes = mutableListOf<Int>()
    var triggers = 0
    var looping = false
    var gateOpen = false
    var running = false
    var position = -1
    val steps = arrayOfNulls<Step>(SEQ_STEPS)

    private fun stepped(p: Int) = p == Param.VCO1_WAVE || p == Param.VCO2_WAVE || p == Param.VCO1_PWM_DIVIDE ||
        p == Param.VCO2_PWM_DIVIDE || p == Param.DELAY_SYNC ||
        p == Param.REVERB_TYPE || p == Param.REVERB_FREEZE

    private fun max(p: Int) = when (p) {
        Param.VCO1_WAVE, Param.VCO2_WAVE -> 2f
        Param.VCO1_PWM_DIVIDE, Param.VCO2_PWM_DIVIDE -> 16f
        Param.DELAY_SYNC -> 8f
        Param.REVERB_TYPE -> 2f
        else -> 1f
    }

    private fun min(p: Int) = if (p == Param.VCO1_PWM_DIVIDE || p == Param.VCO2_PWM_DIVIDE) 1f else 0f

    override fun setParam(param: Int, value: Float) { values[param] = value }
    override fun noteOn(note: Int) { notes.add(note) }
    override fun trigger() { ++triggers }
    override fun setLoop(loop: Boolean) { looping = loop }
    override fun envelopeLevel(envelope: Int) = 0.5f
    override fun setGate(open: Boolean) { gateOpen = open }
    override fun setPlaying(playing: Boolean) { running = playing }
    override fun quantize(scale: Int, hz: Float) = if (scale == 0) hz else 440f
    override fun setStep(step: Int, offset: Int, on: Boolean) { steps[step] = Step(offset, on) }
    override fun seqPosition() = position
    override fun seqRoot() = 48
    override fun ccParam(controller: Int) = if (controller == 74) Param.CUTOFF else -1
    override fun ccValue(param: Int, setting: Int) = setting / 127f
    override fun paramId(param: Int) = "p$param"
    override fun paramName(param: Int) = "param $param"
    override fun paramDefault(param: Int) = if (param == Param.VCO1_PWM_DIVIDE || param == Param.VCO2_PWM_DIVIDE) 2f else 0f
    override fun toNormalised(param: Int, value: Float) = (value - min(param)) / (max(param) - min(param))
    override fun fromNormalised(param: Int, normalised: Float): Float {
        val value = min(param) + normalised * (max(param) - min(param))
        return if (stepped(param)) Math.round(value).toFloat() else value
    }
    override fun format(param: Int, value: Float) = value.toString()
}

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [35], qualifiers = "w844dp-h390dp-land-xhdpi")
class TandemScreenTest {
    @get:Rule
    val compose = createComposeRule()

    private val synth = FakeSynth()
    private val state = SynthState(synth, null)
    private var setups = 0

    @Before
    fun show() = compose.setContent { TandemScreen(state, onSetup = { ++setups }) }

    private fun node(description: String) = compose.onNodeWithContentDescription(description)

    @Test
    fun buttons() {
        node("Trigger").performTouchInput { click() }
        node("LOOP").performTouchInput { click() }
        node("MIDI SETUP").performTouchInput { click() }
        compose.runOnIdle {
            assertEquals(1, synth.triggers)
            assertTrue(synth.looping)
            assertEquals(1, setups)
        }
    }

    @Test
    fun loopAndSequencerExcludeEachOther() {
        node("Play").performTouchInput { click() }
        node("LOOP").performTouchInput { click() }
        compose.runOnIdle { assertTrue(synth.looping && !synth.running) }
        node("Play").performTouchInput { click() }
        compose.runOnIdle { assertTrue(synth.running && !synth.looping) }
    }

    @Test
    fun gateStaysOpenWhileAKeyOrTrigIsDown() {
        node("Keyboard").performTouchInput {
            down(0, Offset(3f, height - 3f))
            down(1, Offset(width - 3f, height - 3f))
            up(0)
        }
        compose.runOnIdle { assertTrue("one finger is still down", synth.gateOpen) }
        node("Keyboard").performTouchInput { up(1) }
        compose.runOnIdle { assertTrue(!synth.gateOpen) }

        node("Trigger").performTouchInput { down(center) }
        compose.runOnIdle { assertTrue(synth.gateOpen) }
        node("Trigger").performTouchInput { up() }
        compose.runOnIdle { assertTrue(!synth.gateOpen) }
    }

    @Test
    fun controlChangeSetsItsKnob() {
        compose.runOnIdle {
            state.control(74, 127)
            state.control(1, 127)
        }
        compose.runOnIdle {
            assertEquals(1f, state.value(Param.CUTOFF))
            assertEquals(1f, synth.values[Param.CUTOFF])
            assertEquals(0f, synth.values[Param.RESONANCE])
        }
    }

    @Test
    fun newScreenStopsALoopingEngine() {
        val engine = FakeSynth().apply { looping = true }
        SynthState(engine, null)
        assertTrue(!engine.looping)
    }

    @Test
    fun effectsPageReplacesOscillatorsAndKeepsTheRest() {
        node("param ${Param.DELAY_MIX}").assertDoesNotExist()
        node("Effects page").performTouchInput { click() }
        node("param ${Param.VCO1_FREQ}").assertDoesNotExist()
        node("param ${Param.CUTOFF}").assertExists()
        node("Keyboard").assertExists()
        node("param ${Param.DELAY_MIX}").performTouchInput {
            down(center)
            moveBy(Offset(0f, -height.toFloat()))
            up()
        }
        compose.runOnIdle {
            assertTrue(synth.values[Param.DELAY_MIX] > 0.15f)
            assertTrue(state.effectsOn)
        }
        node("Effects page").performTouchInput { advanceEventTime(1000); click() }
        node("param ${Param.VCO1_FREQ}").assertExists()
        compose.runOnIdle { assertTrue("effects stay on when the page closes", state.effectsOn) }
    }

    @Test
    fun reverbTypeAndFreeze() {
        node("Effects page").performTouchInput { click() }
        node("Reverb Plate").performTouchInput { click() }
        node("Freeze").performTouchInput { click() }
        compose.runOnIdle {
            assertEquals(2f, synth.values[Param.REVERB_TYPE])
            assertEquals(1f, synth.values[Param.REVERB_FREEZE])
        }
        node("Freeze").performTouchInput { advanceEventTime(500); click() }
        compose.runOnIdle { assertEquals(0f, synth.values[Param.REVERB_FREEZE]) }
        node("param ${Param.REVERB_PREDELAY}").assertExists()
        node("param ${Param.REVERB_MOD}").assertExists()
    }

    @Test
    fun sequencerStepsToggleAndDragToPitch() {
        node("Sequencer page").performTouchInput { click() }
        node("param ${Param.VCO1_FREQ}").assertDoesNotExist()
        node("param ${Param.CUTOFF}").assertExists()
        node("param ${Param.TEMPO}").assertExists()
        compose.runOnIdle { assertEquals("pattern reaches the engine", Step(12, true), synth.steps[2]) }

        node("Step 3").performTouchInput { click() }
        compose.runOnIdle { assertEquals(Step(12, false), synth.steps[2]) }
        node("Step 3").performTouchInput { advanceEventTime(500); click() }
        compose.runOnIdle { assertEquals(Step(12, true), synth.steps[2]) }

        // Dragging raises the pitch without toggling, and switches a rest on.
        node("Step 4").performTouchInput {
            down(center)
            repeat(10) { moveBy(Offset(0f, -8f)) }
            up()
        }
        compose.runOnIdle {
            val step = synth.steps[3]!!
            assertTrue(step.toString(), step.on && step.offset > 3)
        }
        node("Step 1").performTouchInput {
            down(center)
            repeat(100) { moveBy(Offset(0f, 8f)) }
            up()
        }
        compose.runOnIdle { assertEquals(Step(-SEQ_MAX_OFFSET, true), synth.steps[0]) }
    }

    @Test
    fun playStartsAndStopsFromAnyPage() {
        node("Play").performTouchInput { click() }
        compose.runOnIdle { assertTrue(synth.running) }
        node("Sequencer page").performTouchInput { click() }
        synth.position = 5
        compose.mainClock.advanceTimeBy(100)
        compose.runOnIdle { assertEquals(5, state.seqPosition) }
        node("Play").performTouchInput { advanceEventTime(500); click() }
        compose.runOnIdle {
            assertTrue(!synth.running)
            assertEquals(-1, state.seqPosition)
        }
    }

    @Test
    fun bufferStartsOnAutoAndKeepsAChosenSize() {
        val context = androidx.test.core.app.ApplicationProvider.getApplicationContext<android.content.Context>()
        val saved = context.getSharedPreferences("buffer", android.content.Context.MODE_PRIVATE)
        fun loaded() = SynthState(FakeSynth(), saved).bufferBursts

        assertEquals(BUFFER_AUTO, loaded())
        saved.edit().putInt("buffer_bursts", 2).commit() // the old default
        assertEquals(BUFFER_AUTO, loaded())
        saved.edit().putInt("buffer_bursts", 8).commit()
        assertEquals(8, loaded())
        saved.edit().putInt("buffer", 2).commit()
        assertEquals(2, loaded())
    }

    @Test
    fun newScreenStopsARunningEngine() {
        val engine = FakeSynth().apply { running = true }
        SynthState(engine, null)
        assertTrue(!engine.running)
    }

    /** The keyboard reaches the right and bottom edges, and every control is on screen. */
    private fun assertFillsScreen() {
        val screen = compose.onRoot().fetchSemanticsNode().boundsInRoot
        val keys = node("Keyboard").fetchSemanticsNode().boundsInRoot
        assertEquals(screen.right, keys.right, 1.5f)
        assertEquals(screen.bottom, keys.bottom, 1.5f)
        for (name in listOf("Octave down", "param ${Param.VCO1_FREQ}", "param ${Param.VCA_DECAY}", "param ${Param.VOLUME}", "Effects page", "Scale")) {
            val b = node(name).fetchSemanticsNode().boundsInRoot
            assertTrue("$name $b in $screen", b.left >= 0 && b.top >= 0 && b.right <= screen.right && b.bottom <= screen.bottom)
        }
    }

    @Test
    fun fillsTheDesignShape() = assertFillsScreen()

    @Test
    @Config(sdk = [35], qualifiers = "w932dp-h390dp-land-xhdpi")
    fun fillsAWidePhone() = assertFillsScreen()

    @Test
    @Config(sdk = [35], qualifiers = "w640dp-h360dp-land-xhdpi")
    fun fillsASmallPhone() = assertFillsScreen()

    @Test
    @Config(sdk = [35], qualifiers = "w1024dp-h768dp-land-mdpi")
    fun fillsATablet() = assertFillsScreen()

    @Test
    fun scaleButtonCyclesThroughTheScales() {
        repeat(6) { node("Scale").performTouchInput { click(); advanceEventTime(500) } }
        compose.runOnIdle { assertEquals(6f, synth.values[Param.SCALE]) }
        node("Scale").performTouchInput { click() }
        compose.runOnIdle { assertEquals(0f, synth.values[Param.SCALE]) }
    }

    @Test
    fun waveSwitch() {
        node("param ${Param.VCO2_WAVE} PWM").performTouchInput { click() }
        compose.runOnIdle { assertEquals(2f, synth.values[Param.VCO2_WAVE]) }
    }

    @Test
    fun knobDragAndReset() {
        node("param ${Param.CUTOFF}").performTouchInput {
            down(center)
            moveBy(Offset(0f, -height.toFloat()))
            up()
        }
        compose.runOnIdle { assertTrue(synth.values[Param.CUTOFF] > 0.15f) }
        node("param ${Param.CUTOFF}").performTouchInput { advanceEventTime(1000); doubleClick() }
        compose.runOnIdle { assertEquals(0f, synth.values[Param.CUTOFF]) }
    }

    @Test
    fun steppedKnobCollectsSmallMovements() {
        node("param ${Param.VCO1_PWM_DIVIDE}").performTouchInput {
            down(center)
            repeat(40) { moveBy(Offset(0f, -2f)) }
            up()
        }
        compose.runOnIdle { assertTrue(synth.values[Param.VCO1_PWM_DIVIDE] > 3f) }
    }

    @Test
    fun keyboardAndOctaveSwitch() {
        fun pressLowestKey() = node("Keyboard").performTouchInput { click(Offset(3f, height - 3f)) }
        pressLowestKey()
        repeat(3) { node("Octave up").performTouchInput { click(); advanceEventTime(500) } }
        pressLowestKey()
        repeat(5) { node("Octave down").performTouchInput { click(); advanceEventTime(500) } }
        pressLowestKey()
        // Two octaves on a phone.
        compose.runOnIdle { assertEquals(listOf(48, 72, 24), synth.notes) }
    }

    private fun playOuterKeys() = node("Keyboard").performTouchInput {
        click(Offset(3f, height - 3f))
        click(Offset(width - 3f, height - 3f))
    }

    @Test
    @Config(sdk = [35], qualifiers = "w560dp-h320dp-land-xhdpi")
    fun verySmallPhoneHasAnOctaveAndAHalf() {
        playOuterKeys()
        compose.runOnIdle { assertEquals(listOf(48, 65), synth.notes) }
    }

    @Test
    @Config(sdk = [35], qualifiers = "w640dp-h360dp-land-xhdpi")
    fun smallPhoneHasAnOctaveAndAHalf() {
        playOuterKeys()
        compose.runOnIdle { assertEquals(listOf(48, 65), synth.notes) }
    }

    @Test
    @Config(sdk = [35], qualifiers = "w932dp-h390dp-land-xhdpi")
    fun widePhoneHasTwoOctaves() {
        playOuterKeys()
        compose.runOnIdle { assertEquals(listOf(48, 72), synth.notes) }
    }

    @Test
    @Config(sdk = [35], qualifiers = "w1024dp-h768dp-land-mdpi")
    fun smallTabletHasTwoOctaves() {
        playOuterKeys()
        compose.runOnIdle { assertEquals(listOf(48, 72), synth.notes) }
    }

    @Test
    @Config(sdk = [35], qualifiers = "w1280dp-h800dp-land-mdpi")
    fun bigTabletStartsOnF() {
        playOuterKeys()
        compose.runOnIdle { assertEquals(listOf(41, 72), synth.notes) }
    }

    @Test
    fun twoFingersPlayTwoKeys() {
        node("Keyboard").performTouchInput {
            down(0, Offset(3f, height - 3f))
            down(1, Offset(width - 3f, height - 3f))
            up(0)
            up(1)
        }
        compose.runOnIdle { assertEquals(listOf(48, 72), synth.notes) }
    }
}
