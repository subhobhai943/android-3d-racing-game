#include <jni.h>
#include <android/asset_manager_jni.h>
#include <string>
#include "Engine.h"

using namespace RacingEngine;

static Engine* g_engine = nullptr;

extern "C" {

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeInit(
    JNIEnv* env, jobject /* this */, jobject assetManager) {
    if (g_engine == nullptr) {
        g_engine = new Engine();
    }
    AAssetManager* mgr = AAssetManager_fromJava(env, assetManager);
    g_engine->initialize(mgr);
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeResize(
    JNIEnv* /* env */, jobject /* this */, jint width, jint height) {
    if (g_engine != nullptr) {
        g_engine->resize(width, height);
    }
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeUpdate(
    JNIEnv* /* env */, jobject /* this */, jfloat deltaTime) {
    if (g_engine != nullptr) {
        g_engine->update(deltaTime);
    }
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeRender(
    JNIEnv* /* env */, jobject /* this */) {
    if (g_engine != nullptr) {
        g_engine->render();
    }
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeOnPointerDown(
    JNIEnv* /* env */, jobject /* this */, jint pointerId, jfloat x, jfloat y) {
    if (g_engine != nullptr) {
        g_engine->onPointerDown(pointerId, x, y);
    }
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeOnPointerMove(
    JNIEnv* /* env */, jobject /* this */, jint pointerId, jfloat x, jfloat y) {
    if (g_engine != nullptr) {
        g_engine->onPointerMove(pointerId, x, y);
    }
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeOnPointerUp(
    JNIEnv* /* env */, jobject /* this */, jint pointerId) {
    if (g_engine != nullptr) {
        g_engine->onPointerUp(pointerId);
    }
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeSetControls(
    JNIEnv* /* env */, jobject /* this */,
    jboolean steerLeft, jboolean steerRight, jboolean gas, jboolean brake) {
    if (g_engine != nullptr) {
        g_engine->setControls(steerLeft == JNI_TRUE, steerRight == JNI_TRUE,
                              gas == JNI_TRUE, brake == JNI_TRUE);
    }
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeStartRace(
    JNIEnv* /* env */, jobject /* this */) {
    if (g_engine != nullptr) {
        g_engine->startRace();
    }
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativePauseGame(
    JNIEnv* /* env */, jobject /* this */) {
    if (g_engine != nullptr) {
        g_engine->pauseGame();
    }
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeResumeGame(
    JNIEnv* /* env */, jobject /* this */) {
    if (g_engine != nullptr) {
        g_engine->resumeGame();
    }
}

JNIEXPORT void JNICALL
Java_com_racing_engine_RacingRenderer_nativeNextCar(
    JNIEnv* /* env */, jobject /* this */) {
    if (g_engine != nullptr) {
        g_engine->nextCar();
    }
}

JNIEXPORT jstring JNICALL
Java_com_racing_engine_RacingRenderer_nativeGetCarName(
    JNIEnv* env, jobject /* this */) {
    if (g_engine != nullptr) {
        return env->NewStringUTF(g_engine->getSelectedCarName().c_str());
    }
    return env->NewStringUTF("");
}

JNIEXPORT jfloat JNICALL
Java_com_racing_engine_RacingRenderer_nativeGetSpeed(
    JNIEnv* /* env */, jobject /* this */) {
    return (g_engine != nullptr) ? g_engine->getSpeed() : 0.0f;
}

JNIEXPORT jint JNICALL
Java_com_racing_engine_RacingRenderer_nativeGetLap(
    JNIEnv* /* env */, jobject /* this */) {
    return (g_engine != nullptr) ? g_engine->getCurrentLap() : 0;
}

JNIEXPORT jint JNICALL
Java_com_racing_engine_RacingRenderer_nativeGetTotalLaps(
    JNIEnv* /* env */, jobject /* this */) {
    return (g_engine != nullptr) ? g_engine->getTotalLaps() : 3;
}

JNIEXPORT jfloat JNICALL
Java_com_racing_engine_RacingRenderer_nativeGetRaceTime(
    JNIEnv* /* env */, jobject /* this */) {
    return (g_engine != nullptr) ? g_engine->getRaceTime() : 0.0f;
}

JNIEXPORT jboolean JNICALL
Java_com_racing_engine_RacingRenderer_nativeIsFinished(
    JNIEnv* /* env */, jobject /* this */) {
    return (g_engine != nullptr && g_engine->isRaceFinished()) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL
Java_com_racing_engine_RacingRenderer_nativeGetGameState(
    JNIEnv* /* env */, jobject /* this */) {
    return (g_engine != nullptr) ? static_cast<jint>(g_engine->getGameState()) : 0;
}

} // extern "C"
