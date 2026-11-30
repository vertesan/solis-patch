package com.github.vertesan.solis_patch.ui

import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.distribution.OperationException
import com.github.vertesan.solis_patch.distribution.Problem
import com.github.vertesan.solis_patch.distribution.WorkStage

internal fun OperationException.userMessage(): OpText {
    val message = when (problem) {
        Problem.FILE_SIZE -> R.string.op_error_file_size
        Problem.UNSAFE_PATH -> R.string.op_error_unsafe_path
        Problem.STORAGE -> R.string.op_error_storage
        Problem.INVALID_APK -> R.string.op_error_invalid_apk
        Problem.MISSING_INPUT -> R.string.op_error_missing_input
        Problem.TOO_MANY_FILES -> R.string.op_error_too_many_files
        Problem.INVALID_OPTIONS -> R.string.op_error_invalid_options
        Problem.MANAGER_REQUIRED -> R.string.op_error_manager_required
        Problem.INPUT_FORMAT -> R.string.op_error_input_format
        Problem.WRONG_GAME -> R.string.op_error_wrong_game
        Problem.VERSION_MISMATCH -> R.string.op_error_version_mismatch
        Problem.DUPLICATE_SPLIT -> R.string.op_error_duplicate_split
        Problem.SPLIT_FACTORY -> R.string.op_error_split_factory
        Problem.UNSUPPORTED_SPLIT -> R.string.op_error_export_split
        Problem.BASE_COUNT -> R.string.op_error_base_count
        Problem.MISSING_ARM64 -> R.string.op_error_missing_arm64
        Problem.PATCH_VALIDATION -> R.string.op_error_patch_validation
        Problem.PATCH_FAILED -> R.string.op_error_patch_failed
        Problem.NO_OUTPUT -> R.string.op_error_no_output
        Problem.DOCUMENT -> R.string.op_error_document
        Problem.INSTALL_PERMISSION -> R.string.op_error_install_permission
        Problem.SIGNING_IDENTITY -> R.string.op_error_signing_identity
        Problem.SIGNING_FAILED -> R.string.op_error_signing_failed
    }
    return OpText(message)
}

internal fun WorkStage.label(): Int = when (this) {
    WorkStage.READ_MANIFEST -> R.string.op_stage_read_manifest
    WorkStage.INSTALL -> R.string.op_stage_install
    WorkStage.COPY -> R.string.op_stage_copy
    WorkStage.EXTRACT -> R.string.op_stage_extract
    WorkStage.SIGN -> R.string.op_stage_sign
    WorkStage.FINISH -> R.string.op_stage_finish
    WorkStage.EXPORT -> R.string.op_stage_export
    WorkStage.PATCH -> R.string.op_stage_patch
}
