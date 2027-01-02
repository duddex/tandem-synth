# Tandem

A monophonic two-oscillator synthesizer in the spirit of semi-modular twin-VCO
instruments: two oscillators with a divided-sawtooth PWM, a four-pole ladder
filter and two attack/decay envelopes.

The envelopes are the unusual part. They have only attack and decay, and one
that is still in its attack ignores new triggers. With different attack times,
the filter and the volume follow the same notes in different rhythms (see
[Envelopes](#envelopes)).

Builds for Windows, macOS, Linux and Android are on the
[Releases page](https://github.com/duddex/tandem-synth/releases). They can be
older than what this page describes; to get the latest, build it yourself (see
[below](#build-the-desktop-app-and-plugins)).

## Screenshots

### Android

![Android app with the oscillator page](docs/screenshots/android-synth.png)

| Sequencer | Effects |
|---|---|
| ![16-step sequencer](docs/screenshots/android-sequencer.png) | ![Tape delay and reverb](docs/screenshots/android-effects.png) |

### Desktop

![Desktop standalone app](docs/screenshots/desktop.png)

| Sequencer | Effects |
|---|---|
| ![Desktop sequencer page](docs/screenshots/desktop-sequencer.png) | ![Desktop effects page](docs/screenshots/desktop-effects.png) |

## Effects

The **FX** button swaps the oscillators for a tape delay (sync, time, repeats,
wow, mix) into a stereo reverb. Both mixes start at zero, which leaves the
synth's sound unchanged.

### Delay

| Control | What it does |
|---|---|
| **SYNC** | **Free**, or a note value that follows the tempo (dotted eighth by default) |
| **TIME** | Time between echoes, when **SYNC** is on **Free**; dimmed otherwise |
| **REPEATS** | How much of each echo is fed back; above about 90 % they build up on their own |
| **WOW** | Unsteadiness in the pitch of the echoes, as from a worn tape machine |
| **MIX** | How loud the echoes are |

**Wow** is a tape term. A tape machine's motor and rollers never run perfectly
evenly, so the tape speeds up and slows down a little, and the pitch of what it
plays wavers. Slow wavering is called wow, fast wavering flutter. The **WOW**
knob adds both: a slow swell about every 1.7 seconds and a faint quiver about
six times a second. It affects only the echoes, never the dry sound, and each
repeat picks up more of it. At 0 the echoes keep a steady pitch.

The echoes also lose some highs and lows with every repeat, so they get duller
and thinner as they fade. Changing the time glides the pitch, like changing the
speed of a tape machine.

### Reverb

| Control | What it does |
|---|---|
| **ROOM** | A small, tight space |
| **HALL** | A large space (the default) |
| **PLATE** | In between in size, with a denser tail |
| **DECAY** | Length of the tail, 0.3 to 12 seconds |
| **TONE** | How fast the highs die away, 1 to 12 kHz; lower is darker |
| **PRE** | Delay before the tail starts, up to 250 ms |
| **MOD** | Slowly varies the reverb's delay lines for a lusher, less metallic tail |
| **MIX** | Balance between the dry sound and the reverb |
| **FREEZE** | Holds the current tail and lets no new sound into it, so you can play over it |

To use Freeze, turn up **MIX**, play, and press it while the tail is still
ringing. It is always off when the app or a saved project is opened.

## Sequencer

The **SEQ** button swaps the oscillators for 16 steps with tempo, step length
(1/4, 1/8, 1/16) and loop length. Tap a step to switch it on or off and drag it
up or down for its pitch, up to two octaves each way. **PLAY** works from every
page. While it runs, keys and MIDI notes move the root instead of playing. The
envelopes still ignore steps that arrive during their attack. The Android
sequencer stops when the app goes to the background.

The apps use their own **TEMPO**. A plugin follows the host's tempo, for the
sequencer and the synced delay, and uses **TEMPO** only if the host gives none.
**PLAY** still starts and stops it, not the host's transport.

## Playing

The synth plays one note at a time. MIDI note 60 plays the pitches set on the
two **FREQUENCY** knobs (two octaves either side of middle C, 261.6 Hz), and other
notes move both oscillators together. The apps and plugins have an on-screen
keyboard (notes 36-72 on the desktop), which can be shifted by up to two
octaves. The Android keyboard shows as many keys as fit at a comfortable width
(at least 40 dp a white key on phones, 52 dp on tablets): from an octave and a
half to five octaves, C to C, or F to C on big tablets. Plugins also take the
host's MIDI.

### Scales

The **SCALE** button, left of the keyboard, snaps both **FREQUENCY** knobs and
the sequencer steps to a scale starting on C. Each press moves to the next mode,
and after the last one back to **OFF**.

| Button | Notes it allows | Tuning |
|---|---|---|
| **OFF** | Any pitch | |
| **CHROM** | All twelve notes | Equal temperament |
| **MAJOR** | C D E F G A B | Equal temperament |
| **MINOR** | C D E♭ F G A♭ B♭ (natural minor) | Equal temperament |
| **PURE** | All twelve notes | Just intonation |
| **PURE MAJ** | C D E F G A B | Just intonation |
| **PURE MIN** | C D E♭ F G A♭ B♭ | Just intonation |

**Equal temperament** divides the octave into twelve equal steps, as on a piano.
Every key sounds the same, but apart from the octave no interval is quite pure.

**Just intonation** tunes each note to a simple frequency ratio above C:

| C | D♭ | D | E♭ | E | F | F♯ | G | A♭ | A | B♭ | B |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 16/15 | 9/8 | 6/5 | 5/4 | 4/3 | 45/32 | 3/2 | 8/5 | 5/3 | 9/5 | 15/8 |

Intervals against C then sound calm, with little beating. Some intervals between
other notes are noticeably off; D to A is one.

**Which to choose:** **OFF** for free tuning and effects, **CHROM** to play in
tune with other instruments, **MAJOR** or **MINOR** so that any knob or step
position fits the key, and the **PURE** modes for drones and chords on C.

- The knob readouts show the pitch you hear. Knobs and steps keep their
  settings, so **OFF** brings them back.
- A step snaps as a whole: the knob's pitch plus the step's offset.
- Keys and MIDI notes then move the result in equal semitones.
- The drift still applies, so pure intervals move a little.

### Oscillator drift

The two oscillators are never exactly in tune, as on analog hardware. Each one
wanders slowly and on its own, up to 3 cents either side of its setting. With
both knobs on the same pitch they drift about 0.3 Hz apart at middle C, which
makes the sound fatter.

### Envelopes

There are two, one for the filter (VCF) and one for the volume (VCA). Each note
triggers both, and each has only **attack** (1 ms to 10 s) and **decay** (5 ms to
10 s).

- **The volume decays like the hardware's.** The amp decay follows a curve
  fitted to a recording: it stays loud longer than the filter's plain
  exponential, then drops away. The decay time is the time until silence.
- **Held keys sustain.** While a key (on screen or MIDI) or **TRIG** is down,
  both envelopes stay at full level. The decay starts when the last one is
  released. A key released during the attack lets the attack finish first. With
  **LOOP** on, keys do not sustain.
- **Sequencer steps only trigger.** A step rises, then fades at once. While the
  sequencer runs, held keys do not sustain.
- **Triggers are ignored during the attack.** An envelope that is still rising
  finishes first. The note still changes pitch.
- **Otherwise a trigger restarts the attack** from the current level, without a
  jump.
- **Each envelope decides for itself.** Both get the same triggers, but with
  different attack times they follow them in different rhythms.
- **EG AMT** sets how far the filter envelope moves the cutoff: up to ten
  octaves, upwards for positive values and downwards for negative ones.
- **LOOP** restarts each envelope as soon as its own decay ends, so the two run
  in their own rhythms without a key. Keys still set the pitch and restart both,
  but holding one no longer sustains. Switching LOOP off lets the running cycle
  finish.
- **LOOP** and the sequencer exclude each other: switching LOOP on stops a
  running sequencer, and **PLAY** switches LOOP off.
- The eight green LEDs under each envelope's knobs show its level: they fill
  while it rises and empty while it falls.

To hear the two rhythms, set the filter attack to 0.6 s, keep the amp attack
short and play a steady pulse. With notes every 250 ms, the volume follows every
one but the filter only every third. In the Android app, the sequencer at
110 BPM in 1/8 steps with all steps on does the same.

### MIDI control changes

| Control | CC |
|---|---|
| Filter attack | 23 |
| Filter decay | 24 |
| Amp attack | 28 |
| Amp decay | 29 |
| Cutoff | 74 |
| Resonance | 71 |
| Filter envelope amount (**EG AMT**) | 22: 0 is -100 %, 64 no effect, 127 +100 % |
| Volume | 7 |

The apps and plugins respond to these on any channel. A value follows the same
curve as the knob and moves it, and turning the knob takes over again.

### Pulse width modulation

Each oscillator offers saw, pulse (a square wave) and PWM. In the PWM setting, a
hidden sawtooth changes the pulse width. It is not heard itself. It runs at the
oscillator's frequency divided by the **PWM ÷** knob (1-16), and is locked to
that oscillator.

- **The speed follows the note.** Higher notes modulate faster, and the pattern
  always repeats after a whole number of cycles.
- **Low divisions change the tone.** At 2, narrow and wider pulses alternate,
  which adds a tone an octave below the oscillator. At 3 or 4 the added tone is
  lower still.
- **High divisions sound like movement.** The width sweeps from about 50 % to
  90 % and jumps back. At 16 that is about 16 times a second at middle C, and
  slow enough on low notes to hear as pulsing.
- **At 1 nothing moves.** Every cycle is the same, a fixed pulse of about 83 %.
- **The two oscillators are separate.** Different divisions on each give two
  patterns that drift against each other.

The knob only has an effect with the wave switch on PWM, and is dimmed
otherwise.

### Controls

| Action | How |
|---|---|
| Fine tuning | Desktop: Ctrl/Cmd/Shift-drag. Android: move the finger sideways while dragging |
| Reset a knob | Double click or double tap |

## Audio buffer (Android only)

This setting is for Android. On the desktop, the buffer is set in the
standalone app's **Options** menu or by the plugin host.

A small buffer keeps the delay between touching a key and hearing it short, but
a slower device may crackle. The choice is under **SETUP**, which also shows the
buffer's size in milliseconds.

| Setting | Behaviour |
|---|---|
| **AUTO** (default) | Starts small and grows after each dropout, up to eight bursts |
| **×1 ×2 ×4 ×8** | A fixed number of bursts, the blocks the device's audio system works in |

Raise it if you hear crackles. Some devices have a minimum, so the smallest
settings can give the same size. Auto starts small again when the audio
restarts, so a slow device may crackle briefly at first.

Android 8.0 and older cannot count dropouts. There Auto uses a fixed ×4, and
SETUP says that dropouts are not counted.

## License

GNU Affero General Public License v3.0 (see `LICENSE`), matching the open-source
option of JUCE.

## Layout

| Folder | Contents |
|---|---|
| `core/` | Sound engine, effects and sequencer in C99, shared by every build |
| `desktop/` | JUCE 9 standalone app, VST3 and AU |
| `android/` | Kotlin and Compose app, Oboe and NDK |
| `tests/` | Core, effects, sequencer and processor tests |
| `tools/` | Renders a demo of the sound engine to a WAV file |
| `docs/` | Screenshots |
| `assets/` | Fonts (SIL Open Font License) and the desktop icon |

## Build the desktop app and plugins

CMake 3.22 or newer. JUCE 9.0.7 is downloaded on the first configure, or pass
`-DJUCE_DIR=/path/to/JUCE`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release
```

Results are in `build/desktop/Tandem_artefacts/`. Linux needs the development
packages listed in `.github/workflows/build.yml`, and the processor test needs a
display (`xvfb-run ctest ...`).

### Icon on Linux

Windows and macOS builds carry the icon in the program itself. A Linux program
cannot, so to get a menu entry with the icon, put `Tandem` somewhere on your
`PATH` and run:

```sh
install -Dm644 assets/icon/tandem.png ~/.local/share/icons/hicolor/1024x1024/apps/tandem.png
install -Dm644 desktop/linux/tandem.desktop ~/.local/share/applications/tandem.desktop
```

## Build the Android app

Needs JDK 21 or newer, the Android SDK (platform 36), NDK 28.2 and CMake
3.22.1. Runs on Android 5.1 or newer. The UI tests run on the computer with
Robolectric, so no phone or emulator is needed for them.

```sh
cd android
./gradlew testDebugUnitTest assembleDebug
```

## Install the APK on a phone

Take the APK from the Releases page, or use the one the build above writes to
`android/app/build/outputs/apk/debug/app-debug.apk`. It runs on Android 5.1 or
newer. MIDI keyboards, USB or Bluetooth, need Android 6 or newer.

**On the phone, without a computer connection**

1. Copy the APK to the phone, for example by USB or cloud storage.
2. Open it in the Files app.
3. If Android blocks it, tap **Settings** in the message, allow that app to
   install unknown apps, and go back.
4. Tap **Install**. Play Protect may warn about an unknown developer.

**From a computer, with adb**

1. On the phone, open **Settings > About phone** and tap **Build number** seven
   times. Then turn on **USB debugging** under **Developer options**.
2. Connect the phone and accept the debugging prompt on it.
3. Run:

```sh
adb install -r android/app/build/outputs/apk/debug/app-debug.apk
```

Menu names differ a little between phone makers.

**If the update is refused** ("App not installed", or
`INSTALL_FAILED_UPDATE_INCOMPATIBLE`), the installed copy was signed with a
different key, for example a release build over one you built yourself. Uninstall it
first, which also deletes its saved settings:

```sh
adb uninstall com.duddex.tandemsynth
```

A debug APK is for testing only. A release build (`./gradlew assembleRelease`)
is signed with your own key if `~/.android/tandem-keystore.properties`, or the
file named by `TANDEM_KEYSTORE`, gives `storeFile`, `storePassword`,
`keyAlias` and `keyPassword`. Without it the APK comes out unsigned and does
not install.
