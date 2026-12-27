package com.duddex.tandemsynth

import android.annotation.SuppressLint
import android.os.Build
import androidx.annotation.RequiresApi
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.SideEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties
import androidx.compose.ui.window.DialogWindowProvider
import kotlinx.coroutines.delay

@Composable
fun SetupDialog(state: SynthState, midi: MidiController?, onScan: () -> Unit, onClose: () -> Unit) {
    val fonts = rememberFonts()
    var audio by remember { mutableStateOf(NativeSynth.streamInfo()) }
    LaunchedEffect(Unit) {
        while (true) {
            audio = NativeSynth.streamInfo()
            delay(500)
        }
    }

    // The platform's dialog width cuts off the text on small phones.
    Dialog(onDismissRequest = onClose, properties = DialogProperties(usePlatformDefaultWidth = false)) {
        val view = LocalView.current
        SideEffect { (view.parent as? DialogWindowProvider)?.window?.goFullScreen() }
        Column(
            Modifier
                .width(420.dp)
                .background(Enamel, RoundedCornerShape(10.dp))
                .verticalScroll(rememberScrollState())
                .padding(20.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp),
        ) {
            Label("MIDI INPUTS", 12f, fonts.wide, color = Orange)
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M && midi != null) {
                MidiInputs(midi, fonts, onScan)
            } else {
                Label("MIDI keyboards need Android 6 or newer.", 16f, fonts.condensed)
            }

            Label("AUDIO BUFFER", 12f, fonts.wide, color = Orange)
            Label("Raise it if you hear crackles. Larger means more delay.", 16f, fonts.condensed)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                for (bursts in listOf(BUFFER_AUTO, 1, 2, 4, 8)) {
                    Choice(if (bursts == BUFFER_AUTO) "AUTO" else "×$bursts", state.bufferBursts == bursts, fonts) {
                        state.bufferBursts = bursts
                        NativeSynth.setBufferBursts(bursts)
                    }
                }
            }
            audio.lines().forEach { Label(it, 14f, fonts.condensed, color = Amber) }

            Choice("DONE", false, fonts, onClose)
        }
    }
}

@RequiresApi(Build.VERSION_CODES.M)
@SuppressLint("MissingPermission") // names are only listed after the permission was granted
@Composable
private fun MidiInputs(midi: MidiController, fonts: Fonts, onScan: () -> Unit) {
    if (midi.connected.isEmpty()) Label("None connected. Plug in a USB keyboard.", 16f, fonts.condensed)
    midi.connected.forEach { Label(it, 16f, fonts.condensed) }

    Choice(if (midi.scanning.value) "SEARCHING…" else "FIND BLUETOOTH KEYBOARDS", false, fonts, onScan)
    midi.found.forEach { device ->
        Choice("Connect ${device.name ?: device.address}", false, fonts) { midi.pair(device) }
    }
}

@Composable
private fun Choice(text: String, selected: Boolean, fonts: Fonts, onClick: () -> Unit) {
    Label(
        text, 16f, fonts.condensed,
        Modifier
            .background(if (selected) Orange else Cream, RoundedCornerShape(5.dp))
            .clickable(onClick = onClick)
            .padding(horizontal = 16.dp, vertical = 10.dp),
        color = if (selected) Color.Black else Ink,
    )
}
