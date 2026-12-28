package com.duddex.tandemsynth

import android.Manifest
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.annotation.RequiresApi
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue

class MainActivity : ComponentActivity() {
    private lateinit var state: SynthState
    private var midi: MidiController? = null // null before Android 6
    private val handler = Handler(Looper.getMainLooper())
    private var setupOpen by mutableStateOf(false)
    private val lampOff = Runnable { state.midiActive = false }

    private val bluetoothPermissions =
        registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { results ->
            if (results.values.all { it } && Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) midi?.startScan()
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        // Draw beside a camera cutout too, not just up to it.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            window.attributes = window.attributes.also {
                it.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
            }
        }
        window.goFullScreen()

        state = SynthState(NativeSynth, getPreferences(MODE_PRIVATE))
        NativeSynth.setBufferBursts(state.bufferBursts)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
            midi = MidiController(this, onKey = ::midiKey, onControl = ::midiControl, onGone = ::releaseDevice)
                .also { it.start() }
        }

        setContent {
            val panelState = remember { state }
            TandemScreen(panelState, onSetup = { setupOpen = true })
            if (setupOpen) {
                SetupDialog(panelState, midi, onScan = {
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) scanBluetooth()
                }, onClose = {
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) midi?.stopScan()
                    setupOpen = false
                })
            }
        }
    }

    /** Called straight from the MIDI thread. */
    private fun midiKey(key: MidiKey, down: Boolean) {
        if (down) NativeSynth.noteOn(key.note)
        state.gate.set(key, down)
        if (!down) return
        handler.post {
            state.midiActive = true
            handler.removeCallbacks(lampOff)
            handler.postDelayed(lampOff, 130)
        }
    }

    /** Called straight from the MIDI thread; the knobs move on the UI thread. */
    private fun midiControl(device: Int, controller: Int, value: Int) {
        // All sound off and all notes off.
        if (controller == 120 || controller == 123) releaseDevice(device)
        handler.post { state.control(controller, value) }
    }

    private fun releaseDevice(device: Int) = state.gate.releaseIf { it is MidiKey && it.device == device }

    @RequiresApi(Build.VERSION_CODES.M)
    private fun scanBluetooth() {
        val needed = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        } else {
            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
        }
        if (needed.all { checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED }) {
            midi?.startScan()
        } else {
            bluetoothPermissions.launch(needed)
        }
    }

    override fun onStart() {
        super.onStart()
        NativeSynth.start()
    }

    // Audio and sequencer stop in the background.
    override fun onStop() {
        state.play(false)
        state.gate.releaseAll()
        state.save()
        NativeSynth.stop()
        super.onStop()
    }

    override fun onDestroy() {
        handler.removeCallbacks(lampOff)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) midi?.close()
        super.onDestroy()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) window.goFullScreen()
    }
}
