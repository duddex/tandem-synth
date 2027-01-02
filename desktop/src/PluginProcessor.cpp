#include "PluginProcessor.h"
#include "PluginEditor.h"

const tandem_param_info& tandemInfo (int index)
{
    if (index < tandemFxBase)
        return *tandem_get_param_info (index);
    if (index < tandemSeqBase)
        return *tandem_fx_get_param_info (index - tandemFxBase);
    return *tandem_seq_get_param_info (index - tandemSeqBase);
}

juce::String tandemFormat (int index, float value)
{
    char text[32];

    if (index < tandemFxBase)
        tandem_param_format (index, value, text, sizeof (text));
    else if (index < tandemSeqBase)
        tandem_fx_param_format (index - tandemFxBase, value, text, sizeof (text));
    else
        tandem_seq_param_format (index - tandemSeqBase, value, text, sizeof (text));

    return juce::String::fromUTF8 (text);
}

namespace
{
constexpr int freezeIndex = tandemFxBase + TANDEM_FX_REVERB_FREEZE;

// The pattern a new instance starts with, the same as the Android app's.
constexpr int rest = 100;
constexpr int defaultPattern[TANDEM_SEQ_STEPS] = { 0, 0, 12, rest, 7, 0, 3, rest, 0, 0, 12, 10, 7, rest, -5, 3 };

float fromNormalised (int index, float proportion)
{
    return index < tandemFxBase ? tandem_param_from_normalised (index, proportion)
                                : tandem_fx_param_from_normalised (index - tandemFxBase, proportion);
}

float toNormalised (int index, float value)
{
    return index < tandemFxBase ? tandem_param_to_normalised (index, value)
                                : tandem_fx_param_to_normalised (index - tandemFxBase, value);
}

// Ranges, curves, names and readouts all come from the core's tables.
juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < tandemParamCount; ++i)
    {
        const auto& info = tandemInfo (i);
        const juce::ParameterID id { info.id, 1 };

        if (i == TANDEM_VCO1_WAVE || i == TANDEM_VCO2_WAVE)
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (
                id, info.name, juce::StringArray { "Saw", "Pulse", "PWM" }, (int) info.default_value));
        }
        else if (i == freezeIndex)
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (id, info.name, false));
        }
        else if (info.curve == TANDEM_CURVE_STEPPED)
        {
            layout.add (std::make_unique<juce::AudioParameterInt> (
                id, info.name, (int) info.min_value, (int) info.max_value, (int) info.default_value,
                juce::AudioParameterIntAttributes().withStringFromValueFunction (
                    [i] (int value, int) { return tandemFormat (i, (float) value); })));
        }
        else
        {
            juce::NormalisableRange<float> range {
                info.min_value, info.max_value,
                [i] (float, float, float proportion) { return fromNormalised (i, proportion); },
                [i] (float, float, float value)      { return toNormalised (i, value); }
            };

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                id, info.name, range, info.default_value,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                    [i] (float value, int) { return tandemFormat (i, value); })));
        }
    }

    return layout;
}
} // namespace

TandemProcessor::TandemProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "Tandem", createLayout())
{
    for (int i = 0; i < tandemParamCount; ++i)
        values[i] = state.getRawParameterValue (tandemInfo (i).id);

    resetSteps();
}

void TandemProcessor::resetSteps()
{
    for (int i = 0; i < TANDEM_SEQ_STEPS; ++i)
        setStep (i, defaultPattern[i] == rest ? Step { 0, false } : Step { defaultPattern[i], true });
}

TandemProcessor::Step TandemProcessor::getStep (int step) const
{
    const int code = steps[step];
    return { code >> 1, (code & 1) != 0 };
}

void TandemProcessor::setStep (int step, Step value)
{
    steps[step] = juce::jlimit (-TANDEM_SEQ_MAX_OFFSET, TANDEM_SEQ_MAX_OFFSET, value.offset) * 2 + (value.on ? 1 : 0);
}

juce::RangedAudioParameter& TandemProcessor::parameter (int index) const
{
    return *state.getParameter (tandemInfo (index).id);
}

void TandemProcessor::updateParameters()
{
    for (int i = 0; i < TANDEM_PARAM_COUNT; ++i)
        tandem_set_param (synth.get(), i, values[i]->load());
    for (int i = 0; i < TANDEM_FX_PARAM_COUNT; ++i)
        tandem_fx_set_param (fx.get(), i, values[tandemFxBase + i]->load());
    for (int i = 0; i < TANDEM_SEQ_PARAM_COUNT; ++i)
        tandem_seq_set_param (seq.get(), i, values[tandemSeqBase + i]->load());

    // A plugin follows the host's tempo, the standalone app its own control.
    const double host = hostTempo;
    if (host > 0.0)
        tandem_seq_set_tempo (seq.get(), host);
    tandem_fx_set_tempo (fx.get(), host > 0.0 ? (float) host : values[tandemSeqBase + TANDEM_SEQ_TEMPO]->load());

    for (int i = 0; i < TANDEM_SEQ_STEPS; ++i)
    {
        const auto step = getStep (i);
        tandem_seq_set_step (seq.get(), i, step.offset, step.on ? 1 : 0);
    }
}

