package org.tandemsynth.app

import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.test.click
import androidx.compose.ui.test.doubleClick
import androidx.compose.ui.test.down
import androidx.compose.ui.test.junit4.createComposeRule
import androidx.compose.ui.test.moveBy
import androidx.compose.ui.test.onNodeWithContentDescription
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
    var held = false

    private fun stepped(p: Int) =
        p == Param.VCO1_WAVE || p == Param.VCO2_WAVE || p == Param.VCO1_PWM_DIVIDE || p == Param.VCO2_PWM_DIVIDE

    private fun max(p: Int) = when (p) {
        Param.VCO1_WAVE, Param.VCO2_WAVE -> 2f
        Param.VCO1_PWM_DIVIDE, Param.VCO2_PWM_DIVIDE -> 16f
        else -> 1f
    }

    private fun min(p: Int) = if (p == Param.VCO1_PWM_DIVIDE || p == Param.VCO2_PWM_DIVIDE) 1f else 0f

    override fun setParam(param: Int, value: Float) { values[param] = value }
    override fun noteOn(note: Int) { notes.add(note) }
    override fun trigger() { ++triggers }
    override fun setHold(hold: Boolean) { held = hold }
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
        node("HOLD").performTouchInput { click() }
        node("MIDI SETUP").performTouchInput { click() }
        compose.runOnIdle {
            assertEquals(1, synth.triggers)
            assertTrue(synth.held)
            assertEquals(1, setups)
        }
    }

    @Test
    fun newScreenReleasesAHeldEngine() {
        val engine = FakeSynth().apply { held = true }
        SynthState(engine, null)
        assertTrue(!engine.held)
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
        compose.runOnIdle { assertEquals(listOf(36, 60, 12), synth.notes) }
    }

    @Test
    fun twoFingersPlayTwoKeys() {
        node("Keyboard").performTouchInput {
            down(0, Offset(3f, height - 3f))
            down(1, Offset(width - 3f, height - 3f))
            up(0)
            up(1)
        }
        compose.runOnIdle { assertEquals(listOf(36, 72), synth.notes) }
    }
}
