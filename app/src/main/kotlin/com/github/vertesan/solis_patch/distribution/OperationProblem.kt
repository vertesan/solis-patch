package com.github.vertesan.solis_patch.distribution

import java.io.IOException

/** Operation failures cross worker/UI boundaries as data so they can be rendered in the current language. */
enum class Problem {
    FILE_SIZE, UNSAFE_PATH, STORAGE, INVALID_APK, MISSING_INPUT, TOO_MANY_FILES,
    INVALID_OPTIONS, MANAGER_REQUIRED, INPUT_FORMAT, WRONG_GAME, VERSION_MISMATCH,
    DUPLICATE_SPLIT, SPLIT_FACTORY, BASE_COUNT, MISSING_ARM64, PATCH_VALIDATION,
    PATCH_FAILED, NO_OUTPUT, DOCUMENT, INSTALL_PERMISSION, SIGNING_IDENTITY, SIGNING_FAILED,
    UNSUPPORTED_SPLIT
}

class OperationException(val problem: Problem, val detail: String = "", cause: Throwable? = null) :
    IOException(if (detail.isEmpty()) problem.name else "${problem.name}: $detail", cause)
