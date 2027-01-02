#pragma once

#include <oboe/Oboe.h>
#include <tandem/fx.h>
#include <tandem/seq.h>
#include <tandem/synth.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

// Runs the C core, sequencer and effects on a stereo Oboe stream. Setters may be called from any thread
// except the audio callback.
class Engine : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
public:
    // Synth parameters first, then effects, then sequencer, in one index space.
    static constexpr int kFxBase = TANDEM_PARAM_COUNT;
    static constexpr int kSeqBase = kFxBase + static_cast<int>(TANDEM_FX_PARAM_COUNT);
    static constexpr int kParamCount = kSeqBase + static_cast<int>(TANDEM_SEQ_PARAM_COUNT);

    Engine();
    ~Engine() override;

    bool start();
    void stop();

    void setParam(int param, float value);
    void noteOn(int note);
    void trigger();
    void setLoop(bool shouldLoop);
    float envelopeLevel(int envelope) const;
    void setGate(bool open); // a key or TRIG is down
    void setPlaying(bool shouldPlay);
    void setStep(int step, int offset, bool on);
    int seqPosition() const { return position.load(std::memory_order_relaxed); }
    int seqRoot() const { return root.load(std::memory_order_relaxed); }
    // Buffer size in bursts, or kAutoBuffer to let dropouts decide.
    void setBufferBursts(int bursts);
    std::string streamInfo();

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream *, void *audioData, int32_t numFrames) override;
    void onErrorAfterClose(oboe::AudioStream *, oboe::Result error) override;

private:
    static constexpr uint32_t kQueueSize = 256; // power of two
    static constexpr int kTrigger = -1;
    static constexpr int kBlock = 256;
    static constexpr int kAutoBuffer = 0;
    static constexpr int kAutoMaxBursts = 8;
    // Where dropouts cannot be counted, Auto uses this.
    static constexpr int kUncountedBursts = 4;

    bool openLocked();
    void closeLocked();
    void destroySoundLocked();
    void applyBufferLocked();
    bool countsDropoutsLocked() const;
    void applyParams();
    void push(int event);

    std::mutex streamMutex;
    std::shared_ptr<oboe::AudioStream> stream;
    tandem_synth *synth = nullptr;
    tandem_fx *fx = nullptr;
    tandem_seq *seq = nullptr;
    std::array<float, kBlock> mono{}; // synth output on its way into the effects
    bool wanted = false;
    int bufferBursts = kAutoBuffer;
    std::unique_ptr<oboe::LatencyTuner> tuner; // only where dropouts are counted
    std::atomic<bool> autoBuffer{true};

    std::array<std::atomic<float>, kParamCount> params;
    std::atomic<bool> loop{false};
    std::array<std::atomic<float>, 2> envelopes{}; // written by the audio thread
    std::atomic<bool> gate{false};
    std::atomic<bool> playing{false};
    std::array<std::atomic<int>, TANDEM_SEQ_STEPS> steps; // offset * 2 + on
    std::atomic<int> position{-1};                        // written by the audio thread
    std::atomic<int> root{TANDEM_SEQ_DEFAULT_ROOT};       // moved by keys while playing

    // Notes and triggers for the audio thread. The producers (UI and MIDI
    // threads) take turns; the audio thread reads without locking.
    std::mutex producerMutex;
    std::array<int, kQueueSize> queue{};
    std::atomic<uint32_t> queueWrite{0};
    std::atomic<uint32_t> queueRead{0};
};
