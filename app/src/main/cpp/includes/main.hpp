#pragma once

#include <android/log.h>

// Target process, Vector scope and logcat tag are configured in gradle.properties.
// CMake supplies SOLIS_LOG_TAG from module.logTag.

#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, SOLIS_LOG_TAG, __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, SOLIS_LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, SOLIS_LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, SOLIS_LOG_TAG, __VA_ARGS__)
