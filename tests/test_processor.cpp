// Drives the JUCE processor the way a host or the standalone app does.
#include "PluginProcessor.h"

#include <iostream>

static int failures;
#define CHECK(cond, message) do { if (! (cond)) { ++failures; std::cout << "FAIL: " << message << "\n"; } } while (false)

extern juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

// A host playing at a given tempo.
struct Host final : juce::AudioPlayHead
{
    double bpm = 0.0;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        return info;
    }
};

// Presses the button with this caption somewhere inside a component.
static bool press (juce::Component& parent, const juce::String& caption)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* button = dynamic_cast<juce::Button*> (child))
            if (button->getButtonText() == caption && button->onClick != nullptr)
            {
                button->onClick();
                return true;
            }

        if (press (*child, caption))
            return true;
    }

    return false;
}

static float render (TandemProcessor& p, juce::MidiBuffer midi = {}, int blocks = 1)
{
    juce::AudioBuffer<float> buffer (2, 512);
    float peak = 0.0f;
    for (int i = 0; i < blocks; ++i)
    {
        p.processBlock (buffer, midi);
        midi.clear();
        peak = juce::jmax (peak, buffer.getMagnitude (0, 0, 512), buffer.getMagnitude (1, 0, 512));
    }
    return peak;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<juce::AudioProcessor> owner (createPluginFilter());
    auto& p = dynamic_cast<TandemProcessor&> (*owner);
    p.prepareToPlay (48000.0, 512);

    CHECK (render (p) == 0.0f, "silent before any note");

    {
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 300);
        juce::AudioBuffer<float> buffer (2, 512);
        p.processBlock (buffer, midi);
        CHECK (buffer.getMagnitude (0, 0, 300) == 0.0f, "nothing before the note's sample position");
        CHECK (buffer.getMagnitude (0, 300, 212) > 0.01f, "note sounds from its position");
        CHECK (buffer.getMagnitude (1, 300, 212) == buffer.getMagnitude (0, 300, 212), "both channels");
    }

    render (p, {}, 500);
    CHECK (render (p) > 0.01f, "a held note sustains");
    {
        juce::MidiBuffer release;
        release.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
        render (p, release, 500);
    }
    CHECK (render (p) == 0.0f, "releasing the key ends it");

    // The last key released closes the gate, and so does "all notes off".
    {
        juce::MidiBuffer chord;
        chord.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        chord.addEvent (juce::MidiMessage::noteOn (2, 64, (juce::uint8) 100), 0);
        chord.addEvent (juce::MidiMessage::noteOff (1, 60), 10);
        render (p, chord, 500);
        CHECK (render (p) > 0.01f, "one key is still down");
        juce::MidiBuffer allOff;
        allOff.addEvent (juce::MidiMessage::allNotesOff (2), 0);
        render (p, allOff, 500);
        CHECK (render (p) == 0.0f, "all notes off");
    }

    p.trigger();
    p.setTriggerDown (true);
    render (p, {}, 500);
    CHECK (render (p) > 0.01f, "TRIGGER sustains while down");
    p.setTriggerDown (false);
    render (p, {}, 500);
    CHECK (render (p) == 0.0f, "and decays when let go");

    juce::MidiBuffer off;
    off.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 0), 0); // velocity 0 = note off
    CHECK (render (p, off, 4) == 0.0f, "velocity 0 does not trigger");

    p.keyboardState.noteOn (1, 48, 1.0f);
    CHECK (render (p, {}, 4) > 0.01f, "on-screen keyboard");
    p.keyboardState.noteOff (1, 48, 0.0f);
    render (p, {}, 500);

    p.trigger();
    CHECK (render (p, {}, 4) > 0.01f, "trigger button");
    render (p, {}, 500);

    p.setLoop (true);
    render (p, {}, 600);
    CHECK (render (p) > 0.01f, "loop sounds");
    p.setLoop (false);
    render (p, {}, 500);
    CHECK (render (p) == 0.0f, "after the loop it decays to silence");

    p.setPlaying (true);
    p.setLoop (true);
    CHECK (! p.isPlaying() && p.isLooping(), "LOOP stops the sequencer");
    p.setPlaying (true);
    CHECK (p.isPlaying() && ! p.isLooping(), "the sequencer ends LOOP");
    p.setPlaying (false);
    render (p, {}, 600);

    auto& cutoff = p.parameter (TANDEM_CUTOFF);
    auto& divide = p.parameter (TANDEM_VCO2_PWM_DIVIDE);
    cutoff.setValueNotifyingHost (0.25f);
    divide.setValueNotifyingHost (divide.convertTo0to1 (7.0f));
    juce::MemoryBlock saved;
    p.getStateInformation (saved);
    cutoff.setValueNotifyingHost (0.9f);
    divide.setValueNotifyingHost (0.0f);
    p.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK (std::abs (cutoff.getValue() - 0.25f) < 0.001f, "cutoff restored");
    CHECK (juce::roundToInt (divide.convertFrom0to1 (divide.getValue())) == 7, "divide restored");
    CHECK (cutoff.getCurrentValueAsText() == "112.5 Hz", "readout " << cutoff.getCurrentValueAsText());

    // MIDI controllers set the knobs.
    {
        const auto send = [&p] (int controller, int value)
        {
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::controllerEvent (3, controller, value), 100);
            render (p, midi);
        };
        const auto value = [&p] (int index)
        {
            auto& knob = p.parameter (index);
            return knob.convertFrom0to1 (knob.getValue());
        };
        send (74, 127);
        CHECK (value (TANDEM_CUTOFF) > 19900.0f, "CC 74 opens the filter");
        send (29, 0);
        CHECK (std::abs (value (TANDEM_VCA_DECAY) - 0.005f) < 0.0001f, "CC 29 sets the amp decay");
        send (22, 64);
        CHECK (std::abs (value (TANDEM_EG_AMOUNT)) < 0.001f, "CC 22 at 64 is no effect");
        send (7, 0);
        p.trigger();
        render (p, {}, 40);
        CHECK (render (p) == 0.0f, "CC 7 turns the volume down");
        const auto before = p.parameter (TANDEM_VCO1_FREQ).getValue();
        send (1, 100);
        CHECK (p.parameter (TANDEM_VCO1_FREQ).getValue() == before, "other controllers do nothing");
        for (const int index : { TANDEM_CUTOFF, TANDEM_VCA_DECAY, TANDEM_EG_AMOUNT, TANDEM_VOLUME })
            p.parameter (index).setValueNotifyingHost (p.parameter (index).getDefaultValue());
        render (p, {}, 500);
    }

    // Sequencer: the pattern plays by itself and a key moves its root.
    cutoff.setValueNotifyingHost (cutoff.getDefaultValue());
    render (p, {}, 500);
    p.setPlaying (true);
    CHECK (render (p, {}, 4) > 0.01f, "sequencer plays");
    CHECK (p.getSequencerPosition() == 0, "first step");
    p.keyboardState.noteOn (1, 55, 1.0f);
    render (p, {}, 4);
    CHECK (p.getRoot() == 55, "a key moves the root");
    p.keyboardState.noteOff (1, 55, 0.0f);
    p.setPlaying (false);
    render (p, {}, 500);
    CHECK (p.getSequencerPosition() == -1, "stopped");
    CHECK (render (p) == 0.0f, "silent once stopped");

    // A plugin takes the host's tempo, even one beyond its own knob. At 240 BPM
    // an eighth is 6000 samples, so 30 blocks reach the third step.
    {
        Host host;
        host.bpm = 240.0;
        p.setPlayHead (&host);
        p.setPlaying (true);
        render (p, {}, 30);
        CHECK (p.getHostTempo() == 240.0, "host tempo read");
        CHECK (p.getSequencerPosition() == 2, "steps at the host's tempo");
        p.setPlaying (false);
        p.setPlayHead (nullptr);
        render (p, {}, 500);

        p.setPlaying (true);
        render (p, {}, 30); // 110 BPM again: the second step
        CHECK (p.getHostTempo() == 0.0 && p.getSequencerPosition() == 1, "own tempo without a host's");
        p.setPlaying (false);
        render (p, {}, 500);
    }

    // Effects: the reverb rings on after the note, and differs between channels.
    auto& reverbMix = p.parameter (tandemFxBase + TANDEM_FX_REVERB_MIX);
    reverbMix.setValueNotifyingHost (1.0f);
    render (p, {}, 20);
    p.trigger();
    {
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer none;
        float difference = 0.0f;
        for (int i = 0; i < 60; ++i)
        {
            p.processBlock (buffer, none);
            for (int n = 0; n < 512; ++n)
                difference = juce::jmax (difference, std::abs (buffer.getSample (0, n) - buffer.getSample (1, n)));
        }
        CHECK (difference > 0.001f, "stereo reverb");
    }
    {
        juce::AudioBuffer<float> mono (1, 512);
        juce::MidiBuffer none;
        p.processBlock (mono, none);
        CHECK (mono.getMagnitude (0, 0, 512) > 0.0f, "mono output");
    }
    reverbMix.setValueNotifyingHost (0.0f);

    // Pattern, octave and effect settings are saved. Freeze is not restored.
    auto& freeze = p.parameter (tandemFxBase + TANDEM_FX_REVERB_FREEZE);
    p.setStep (3, { -7, true });
    p.setOctave (1);
    freeze.setValueNotifyingHost (1.0f);
    reverbMix.setValueNotifyingHost (0.5f);
    juce::MemoryBlock pattern;
    p.getStateInformation (pattern);
    p.setStep (3, { 0, false });
    p.setOctave (-2);
    reverbMix.setValueNotifyingHost (0.0f);
    p.setStateInformation (pattern.getData(), (int) pattern.getSize());
    CHECK (p.getStep (3).offset == -7 && p.getStep (3).on, "step restored");
    CHECK (p.getOctave() == 1, "octave restored");
    CHECK (std::abs (reverbMix.getValue() - 0.5f) < 0.001f, "reverb mix restored");
    CHECK (freeze.getValue() == 0.0f, "freeze starts off");

    // Pictures of the plugin window's three pages.
    if (argc > 1)
    {
        p.setOctave (0);
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        editor->setSize (1200, 680);
        const juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), stream);
        CHECK (editor->getHeight() == 680, "plugin window has the keyboard");

        for (const auto* caption : { "FX", "SEQ" })
        {
            CHECK (press (*editor, caption), "button " << caption);
            const auto page = file.getSiblingFile (file.getFileNameWithoutExtension() + "-" + caption + ".png");
            page.deleteFile();
            juce::FileOutputStream pageStream (page);
            juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), pageStream);
        }
    }

    std::cout << (failures == 0 ? "all processor tests passed" : "processor tests failed") << std::endl;
    return failures != 0 ? 1 : 0;
}
