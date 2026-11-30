#include <jni.h>
extern "C"
JNIEXPORT jstring JNICALL
Java_com_jbk_lmm_NativeBridge_status(JNIEnv* env, jobject /* instance */) {
    return env->NewStringUTF("JNI bridge loaded. llama.cpp inference backend is not linked yet.");
}