double TandemProcessor::readHostTempo() const
{
    if (wrapperType != wrapperType_Standalone)
        if (auto* head = getPlayHead())
            if (const auto now = head->getPosition())
                if (const auto bpm = now->getBpm(); bpm && *bpm >= 20.0 && *bpm <= 400.0)
                    return *bpm;

    return 0.0;
}

void TandemProcessor::prepareToPlay (double sampleRate, int)
{
    synth.reset (tandem_create (sampleRate, 0));
    fx.reset (tandem_fx_create (sampleRate));
    seq.reset (tandem_seq_create (sampleRate));

    if (synth == nullptr || fx == nullptr || seq == nullptr)
    {
        synth.reset();
        return;
    }

    tandem_seq_set_root (seq.get(), root);
    updateParameters();
    tandem_reset (synth.get());
    tandem_fx_reset (fx.get());
    handledTriggers = triggerRequests;
    keysDown.reset();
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

    hostTempo = readHostTempo(); // only valid while processing
    updateParameters();
    tandem_set_loop (synth.get(), loop ? 1 : 0);
    tandem_seq_set_playing (seq.get(), playing ? 1 : 0);
    updateGate();

    if (const int requested = triggerRequests; requested != handledTriggers)
    {
        handledTriggers = requested;
        tandem_trigger (synth.get());
    }

    // Adds the on-screen keyboard's notes and tracks incoming ones for display.
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    int done = 0;

    for (const auto event : midi)
    {
        const auto message = event.getMessage();

        const bool allOff = message.isAllNotesOff() || message.isAllSoundOff();

        const int param = message.isController() ? tandem_cc_param (message.getControllerNumber()) : -1;

        if (! message.isNoteOnOrOff() && ! allOff && param < 0)
            continue;

        const int start = juce::jlimit (done, numSamples, event.samplePosition);
        render (left + done, right != nullptr ? right + done : nullptr, start - done);
        done = start;

        if (param >= 0)
        {
            control (param, tandem_cc_value (param, message.getControllerValue()));
        }
        else if (allOff)
        {
            keysDown.reset();
        }
        else
        {
            const auto key = (size_t) ((message.getChannel() - 1) * 128 + message.getNoteNumber());
            keysDown.set (key, message.isNoteOn());

            if (message.isNoteOn())
            {
                tandem_seq_key (seq.get(), synth.get(), message.getNoteNumber()); // moves the root while playing
                ++noteCounter;
            }
        }

        updateGate();
    }

    render (left + done, right != nullptr ? right + done : nullptr, numSamples - done);

    position = tandem_seq_position (seq.get());
    for (int i = 0; i < 2; ++i)
        envelopeLevels[i] = tandem_envelope_level (synth.get(), i);
    root = tandem_seq_get_root (seq.get());
    midi.clear();
}

// A control change takes the knob's place. The host and the editor follow.
void TandemProcessor::control (int param, float value)
{
    auto& target = parameter (param);
    target.setValueNotifyingHost (target.convertTo0to1 (value));
    tandem_set_param (synth.get(), param, value);
}

// Keys and TRIGGER sustain the envelopes, except while the sequencer runs, when
// keys only move its root.
void TandemProcessor::updateGate()
{
    tandem_set_gate (synth.get(), ! playing && (keysDown.any() || triggerDown) ? 1 : 0);
}

// The sequencer drives the synth, whose output runs through the effects. A mono
// output gets the average of the two effect channels.
void TandemProcessor::render (float* left, float* right, int frames)
{
    constexpr int chunk = 256;
    float mono[chunk], stereo[2 * chunk];

    for (int done = 0; done < frames; done += chunk)
    {
        const int count = juce::jmin (chunk, frames - done);
        tandem_seq_render (seq.get(), synth.get(), mono, count);
        tandem_fx_process (fx.get(), mono, stereo, count);

        for (int i = 0; i < count; ++i)
        {
            if (right != nullptr)
            {
                left[done + i] = stereo[2 * i];
                right[done + i] = stereo[2 * i + 1];
            }
            else
            {
                left[done + i] = 0.5f * (stereo[2 * i] + stereo[2 * i + 1]);
            }
        }
    }
}

void TandemProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto tree = state.copyState();
    juce::StringArray pattern;

    for (int i = 0; i < TANDEM_SEQ_STEPS; ++i)
        pattern.add (juce::String (steps[i].load()));

    tree.setProperty ("steps", pattern.joinIntoString (","), nullptr);
    tree.setProperty ("octave", octave.load(), nullptr);

    if (const auto xml = tree.createXml())
        copyXmlToBinary (*xml, destination);
}

void TandemProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
    {
        if (! xml->hasTagName (state.state.getType()))
            return;

        const auto tree = juce::ValueTree::fromXml (*xml);
        state.replaceState (tree);

        // States saved by earlier versions have no pattern.
        resetSteps();
        const auto pattern = juce::StringArray::fromTokens (tree.getProperty ("steps").toString(), ",", "");

        for (int i = 0; i < juce::jmin (pattern.size(), TANDEM_SEQ_STEPS); ++i)
        {
            const int code = pattern[i].getIntValue();
            setStep (i, { code >> 1, (code & 1) != 0 });
        }

        setOctave (tree.getProperty ("octave", 0));

        // Freeze is not restored: there would be no tail to hold.
        parameter (freezeIndex).setValueNotifyingHost (0.0f);
    }
}

juce::AudioProcessorEditor* TandemProcessor::createEditor()
{
    return new TandemEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TandemProcessor();
}
