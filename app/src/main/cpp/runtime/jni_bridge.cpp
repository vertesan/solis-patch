#include <jni.h>
#include "bootstrap.hpp"
#include "settings.hpp"
#include "il2cpp.hpp"
#include "features/camera/camera.hpp"
#include "features/network/endpoint_url.hpp"
#include <new>
#include <string>

#define JNI_METHOD(name) Java_com_github_vertesan_solis_1patch_SolisModule_##name
extern "C" JNIEXPORT jboolean JNICALL JNI_METHOD(nativeInitialize)(JNIEnv*, jclass) {
  try {
    return solis::bootstrap();
  } catch (...) {
    return false;
  }
}
extern "C" JNIEXPORT jstring JNICALL JNI_METHOD(nativeVersionedServiceUrl)(JNIEnv* env, jclass, jstring url) {
  const auto config = solis::settings();
  if (!url || !config->enabled || config->customServerOrigin.empty()) return nullptr;
  const char* chars = env->GetStringUTFChars(url, nullptr);
  if (!chars) return nullptr;
  jstring result = nullptr;
  try {
    const auto rewritten = solis::endpoints::replaceOrigin(chars, config->customServerOrigin);
    if (!rewritten.empty()) result = env->NewStringUTF(rewritten.c_str());
  } catch (const std::bad_alloc&) {
    // Reuse the original URL if the native copy cannot be allocated.
  }
  env->ReleaseStringUTFChars(url, chars);
  return result;
}
extern "C" JNIEXPORT void JNICALL JNI_METHOD(nativeReportServiceUrlHook)(JNIEnv*, jclass, jboolean platformFactory, jboolean installed) {
  solis::il2cpp::report(platformFactory ? "OkUrlFactory.open" : "URL.openConnection",
                        installed ? "Hook installed" : "Hook unavailable on this game build");
}
extern "C" JNIEXPORT jboolean JNICALL JNI_METHOD(nativeApplySettings)(JNIEnv* env, jclass, jstring input) {
  if (!input) return false;
  auto chars = env->GetStringUTFChars(input, nullptr);
  if (!chars) return false;
  std::string text(chars);
  env->ReleaseStringUTFChars(input, chars);
  return solis::applySettings(text);
}
extern "C" JNIEXPORT jstring JNICALL JNI_METHOD(nativeStatus)(JNIEnv* env, jclass) {
  return env->NewStringUTF(solis::il2cpp::statusJson().c_str());
}
extern "C" JNIEXPORT jlong JNICALL JNI_METHOD(nativeAwaitStatusChange)(JNIEnv*, jclass, jlong previous) {
  return solis::il2cpp::awaitStatusChange(previous);
}
extern "C" JNIEXPORT void JNICALL JNI_METHOD(nativeInput)(JNIEnv*, jclass, jfloat x, jfloat y, jfloat z, jfloat yaw, jfloat pitch) {
  solis::camera::input(x, y, z, yaw, pitch);
}
extern "C" JNIEXPORT void JNICALL JNI_METHOD(nativeAction)(JNIEnv*, jclass, jint code) {
  if (code >= solis::id(solis::CameraAction::Reset) && code <= solis::id(solis::CameraAction::ToggleFeedback))
    solis::camera::action(static_cast<solis::CameraAction>(code));
}
extern "C" JNIEXPORT jboolean JNICALL JNI_METHOD(nativeCameraActive)(JNIEnv*, jclass) {
  return solis::camera::active();
}
extern "C" JNIEXPORT jint JNICALL JNI_METHOD(nativePerformerCount)(JNIEnv*, jclass) {
  return solis::camera::performerCount();
}
