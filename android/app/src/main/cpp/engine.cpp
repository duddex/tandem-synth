#include "engine.h"

#include <algorithm>
#include <sstream>

Engine::Engine() {
    for (int i = 0; i < TANDEM_PARAM_COUNT; ++i)
        params[i].store(tandem_get_param_info(i)->default_value);
    for (int i = 0; i < TANDEM_FX_PARAM_COUNT; ++i)
        params[kFxBase + i].store(tandem_fx_get_param_info(i)->default_value);
    for (int i = 0; i < TANDEM_SEQ_PARAM_COUNT; ++i)
        params[kSeqBase + i].store(tandem_seq_get_param_info(i)->default_value);
    for (auto &step : steps)
        step.store(1);
}

Engine::~Engine() { stop(); }

bool Engine::start() {
    std::lock_guard<std::mutex> lock(streamMutex);
    wanted = true;
    return stream != nullptr || openLocked();
}

void Engine::stop() {
    std::lock_guard<std::mutex> lock(streamMutex);
    wanted = false;
    closeLocked();
}

bool Engine::openLocked() {
    oboe::AudioStreamBuilder builder;
    builder.setDirection(oboe::Direction::Output)
        ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
        ->setSharingMode(oboe::SharingMode::Exclusive)
        ->setUsage(oboe::Usage::Game)
        ->setContentType(oboe::ContentType::Music)
        ->setFormat(oboe::AudioFormat::Float)
        ->setFormatConversionAllowed(true)
        ->setChannelCount(oboe::ChannelCount::Stereo)
        ->setChannelConversionAllowed(true)
        ->setDataCallback(this)
        ->setErrorCallback(this);
    // OpenSL ES takes its buffer size only when the stream opens.
    if (!oboe::AudioStreamBuilder::isAAudioRecommended()) {
        const int bursts = bufferBursts == kAutoBuffer ? kUncountedBursts : bufferBursts;
        builder.setBufferCapacityInFrames(oboe::DefaultStreamValues::FramesPerBurst * bursts);
    }

    if (builder.openStream(stream) != oboe::Result::OK) {
        stream.reset();
        return false;
    }

    synth = tandem_create(stream->getSampleRate(), 0);
    fx = tandem_fx_create(stream->getSampleRate());
    seq = tandem_seq_create(stream->getSampleRate());
    if (synth == nullptr || fx == nullptr || seq == nullptr) {
        closeLocked();
        return false;
    }
    tandem_seq_set_root(seq, root.load());
    applyParams();
    tandem_reset(synth);
    tandem_fx_reset(fx);
    queueRead.store(queueWrite.load()); // drop notes that arrived while stopped

    if (countsDropoutsLocked())
        tuner = std::make_unique<oboe::LatencyTuner>(*stream, stream->getFramesPerBurst() * kAutoMaxBursts);
    applyBufferLocked();
    if (stream->requestStart() != oboe::Result::OK) {
        closeLocked();
        return false;
    }
    return true;
}

void Engine::closeLocked() {
    if (stream != nullptr) {
        stream->stop();
        stream->close(); // no callbacks run after this returns
        tuner.reset();   // refers to the stream
        stream.reset();
    }
    destroySoundLocked();
}

void Engine::destroySoundLocked() {
    tandem_destroy(synth);
    synth = nullptr;
    tandem_fx_destroy(fx);
    fx = nullptr;
    tandem_seq_destroy(seq);
    seq = nullptr;
    position.store(-1);
    for (auto &level : envelopes)
        level.store(0.0f);
}

void Engine::applyParams() {
    for (int i = 0; i < TANDEM_PARAM_COUNT; ++i)
        tandem_set_param(synth, i, params[i].load(std::memory_order_relaxed));
    for (int i = 0; i < TANDEM_FX_PARAM_COUNT; ++i)
        tandem_fx_set_param(fx, i, params[kFxBase + i].load(std::memory_order_relaxed));
    for (int i = 0; i < TANDEM_SEQ_PARAM_COUNT; ++i)
        tandem_seq_set_param(seq, i, params[kSeqBase + i].load(std::memory_order_relaxed));
    tandem_fx_set_tempo(fx, params[kSeqBase + TANDEM_SEQ_TEMPO].load(std::memory_order_relaxed));
    for (int i = 0; i < TANDEM_SEQ_STEPS; ++i) {
        const int step = steps[i].load(std::memory_order_relaxed);
        tandem_seq_set_step(seq, i, step >> 1, step & 1);
    }
}

// Headphones plugged or unplugged: reopen on the new device.
void Engine::onErrorAfterClose(oboe::AudioStream *closed, oboe::Result error) {
    std::lock_guard<std::mutex> lock(streamMutex);
    if (error != oboe::Result::ErrorDisconnected || stream.get() != closed)
        return;
    tuner.reset();
    stream.reset();
    destroySoundLocked();
    if (wanted)
        openLocked();
}

