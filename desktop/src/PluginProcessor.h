#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <tandem/synth.h>

class TandemProcessor final : public juce::AudioProcessor
{
public:
    TandemProcessor();

    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                          { return true; }

    const juce::String getName() const override              { return "Tandem"; }
    bool acceptsMidi() const override                        { return true; }
    bool producesMidi() const override                       { return false; }
    double getTailLengthSeconds() const override             { return 10.0; }

    int getNumPrograms() override                            { return 1; }
    int getCurrentProgram() override                         { return 0; }
    void setCurrentProgram (int) override                    {}
    const juce::String getProgramName (int) override         { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::RangedAudioParameter& parameter (int index) const;

    // Used by the editor, safe to call from the message thread.
    void trigger()                      { ++triggerRequests; }
    void setHold (bool shouldHold)      { hold = shouldHold; }
    bool isHeld() const                 { return hold; }
    int getNoteCounter() const          { return noteCounter; }
    juce::MidiKeyboardState keyboardState;

private:
    void updateParameters();

    juce::AudioProcessorValueTreeState state;
    std::atomic<float>* values[TANDEM_PARAM_COUNT] {};
    std::unique_ptr<tandem_synth, decltype (&tandem_destroy)> synth { nullptr, &tandem_destroy };
    std::atomic<bool> hold { false };
    std::atomic<int> triggerRequests { 0 };
    std::atomic<int> noteCounter { 0 };
    int handledTriggers = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TandemProcessor)
};
