package org.tandemsynth.app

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
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat

class MainActivity : ComponentActivity() {
    private lateinit var state: SynthState
    private lateinit var midi: MidiController
    private val handler = Handler(Looper.getMainLooper())
    private var setupOpen by mutableStateOf(false)
    private val lampOff = Runnable { state.midiActive = false }

    private val bluetoothPermissions =
        registerForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { results ->
            if (results.values.all { it }) midi.startScan()
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)

        state = SynthState(NativeSynth, getPreferences(MODE_PRIVATE))
        NativeSynth.setBufferBursts(state.bufferBursts)
        midi = MidiController(this) { note ->
            NativeSynth.noteOn(note) // straight from the MIDI thread
            handler.post {
                state.midiActive = true
                handler.removeCallbacks(lampOff)
                handler.postDelayed(lampOff, 130)
            }
        }
        midi.start()

        setContent {
            val panelState = remember { state }
            TandemScreen(panelState, onSetup = { setupOpen = true })
            if (setupOpen) {
                SetupDialog(panelState, midi, onScan = ::scanBluetooth, onClose = {
                    midi.stopScan()
                    setupOpen = false
                })
            }
        }
    }

    private fun scanBluetooth() {
        val needed = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        } else {
            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
        }
        if (needed.all { checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED }) {
            midi.startScan()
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
        state.save()
        NativeSynth.stop()
        super.onStop()
    }

    override fun onDestroy() {
        handler.removeCallbacks(lampOff)
        midi.close()
        super.onDestroy()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (!hasFocus) return
        WindowCompat.setDecorFitsSystemWindows(window, false)
        WindowInsetsControllerCompat(window, window.decorView).apply {
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsetsCompat.Type.systemBars())
        }
    }
}
