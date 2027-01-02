#include "engine.h"

#include <jni.h>

namespace {
Engine &engine() {
    static Engine instance;
    return instance;
}

// Synth, effect and sequencer parameters share one index space. `p` becomes the
// index within the returned part.
enum class Part { Synth, Fx, Seq };
Part locate(int &p) {
    if (p >= Engine::kSeqBase) {
        p -= Engine::kSeqBase;
        return Part::Seq;
    }
    if (p >= Engine::kFxBase) {
        p -= Engine::kFxBase;
        return Part::Fx;
    }
    return Part::Synth;
}

const tandem_param_info *info(int p) {
    switch (locate(p)) {
    case Part::Seq: return tandem_seq_get_param_info(p);
    case Part::Fx: return tandem_fx_get_param_info(p);
    default: return tandem_get_param_info(p);
    }
}
} // namespace

#define JNI(type, name) extern "C" JNIEXPORT type JNICALL Java_com_duddex_tandemsynth_NativeSynth_##name

JNI(jboolean, start)(JNIEnv *, jobject) { return engine().start(); }
JNI(void, stop)(JNIEnv *, jobject) { engine().stop(); }
JNI(void, setParam)(JNIEnv *, jobject, jint p, jfloat v) { engine().setParam(p, v); }
JNI(void, noteOn)(JNIEnv *, jobject, jint note) { engine().noteOn(note); }
JNI(void, trigger)(JNIEnv *, jobject) { engine().trigger(); }
JNI(void, setLoop)(JNIEnv *, jobject, jboolean loop) { engine().setLoop(loop); }
JNI(jfloat, envelopeLevel)(JNIEnv *, jobject, jint e) { return engine().envelopeLevel(e); }
JNI(void, setGate)(JNIEnv *, jobject, jboolean open) { engine().setGate(open); }
JNI(void, setPlaying)(JNIEnv *, jobject, jboolean playing) { engine().setPlaying(playing); }
JNI(void, setStep)(JNIEnv *, jobject, jint step, jint offset, jboolean on) { engine().setStep(step, offset, on); }
JNI(jint, seqPosition)(JNIEnv *, jobject) { return engine().seqPosition(); }
JNI(jint, seqRoot)(JNIEnv *, jobject) { return engine().seqRoot(); }
JNI(void, setBufferBursts)(JNIEnv *, jobject, jint bursts) { engine().setBufferBursts(bursts); }
JNI(jstring, streamInfo)(JNIEnv *env, jobject) { return env->NewStringUTF(engine().streamInfo().c_str()); }

JNI(jfloat, quantize)(JNIEnv *, jobject, jint scale, jfloat hz) { return tandem_quantize(scale, hz, 0); }

// MIDI control changes, by the core's table.
JNI(jint, ccParam)(JNIEnv *, jobject, jint controller) { return tandem_cc_param(controller); }
JNI(jfloat, ccValue)(JNIEnv *, jobject, jint p, jint setting) { return tandem_cc_value(p, setting); }

// The parameter tables of the C code.
JNI(jint, paramCount)(JNIEnv *, jobject) { return Engine::kParamCount; }
JNI(jstring, paramId)(JNIEnv *env, jobject, jint p) {
    const tandem_param_info *i = info(p);
    return env->NewStringUTF(i ? i->id : "");
}
JNI(jstring, paramName)(JNIEnv *env, jobject, jint p) {
    const tandem_param_info *i = info(p);
    return env->NewStringUTF(i ? i->name : "");
}
JNI(jfloat, paramDefault)(JNIEnv *, jobject, jint p) {
    const tandem_param_info *i = info(p);
    return i ? i->default_value : 0.0f;
}
JNI(jfloat, toNormalised)(JNIEnv *, jobject, jint p, jfloat v) {
    int i = p;
    switch (locate(i)) {
    case Part::Seq: return tandem_seq_param_to_normalised(i, v);
    case Part::Fx: return tandem_fx_param_to_normalised(i, v);
    default: return tandem_param_to_normalised(i, v);
    }
}
JNI(jfloat, fromNormalised)(JNIEnv *, jobject, jint p, jfloat n) {
    int i = p;
    switch (locate(i)) {
    case Part::Seq: return tandem_seq_param_from_normalised(i, n);
    case Part::Fx: return tandem_fx_param_from_normalised(i, n);
    default: return tandem_param_from_normalised(i, n);
    }
}
JNI(jstring, format)(JNIEnv *env, jobject, jint p, jfloat v) {
    char text[32];
    int i = p;
    switch (locate(i)) {
    case Part::Seq: tandem_seq_param_format(i, v, text, sizeof text); break;
    case Part::Fx: tandem_fx_param_format(i, v, text, sizeof text); break;
    default: tandem_param_format(i, v, text, sizeof text); break;
    }
    return env->NewStringUTF(text);
}
