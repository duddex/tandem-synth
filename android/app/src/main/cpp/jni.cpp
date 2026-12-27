#include "engine.h"

#include <jni.h>

namespace {
Engine &engine() {
    static Engine instance;
    return instance;
}

// Synth and effect parameters share one index space: the effects follow the synth.
const tandem_param_info *info(int p) {
    return p < TANDEM_PARAM_COUNT ? tandem_get_param_info(p) : tandem_fx_get_param_info(p - TANDEM_PARAM_COUNT);
}
} // namespace

#define JNI(type, name) extern "C" JNIEXPORT type JNICALL Java_org_tandemsynth_app_NativeSynth_##name

JNI(jboolean, start)(JNIEnv *, jobject) { return engine().start(); }
JNI(void, stop)(JNIEnv *, jobject) { engine().stop(); }
JNI(void, setParam)(JNIEnv *, jobject, jint p, jfloat v) { engine().setParam(p, v); }
JNI(void, noteOn)(JNIEnv *, jobject, jint note) { engine().noteOn(note); }
JNI(void, trigger)(JNIEnv *, jobject) { engine().trigger(); }
JNI(void, setHold)(JNIEnv *, jobject, jboolean hold) { engine().setHold(hold); }
JNI(void, setBufferBursts)(JNIEnv *, jobject, jint bursts) { engine().setBufferBursts(bursts); }
JNI(jstring, streamInfo)(JNIEnv *env, jobject) { return env->NewStringUTF(engine().streamInfo().c_str()); }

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
    return p < TANDEM_PARAM_COUNT ? tandem_param_to_normalised(p, v)
                                  : tandem_fx_param_to_normalised(p - TANDEM_PARAM_COUNT, v);
}
JNI(jfloat, fromNormalised)(JNIEnv *, jobject, jint p, jfloat n) {
    return p < TANDEM_PARAM_COUNT ? tandem_param_from_normalised(p, n)
                                  : tandem_fx_param_from_normalised(p - TANDEM_PARAM_COUNT, n);
}
JNI(jstring, format)(JNIEnv *env, jobject, jint p, jfloat v) {
    char text[32];
    if (p < TANDEM_PARAM_COUNT)
        tandem_param_format(p, v, text, sizeof text);
    else
        tandem_fx_param_format(p - TANDEM_PARAM_COUNT, v, text, sizeof text);
    return env->NewStringUTF(text);
}
