#pragma once

#include <oboe/Oboe.h>
#include <tandem/fx.h>
#include <tandem/synth.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

// Runs the C core and effects on a stereo Oboe stream. Setters may be called from any thread
// except the audio callback.
class Engine : public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
public:
    // Synth parameters first, then the effects, in one index space.
    static constexpr int kParamCount = static_cast<int>(TANDEM_PARAM_COUNT) + static_cast<int>(TANDEM_FX_PARAM_COUNT);

    Engine();
    ~Engine() override;

    bool start();
    void stop();

    void setParam(int param, float value);
    void noteOn(int note);
    void trigger();
    void setHold(bool shouldHold);
    void setBufferBursts(int bursts);
    std::string streamInfo();

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream *, void *audioData, int32_t numFrames) override;
    void onErrorAfterClose(oboe::AudioStream *, oboe::Result error) override;

private:
    static constexpr uint32_t kQueueSize = 256; // power of two
    static constexpr int kTrigger = -1;
    static constexpr int kBlock = 256;

    bool openLocked();
    void closeLocked();
    void destroySoundLocked();
    void applyParams();
    void push(int event);

    std::mutex streamMutex;
    std::shared_ptr<oboe::AudioStream> stream;
    tandem_synth *synth = nullptr;
    tandem_fx *fx = nullptr;
    std::array<float, kBlock> mono{}; // synth output on its way into the effects
    bool wanted = false;
    int bufferBursts = 2;

    std::array<std::atomic<float>, kParamCount> params;
    std::atomic<bool> hold{false};

    // Notes and triggers for the audio thread. The producers (UI and MIDI
    // threads) take turns; the audio thread reads without locking.
    std::mutex producerMutex;
    std::array<int, kQueueSize> queue{};
    std::atomic<uint32_t> queueWrite{0};
    std::atomic<uint32_t> queueRead{0};
};
