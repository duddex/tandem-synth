# Tandem

A monophonic two-oscillator synthesizer in the spirit of semi-modular twin-VCO
instruments: two oscillators with a divided-sawtooth PWM, a four-pole ladder
filter and two attack/decay envelopes. "Tandem" is a working name. The project
is not affiliated with any hardware maker.

## Layout

| Folder | Contents |
|---|---|
| `core/` | Sound engine in C99, shared by every build; effects and sequencer used by Android only |
| `desktop/` | JUCE 9 standalone app, VST3 and AU |
| `android/` | Kotlin and Compose app, Oboe and NDK |
| `tests/` | Core, effects, sequencer and processor tests |
| `assets/` | Fonts (SIL Open Font License) |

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

## Build the Android app

Needs JDK 17 or newer, the Android SDK (platform 36), NDK 28.2 and CMake
3.22.1. Runs on Android 7 or newer. The UI tests run on the computer with
Robolectric, so no phone or emulator is needed for them.

```sh
cd android
./gradlew testDebugUnitTest assembleDebug
```

## Playing

| Control | Behaviour |
|---|---|
| Frequency knobs | Four octaves up from middle C (261.6 Hz) |
| MIDI | Note 60 plays the knob pitches; other notes transpose both oscillators |
| Note off | Ignored: the envelopes are attack and decay only |
| Retrigger | Ignored during an envelope's attack; otherwise the attack restarts |
| Hold | Both envelopes stay fully open |
| PWM | Pulse width follows a hidden sawtooth at the VCO frequency divided by 1-16 |
| Fine tuning | Desktop: Ctrl/Cmd/Shift-drag. Android: move the finger sideways while dragging |
| Reset a knob | Double click or double tap |

The standalone and Android apps have an on-screen keyboard (notes 36-72).
Android can shift it by up to two octaves. Plugins use the host's MIDI.

## Effects (Android only)

The **FX** button swaps the oscillators for a tape delay (sync, time, repeats,
wow, mix) into a stereo reverb (decay, tone, mix). Both mixes start at zero, which
leaves the synth's sound unchanged. Repeats above about 90 % build up on
their own. Changing the time glides like a tape machine. With sync at anything
but Free, the delay follows the sequencer's tempo (dotted eighth by default).

## Sequencer (Android only)

The **SEQ** button swaps the oscillators for 16 steps with tempo, step length
(1/4, 1/8, 1/16) and loop length. Tap a step to switch it on or off and drag it
up or down for its pitch, up to two octaves each way. **PLAY** works from every
page. While it runs, keys and MIDI notes move the root instead of playing. The
envelopes still ignore steps that arrive during their attack. The sequencer
stops when the app goes to the background.

## License

GNU Affero General Public License v3.0 (see `LICENSE`), matching the open-source
option of JUCE.
