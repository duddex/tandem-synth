#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String formatValue (int index, float value)
{
    char text[32];
    tandem_param_format (index, value, text, sizeof (text));
    return juce::String::fromUTF8 (text);
}

// Ranges, curves, names and readouts all come from the core's table.
juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < TANDEM_PARAM_COUNT; ++i)
    {
        const auto& info = *tandem_get_param_info (i);
        const juce::ParameterID id { info.id, 1 };

        if (i == TANDEM_VCO1_WAVE || i == TANDEM_VCO2_WAVE)
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (
                id, info.name, juce::StringArray { "Saw", "Pulse", "PWM" }, (int) info.default_value));
        }
        else if (info.curve == TANDEM_CURVE_STEPPED)
        {
            layout.add (std::make_unique<juce::AudioParameterInt> (
                id, info.name, (int) info.min_value, (int) info.max_value, (int) info.default_value));
        }
        else
        {
            juce::NormalisableRange<float> range {
                info.min_value, info.max_value,
                [i] (float, float, float proportion) { return tandem_param_from_normalised (i, proportion); },
                [i] (float, float, float value)      { return tandem_param_to_normalised (i, value); }
            };

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                id, info.name, range, info.default_value,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                    [i] (float value, int) { return formatValue (i, value); })));
        }
    }

    return layout;
}
} // namespace

TandemProcessor::TandemProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "Tandem", createLayout())
{
    for (int i = 0; i < TANDEM_PARAM_COUNT; ++i)
        values[i] = state.getRawParameterValue (tandem_get_param_info (i)->id);
}

juce::RangedAudioParameter& TandemProcessor::parameter (int index) const
{
    return *state.getParameter (tandem_get_param_info (index)->id);
}

void TandemProcessor::updateParameters()
{
    for (int i = 0; i < TANDEM_PARAM_COUNT; ++i)
        tandem_set_param (synth.get(), i, values[i]->load());
}

void TandemProcessor::prepareToPlay (double sampleRate, int)
{
    synth.reset (tandem_create (sampleRate, 0));

    if (synth == nullptr)
        return;

    updateParameters();
    tandem_reset (synth.get());
    handledTriggers = triggerRequests;
    keyboardState.reset();
    setLatencySamples (tandem_latency_samples (synth.get()));
}

bool TandemProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void TandemProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    if (synth == nullptr || buffer.getNumChannels() == 0)
    {
        buffer.clear();
        return;
    }

    updateParameters();
    tandem_set_hold (synth.get(), hold ? 1 : 0);

    if (const int requested = triggerRequests; requested != handledTriggers)
    {
        handledTriggers = requested;
        tandem_trigger (synth.get());
    }

    // Adds the on-screen keyboard's notes and tracks incoming ones for display.
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    auto* out = buffer.getWritePointer (0);
    int done = 0;

    for (const auto event : midi)
    {
        const auto message = event.getMessage();

        if (! message.isNoteOn())
            continue;

        const int position = juce::jlimit (done, numSamples, event.samplePosition);
        tandem_process (synth.get(), out + done, position - done);
        done = position;
        tandem_note_on (synth.get(), message.getNoteNumber());
        ++noteCounter;
    }

    tandem_process (synth.get(), out + done, numSamples - done);

    for (int channel = 1; channel < buffer.getNumChannels(); ++channel)
        buffer.copyFrom (channel, 0, buffer, 0, 0, numSamples);

    midi.clear();
}

void TandemProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void TandemProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* TandemProcessor::createEditor()
{
    return new TandemEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TandemProcessor();
}
