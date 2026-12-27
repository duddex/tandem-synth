// Drives the JUCE processor the way a host or the standalone app does.
#include "PluginProcessor.h"

#include <iostream>

static int failures;
#define CHECK(cond, message) do { if (! (cond)) { ++failures; std::cout << "FAIL: " << message << "\n"; } } while (false)

extern juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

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
    CHECK (render (p) == 0.0f, "envelope has ended without a note off");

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

    p.setHold (true);
    render (p, {}, 600);
    CHECK (render (p) > 0.01f, "hold sustains");
    p.setHold (false);
    render (p, {}, 500);
    CHECK (render (p) == 0.0f, "release of hold decays to silence");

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

    // Picture of the plugin window, which has no keyboard.
    if (argc > 1)
    {
        p.setStateInformation (saved.getData(), (int) saved.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        editor->setSize (1200, 460);
        const juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), stream);
        CHECK (editor->getHeight() == 460, "plugin window has no keyboard");
    }

    std::cout << (failures == 0 ? "all processor tests passed" : "processor tests failed") << std::endl;
    return failures != 0 ? 1 : 0;
}
