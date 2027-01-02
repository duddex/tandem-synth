#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <tandem/fx.h>
#include <tandem/seq.h>

#include <bitset>

// Parameter numbers run through the three core tables in turn.
constexpr int tandemFxBase = TANDEM_PARAM_COUNT;
constexpr int tandemSeqBase = tandemFxBase + TANDEM_FX_PARAM_COUNT;
constexpr int tandemParamCount = tandemSeqBase + TANDEM_SEQ_PARAM_COUNT;
constexpr int tandemMaxOctave = 2;

const tandem_param_info& tandemInfo (int index);
juce::String tandemFormat (int index, float value);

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
    double getTailLengthSeconds() const override             { return 20.0; }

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
    void setTriggerDown (bool isDown)   { triggerDown = isDown; } // sustains like a held key
    // LOOP and the sequencer exclude each other: starting one ends the other.
    void setLoop (bool shouldLoop)      { loop = shouldLoop; if (shouldLoop) playing = false; }
    bool isLooping() const              { return loop; }
    float getEnvelopeLevel (int envelope) const { return envelopeLevels[envelope]; }
    int getNoteCounter() const          { return noteCounter; }
    void setPlaying (bool shouldPlay)   { playing = shouldPlay; if (shouldPlay) loop = false; }
    bool isPlaying() const              { return playing; }
    int getSequencerPosition() const    { return position; } // -1 when stopped
    int getRoot() const                 { return root; }
    // The tempo a plugin takes from its host, or 0 when it uses its own.
    double getHostTempo() const         { return hostTempo; }

    // A step's pitch in semitones above the root, and whether it sounds.
    struct Step { int offset; bool on; };
    Step getStep (int step) const;
    void setStep (int step, Step);

    // The on-screen keyboard's octave shift, saved with the rest.
    int getOctave() const               { return octave; }
    void setOctave (int shift)          { octave = juce::jlimit (-tandemMaxOctave, tandemMaxOctave, shift); }

    juce::MidiKeyboardState keyboardState;

private:
    void updateParameters();
    double readHostTempo() const;
    void render (float* left, float* right, int frames);
    void updateGate();
    void control (int param, float value);
    void resetSteps();

    juce::AudioProcessorValueTreeState state;
    std::atomic<float>* values[tandemParamCount] {};
    std::unique_ptr<tandem_synth, decltype (&tandem_destroy)> synth { nullptr, &tandem_destroy };
    std::unique_ptr<tandem_fx, decltype (&tandem_fx_destroy)> fx { nullptr, &tandem_fx_destroy };
    std::unique_ptr<tandem_seq, decltype (&tandem_seq_destroy)> seq { nullptr, &tandem_seq_destroy };
    std::atomic<bool> loop { false };
    std::atomic<float> envelopeLevels[2] { 0.0f, 0.0f }; // filter, amp
    std::atomic<bool> playing { false };
    std::atomic<int> position { -1 };
    std::atomic<int> root { TANDEM_SEQ_DEFAULT_ROOT };
    std::atomic<double> hostTempo { 0.0 };
    std::atomic<int> steps[TANDEM_SEQ_STEPS]; // offset * 2 + on
    std::atomic<int> octave { 0 };
    std::atomic<int> triggerRequests { 0 };
    std::atomic<bool> triggerDown { false };
    std::bitset<16 * 128> keysDown; // by channel and note, audio thread only
    std::atomic<int> noteCounter { 0 };
    int handledTriggers = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TandemProcessor)
};
