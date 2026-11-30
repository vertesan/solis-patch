package com.github.vertesan.solis_patch.config

import androidx.annotation.StringRes
import com.github.vertesan.solis_patch.R

// IDs are part of the saved settings and JNI contracts. Display order follows ID.
enum class CameraMode(val id: Int, val profileKey: String, @StringRes val labelRes: Int, val defaultFov: Int) {
    FREE(0, "free", R.string.control_mode_free, 60),
    FOLLOW(1, "follow", R.string.control_mode_follow, 10),
    FIRST_PERSON(2, "firstPerson", R.string.control_mode_first, 80);

    companion object {
        fun fromId(id: Int) = entries.first { it.id == id }
    }
}

enum class Orientation(val id: Int, @StringRes val labelRes: Int) {
    ORIGINAL(0, R.string.control_orientation_original), PORTRAIT(1, R.string.control_orientation_portrait), LANDSCAPE(2, R.string.control_orientation_landscape);

    companion object {
        fun fromId(id: Int) = entries.first { it.id == id }
    }
}

object OrbitDistance {
    const val PORTRAIT = 2.4f
    const val LANDSCAPE = 10f
    // Flat settings written before profiles included 2.8 even when the user never edited distance.
    const val LEGACY_FLAT_DEFAULT = 2.8f
}

enum class CameraAction(val id: Int) {
    RESET(0),
    CYCLE_MODE(1),
    NEXT_PERFORMER(2),
    PREVIOUS_PERFORMER(3),
    NEXT_BONE(4),
    PREVIOUS_BONE(5),
    TOGGLE_SUBMODE(6),
    INCREASE_FOV(7),
    DECREASE_FOV(8),
    TOGGLE_CAMERA(9),
    INCREASE_MOVE_SPEED(10),
    DECREASE_MOVE_SPEED(11),
    INCREASE_LOOK_SPEED(12),
    DECREASE_LOOK_SPEED(13),
    RESET_SENSITIVITY(14),
    TOGGLE_FEEDBACK(15)
}

enum class FollowBone(val id: Int, @StringRes val labelRes: Int) {
    HIPS(0, R.string.control_bone_hips),
    LEFT_UPPER_LEG(1, R.string.control_bone_left_upper_leg),
    RIGHT_UPPER_LEG(2, R.string.control_bone_right_upper_leg),
    LEFT_LOWER_LEG(3, R.string.control_bone_left_lower_leg),
    RIGHT_LOWER_LEG(4, R.string.control_bone_right_lower_leg),
    LEFT_FOOT(5, R.string.control_bone_left_foot),
    RIGHT_FOOT(6, R.string.control_bone_right_foot),
    SPINE(7, R.string.control_bone_spine),
    CHEST(8, R.string.control_bone_chest),
    NECK(9, R.string.control_bone_neck),
    HEAD(10, R.string.control_bone_head)
}

enum class ReflectionQuality(val id: Int, @StringRes val labelRes: Int) {
    QUARTER(0, R.string.control_quality_quarter), THIRD(1, R.string.control_quality_third), HALF(2, R.string.control_quality_half), FULL(3, R.string.control_quality_full)
}

enum class LodQuality(val id: Int) {
    QUARTER_BIAS(0), HALF_BIAS(1), NORMAL_BIAS(2), ONE_AND_HALF_BIAS(3), DOUBLE_BIAS(4), TRIPLE_BIAS(5)
}

enum class GraphicsPreset(@StringRes val labelRes: Int, val scale: Double, val unityQualityIndex: Int, val maxPixels: Int,
                         val reflection: ReflectionQuality, val lod: LodQuality) {
    BALANCED(R.string.control_preset_balanced, 0.77, 2, 2400, ReflectionQuality.HALF, LodQuality.NORMAL_BIAS),
    HIGH(R.string.control_preset_high, 1.0, 4, 3384, ReflectionQuality.FULL, LodQuality.DOUBLE_BIAS),
    SUPERSAMPLING(R.string.control_preset_super, 1.5, 5, 4096, ReflectionQuality.FULL, LodQuality.TRIPLE_BIAS)
}
