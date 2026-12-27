#include "engine.h"

#include <jni.h>

namespace {
Engine &engine() {
    static Engine instance;
    return instance;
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

// The parameter table of the core.
JNI(jint, paramCount)(JNIEnv *, jobject) { return TANDEM_PARAM_COUNT; }
JNI(jstring, paramId)(JNIEnv *env, jobject, jint p) {
    const tandem_param_info *info = tandem_get_param_info(p);
    return env->NewStringUTF(info ? info->id : "");
}
JNI(jstring, paramName)(JNIEnv *env, jobject, jint p) {
    const tandem_param_info *info = tandem_get_param_info(p);
    return env->NewStringUTF(info ? info->name : "");
}
JNI(jfloat, paramDefault)(JNIEnv *, jobject, jint p) {
    const tandem_param_info *info = tandem_get_param_info(p);
    return info ? info->default_value : 0.0f;
}
JNI(jfloat, toNormalised)(JNIEnv *, jobject, jint p, jfloat v) { return tandem_param_to_normalised(p, v); }
JNI(jfloat, fromNormalised)(JNIEnv *, jobject, jint p, jfloat n) { return tandem_param_from_normalised(p, n); }
JNI(jstring, format)(JNIEnv *env, jobject, jint p, jfloat v) {
    char text[32];
    tandem_param_format(p, v, text, sizeof text);
    return env->NewStringUTF(text);
}
