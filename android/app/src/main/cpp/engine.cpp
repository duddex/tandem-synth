#include "engine.h"

#include <sstream>

Engine::Engine() {
    for (int i = 0; i < TANDEM_PARAM_COUNT; ++i)
        params[i].store(tandem_get_param_info(i)->default_value);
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
        ->setChannelCount(oboe::ChannelCount::Mono)
        ->setChannelConversionAllowed(true)
        ->setDataCallback(this)
        ->setErrorCallback(this);

    if (builder.openStream(stream) != oboe::Result::OK) {
        stream.reset();
        return false;
    }

    synth = tandem_create(stream->getSampleRate(), 0);
    if (synth == nullptr) {
        closeLocked();
        return false;
    }
    for (int i = 0; i < TANDEM_PARAM_COUNT; ++i)
        tandem_set_param(synth, i, params[i].load());
    tandem_reset(synth);
    queueRead.store(queueWrite.load()); // drop notes that arrived while stopped

    stream->setBufferSizeInFrames(stream->getFramesPerBurst() * bufferBursts);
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
        stream.reset();
    }
    tandem_destroy(synth);
    synth = nullptr;
}

// Headphones plugged or unplugged: reopen on the new device.
void Engine::onErrorAfterClose(oboe::AudioStream *closed, oboe::Result error) {
    std::lock_guard<std::mutex> lock(streamMutex);
    if (error != oboe::Result::ErrorDisconnected || stream.get() != closed)
        return;
    stream.reset();
    tandem_destroy(synth);
    synth = nullptr;
    if (wanted)
        openLocked();
}

oboe::DataCallbackResult Engine::onAudioReady(oboe::AudioStream *, void *audioData, int32_t numFrames) {
    for (int i = 0; i < TANDEM_PARAM_COUNT; ++i)
        tandem_set_param(synth, i, params[i].load(std::memory_order_relaxed));
    tandem_set_hold(synth, hold.load(std::memory_order_relaxed));

    uint32_t read = queueRead.load(std::memory_order_relaxed);
    const uint32_t write = queueWrite.load(std::memory_order_acquire);
    for (; read != write; ++read) {
        const int event = queue[read % kQueueSize];
        if (event == kTrigger)
            tandem_trigger(synth);
        else
            tandem_note_on(synth, event);
    }
    queueRead.store(read, std::memory_order_release);

    tandem_process(synth, static_cast<float *>(audioData), numFrames);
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
    if (param >= 0 && param < TANDEM_PARAM_COUNT)
        params[param].store(value, std::memory_order_relaxed);
}

void Engine::noteOn(int note) {
    if (note >= 0 && note <= 127)
        push(note);
}

void Engine::trigger() { push(kTrigger); }

void Engine::setHold(bool shouldHold) { hold.store(shouldHold); }

void Engine::setBufferBursts(int bursts) {
    std::lock_guard<std::mutex> lock(streamMutex);
    bufferBursts = bursts < 1 ? 1 : (bursts > 16 ? 16 : bursts);
    if (stream != nullptr)
        stream->setBufferSizeInFrames(stream->getFramesPerBurst() * bufferBursts);
}

std::string Engine::streamInfo() {
    std::lock_guard<std::mutex> lock(streamMutex);
    if (stream == nullptr)
        return "Audio is not running";
    std::ostringstream info;
    info << oboe::convertToText(stream->getAudioApi()) << ", " << stream->getSampleRate() << " Hz, buffer "
         << stream->getBufferSizeInFrames() << " frames";
    const auto underruns = stream->getXRunCount();
    if (underruns)
        info << ", dropouts " << underruns.value();
    return info.str();
}