oboe::DataCallbackResult Engine::onAudioReady(oboe::AudioStream *, void *audioData, int32_t numFrames) {
    applyParams();
    tandem_set_loop(synth, loop.load(std::memory_order_relaxed));
    const bool running = playing.load(std::memory_order_relaxed);
    tandem_seq_set_playing(seq, running);
    // While the sequencer runs, keys move its root and do not hold notes.
    tandem_set_gate(synth, !running && gate.load(std::memory_order_relaxed));

    uint32_t read = queueRead.load(std::memory_order_relaxed);
    const uint32_t write = queueWrite.load(std::memory_order_acquire);
    for (; read != write; ++read) {
        const int event = queue[read % kQueueSize];
        if (event == kTrigger)
            tandem_trigger(synth);
        else
            tandem_seq_key(seq, synth, event); // moves the root while playing
    }
    queueRead.store(read, std::memory_order_release);

    auto *out = static_cast<float *>(audioData); // interleaved stereo
    for (int done = 0; done < numFrames; done += kBlock) {
        const int frames = std::min(kBlock, static_cast<int>(numFrames) - done);
        tandem_seq_render(seq, synth, mono.data(), frames);
        tandem_fx_process(fx, mono.data(), out + 2 * done, frames);
    }
    if (tuner != nullptr && autoBuffer.load(std::memory_order_relaxed))
        tuner->tune(); // one burst more after each dropout
    position.store(tandem_seq_position(seq), std::memory_order_relaxed);
    for (int i = 0; i < 2; ++i)
        envelopes[i].store(tandem_envelope_level(synth, i), std::memory_order_relaxed);
    root.store(tandem_seq_get_root(seq), std::memory_order_relaxed);
    return oboe::DataCallbackResult::Continue;
}

void Engine::push(int event) {
    std::lock_guard<std::mutex> lock(producerMutex);
    const uint32_t write = queueWrite.load(std::memory_order_relaxed);
    if (write - queueRead.load(std::memory_order_acquire) >= kQueueSize)
        return; // full: the audio thread is not running
    queue[write % kQueueSize] = event;
    queueWrite.store(write + 1, std::memory_order_release);
}

void Engine::setParam(int param, float value) {
    if (param >= 0 && param < kParamCount)
        params[param].store(value, std::memory_order_relaxed);
}

void Engine::noteOn(int note) {
    if (note >= 0 && note <= 127)
        push(note);
}

void Engine::trigger() { push(kTrigger); }

void Engine::setLoop(bool shouldLoop) { loop.store(shouldLoop); }

float Engine::envelopeLevel(int envelope) const {
    return envelope == 0 || envelope == 1 ? envelopes[envelope].load(std::memory_order_relaxed) : 0.0f;
}

void Engine::setGate(bool open) { gate.store(open); }

void Engine::setPlaying(bool shouldPlay) { playing.store(shouldPlay); }

void Engine::setStep(int step, int offset, bool on) {
    if (step >= 0 && step < TANDEM_SEQ_STEPS)
        steps[step].store(offset * 2 + (on ? 1 : 0), std::memory_order_relaxed);
}

bool Engine::countsDropoutsLocked() const {
    // OpenSL ES answers the query, but its count never moves.
    return stream->getAudioApi() == oboe::AudioApi::AAudio && stream->isXRunCountSupported();
}

void Engine::applyBufferLocked() {
    const bool automatic = bufferBursts == kAutoBuffer;
    autoBuffer.store(automatic);
    int bursts = bufferBursts;
    if (automatic)
        bursts = tuner != nullptr ? 2 : kUncountedBursts;
    stream->setBufferSizeInFrames(stream->getFramesPerBurst() * bursts);
    if (automatic && tuner != nullptr)
        tuner->requestReset();
}

void Engine::setBufferBursts(int bursts) {
    std::lock_guard<std::mutex> lock(streamMutex);
    bufferBursts = bursts < 0 ? kAutoBuffer : (bursts > 16 ? 16 : bursts);
    if (stream == nullptr)
        return;
    if (stream->getAudioApi() == oboe::AudioApi::OpenSLES) {
        closeLocked();
        openLocked();
    } else {
        applyBufferLocked();
    }
}

std::string Engine::streamInfo() {
    std::lock_guard<std::mutex> lock(streamMutex);
    if (stream == nullptr)
        return "Audio is not running";
    std::ostringstream info;
    info << oboe::convertToText(stream->getAudioApi()) << ", " << stream->getSampleRate() << " Hz, buffer "
         << stream->getBufferSizeInFrames() << " frames ("
         << (stream->getBufferSizeInFrames() * 1000 + stream->getSampleRate() / 2) / stream->getSampleRate() << " ms)";
    const auto underruns = stream->getXRunCount();
    if (countsDropoutsLocked() && underruns)
        info << "\nDropouts: " << underruns.value();
    else
        info << "\nDropouts: not counted on this system";
    return info.str();
}
