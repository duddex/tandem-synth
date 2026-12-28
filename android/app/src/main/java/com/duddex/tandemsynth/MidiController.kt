package com.duddex.tandemsynth

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.media.midi.MidiDevice
import android.media.midi.MidiDeviceInfo
import android.media.midi.MidiManager
import android.media.midi.MidiOutputPort
import android.media.midi.MidiReceiver
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.ParcelUuid
import androidx.compose.runtime.mutableStateListOf
import androidx.annotation.RequiresApi
import androidx.compose.runtime.mutableStateOf

private val BLE_MIDI_SERVICE = ParcelUuid.fromString("03B80E5A-EDE8-4B33-A751-6CE34EC4C700")

/** A key on a MIDI device, as something that holds the gate. */
data class MidiKey(val device: Int, val port: Int, val channel: Int, val note: Int)

/** Opens every MIDI input, also ones plugged in later, and pairs Bluetooth keyboards. */
@RequiresApi(Build.VERSION_CODES.M) // Android's MIDI system
class MidiController(
    private val context: Context,
    private val onKey: (MidiKey, Boolean) -> Unit,
    private val onControl: (device: Int, controller: Int, value: Int) -> Unit,
    /** A device went away, with whatever it still held. */
    private val onGone: (device: Int) -> Unit,
) {
    private val manager = context.getSystemService(Context.MIDI_SERVICE) as MidiManager?
    private val handler = Handler(Looper.getMainLooper())
    private val open = mutableMapOf<Int, Pair<MidiDevice, List<MidiOutputPort>>>()
    private val bluetoothLinks = mutableListOf<MidiDevice>()
    private var closed = false

    /** Names of connected devices, for the setup screen. */
    val connected = mutableStateListOf<String>()
    /** Bluetooth keyboards found by the last scan. */
    val found = mutableStateListOf<BluetoothDevice>()
    val scanning = mutableStateOf(false)

    private val callback = object : MidiManager.DeviceCallback() {
        override fun onDeviceAdded(info: MidiDeviceInfo) = connect(info)
        override fun onDeviceRemoved(info: MidiDeviceInfo) = disconnect(info.id)
    }

    @Suppress("DEPRECATION") // the replacements need API 33
    fun start() {
        val midi = manager ?: return
        midi.registerDeviceCallback(callback, handler)
        midi.devices.forEach(::connect)
    }

    fun close() {
        closed = true
        stopScan()
        manager?.unregisterDeviceCallback(callback)
        open.keys.toList().forEach(::disconnect)
        bluetoothLinks.forEach { runCatching { it.close() } }
        bluetoothLinks.clear()
    }

    private fun connect(info: MidiDeviceInfo) {
        // A device's output ports are what it sends to us.
        if (info.outputPortCount == 0 || info.id in open) return
        manager?.openDevice(info, { device ->
            if (device == null) return@openDevice
            if (closed || info.id in open) {
                runCatching { device.close() }
                return@openDevice
            }
            val ports = (0 until info.outputPortCount).mapNotNull { index ->
                device.openOutputPort(index)?.also { port ->
                    val parser = MidiParser(
                        onControl = { controller, value -> onControl(info.id, controller, value) },
                        onKey = { channel, note, down -> onKey(MidiKey(info.id, index, channel, note), down) },
                    )
                    port.connect(object : MidiReceiver() {
                        override fun onSend(msg: ByteArray, offset: Int, count: Int, timestamp: Long) =
                            parser.parse(msg, offset, count)
                    })
                }
            }
            open[info.id] = device to ports
            refreshNames()
        }, handler)
    }

    private fun disconnect(id: Int) {
        val (device, ports) = open.remove(id) ?: return
        ports.forEach { runCatching { it.close() } }
        runCatching { device.close() }
        onGone(id)
        refreshNames()
    }

    private fun refreshNames() {
        connected.clear()
        open.values.forEach { (device, _) ->
            connected.add(device.info.properties.getString(MidiDeviceInfo.PROPERTY_NAME) ?: "MIDI device")
        }
    }

    // ---- Bluetooth. The caller has obtained the permissions. ----

    private val scanner
        get() = (context.getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager?)?.adapter?.bluetoothLeScanner

    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            handler.post { if (result.device !in found) found.add(result.device) }
        }
    }

    private val endScan = Runnable { stopScan() }

    @SuppressLint("MissingPermission")
    fun startScan(): Boolean {
        val scan = scanner ?: return false // Bluetooth is off or absent
        stopScan()
        found.clear()
        val filter = ScanFilter.Builder().setServiceUuid(BLE_MIDI_SERVICE).build()
        scan.startScan(listOf(filter), ScanSettings.Builder().build(), scanCallback)
        scanning.value = true
        handler.postDelayed(endScan, 10_000)
        return true
    }

    @SuppressLint("MissingPermission")
    fun stopScan() {
        handler.removeCallbacks(endScan)
        if (scanning.value) runCatching { scanner?.stopScan(scanCallback) }
        scanning.value = false
    }

    fun pair(device: BluetoothDevice) {
        stopScan()
        found.remove(device)
        // Once open, the device reaches onDeviceAdded like a USB one. The link
        // stays up while this handle is open.
        manager?.openBluetoothDevice(device, { opened ->
            if (opened == null) return@openBluetoothDevice
            if (closed) runCatching { opened.close() } else bluetoothLinks.add(opened)
        }, handler)
    }
}
