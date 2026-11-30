package com.github.vertesan.solis_patch.config

import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.config.SettingsSchema.Section
import com.github.vertesan.solis_patch.config.SettingsSchema.number
import com.github.vertesan.solis_patch.config.SettingsSchema.toggle
import org.json.JSONObject

object MotionSettings {
    private val enabled = toggle("physicsEnabled", R.string.control_physics, false, R.string.control_physics_help)
    val sections = listOf(
        Section(R.string.control_group_physics, listOf(
            enabled,
            number("damping", R.string.control_damping, 0.4, 0, 1, R.string.control_damping_help, step = 0.01),
            number("stiffness", R.string.control_stiffness, 0.0, 0, 1, R.string.control_stiffness_help, step = 0.01),
            number("spring", R.string.control_spring, 1.3, 0, 5, R.string.control_spring_help, slider = SliderStops.spaced(0.0, 3.0, 0.1)),
            number("average", R.string.control_smoothing, 0.25, 0, 1, R.string.control_smoothing_help, step = 0.05),
            toggle("armCorrection", R.string.control_arms, true),
        )),
        Section(R.string.rt_stage_skin_scale, listOf(
            toggle("scaleEnabled", R.string.control_bone_scale_enable, false),
            number("boneScale", R.string.control_bone_scale, 1.1, 0.5, 2, R.string.control_bone_scale_help,
                slider = SliderStops.spaced(0.75, 1.5, 0.05)),
        )),
        Section(R.string.motion_group_limits, listOf(
            toggle("limitEnabled", R.string.control_limits, false, R.string.control_limits_help),
            number("limitX", R.string.control_limit_x, 1.0, 0, 3, slider = SliderStops.spaced(0.0, 2.0, 0.1)),
            number("limitY", R.string.control_limit_y, 1.0, 0, 3, slider = SliderStops.spaced(0.0, 2.0, 0.1)),
            number("limitZ", R.string.control_limit_z, 1.0, 0, 3, slider = SliderStops.spaced(0.0, 2.0, 0.1)),
        )),
    )
    val controls = sections.flatMap { it.items }

    fun reset(settings: JSONObject) {
        for (control in controls) if (control != enabled) settings.put(control.key, control.initial)
    }
}
