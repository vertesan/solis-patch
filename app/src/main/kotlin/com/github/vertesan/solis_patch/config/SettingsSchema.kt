package com.github.vertesan.solis_patch.config

import androidx.annotation.StringRes
import com.github.vertesan.solis_patch.R
import org.json.JSONObject

object SettingsSchema {
    data class Setting(
        val key: String,
        @StringRes val title: Int,
        val initial: Any,
        val min: Double,
        val max: Double,
        @StringRes val detail: Int? = null,
        val choices: List<Int>? = null,
        val slider: SliderStops? = null,
    )

    data class Section(@StringRes val title: Int, val items: List<Setting>)

    internal fun toggle(key: String, @StringRes title: Int, value: Boolean, @StringRes detail: Int? = null) =
        Setting(key, title, value, 0.0, 1.0, detail)

    internal fun number(key: String, @StringRes title: Int, value: Number, min: Number, max: Number,
                       @StringRes detail: Int? = null, step: Double = 1.0,
                       slider: SliderStops = SliderStops.spaced(min.toDouble(), max.toDouble(), step)) =
        Setting(key, title, value, min.toDouble(), max.toDouble(), detail, slider = slider)

    private fun choice(key: String, @StringRes title: Int, value: Int, labels: List<Int>, @StringRes detail: Int? = null) =
        Setting(key, title, value, 0.0, labels.lastIndex.toDouble(), detail, labels)

    val GENERAL = listOf(
        toggle("enabled", R.string.control_enable, true, R.string.control_enable_help),
        toggle("lazyInit", R.string.control_lazy, true, R.string.control_lazy_help),
        toggle("showProgress", R.string.control_startup, true, R.string.control_startup_help),
    )

    val cameraSetup = listOf(
        toggle("cameraEnabled", R.string.control_camera_enable, false, R.string.control_camera_enable_help),
        choice("cameraMode", R.string.control_mode, CameraMode.FREE.id, CameraMode.entries.sortedBy { it.id }.map { it.labelRes }),
    )

    private val cameraGroups = listOf(
        Section(R.string.control_group_framing, listOf(
            number("cameraFov", R.string.control_fov, CameraMode.FREE.defaultFov.toFloat(), 10, 120, R.string.control_fov_help),
            number("targetIndex", R.string.control_performer, 0, 0, 9, R.string.control_performer_help),
            choice("targetBone", R.string.control_bone, FollowBone.HEAD.id, FollowBone.entries.sortedBy { it.id }.map { it.labelRes }),
            toggle("disableDof", R.string.control_dof, true, R.string.control_dof_help),
        )),
        Section(R.string.control_group_orbit, listOf(
            number("orbitAzimuth", R.string.control_azimuth, 0, -180, 180, R.string.control_azimuth_help),
            number("orbitElevation", R.string.control_elevation, 0, -85, 85, R.string.control_elevation_help),
            number("followDistance", R.string.control_distance, OrbitDistance.PORTRAIT, 0.05, 20, R.string.control_distance_help, step = 0.1),
            number("followHeight", R.string.control_height, 0f, -10, 10, R.string.control_height_help, step = 0.1),
            toggle("smoothFollow", R.string.control_smooth_follow, false, R.string.control_smooth_follow_help),
        )),
        Section(R.string.control_group_offsets, listOf(
            number("followOffsetX", R.string.control_offset_x, 0f, -5, 5, R.string.control_offset_x_help, step = 0.01),
            number("followOffsetY", R.string.control_offset_y, 0f, -5, 5, R.string.control_offset_y_help, step = 0.01),
            number("followOffsetZ", R.string.control_offset_z, 0f, -5, 5, R.string.control_offset_z_help, step = 0.01),
            toggle("firstPersonRoll", R.string.control_head_roll, false, R.string.control_head_roll_help),
            toggle("hideHead", R.string.control_hide_head, true, R.string.control_hide_head_help),
        )),
        Section(R.string.control_group_movement, listOf(
            number("moveSpeed", R.string.control_move_speed, 2f, 0.05, 20, R.string.control_move_speed_help, step = 0.1),
            number("lookSpeed", R.string.control_look_speed, 60f, 1, 360, R.string.control_look_speed_help),
        )),
    )
    val CAMERA = cameraSetup + cameraGroups.flatMap { it.items }
    val dressingRoom = listOf(
        toggle("dressingRoomWideOrbit", R.string.control_dressing_orbit, false),
        toggle("dressingRoomDisableDof", R.string.control_dof, false),
    )

    val graphicsSections = listOf(
        Section(R.string.control_group_display, listOf(
            choice("orientation", R.string.control_orientation, Orientation.ORIGINAL.id, Orientation.entries.sortedBy { it.id }.map { it.labelRes }, R.string.control_orientation_help),
            number("fps", R.string.control_fps, 0, 0, 240, R.string.control_fps_help,
                slider = SliderStops.choices(0, 24, 30, 45, 60, 72, 90, 120, 144, 165, 240)),
        )),
        Section(R.string.control_group_render, listOf(
            toggle("graphicsEnabled", R.string.control_graphics_enable, false, R.string.control_graphics_enable_help),
            number("qualityLevel", R.string.control_quality, 3, 0, 5, R.string.control_quality_help),
            number("renderScale", R.string.control_scale, 1f, 0.25f, 2, R.string.control_scale_help,
                slider = SliderStops.spaced(0.5, 2.0, 0.05, GraphicsPreset.entries.map { it.scale })),
            number("maxBufferPixel", R.string.control_buffer, 3384, 720, 7680, R.string.control_buffer_help,
                slider = SliderStops.choices(720, 1080, 1440, 1920, 2160, 2400, 2560, 2880, 3384, 3840, 4096)),
            choice("reflectionQuality", R.string.control_reflection, ReflectionQuality.FULL.id, ReflectionQuality.entries.sortedBy { it.id }.map { it.labelRes }, R.string.control_reflection_help),
            number("lodQuality", R.string.control_lod, LodQuality.DOUBLE_BIAS.id, LodQuality.QUARTER_BIAS.id, LodQuality.TRIPLE_BIAS.id, R.string.control_lod_help),
        )),
    )
    val GRAPHICS = graphicsSections.flatMap { it.items }

    val DIAGNOSTICS = listOf(
        toggle("forwardLogs", R.string.control_logs, true, R.string.control_logs_help),
        toggle("dumpTextures", R.string.control_dump, false, R.string.control_dump_help),
    )
    fun cameraSections(mode: CameraMode) = cameraGroups.mapNotNull { section ->
        val applicable = section.items.filter { applies(it.key, mode) }
        if (applicable.isEmpty()) null else section.copy(items = applicable)
    }

    fun groups(): List<List<Setting>> {
        return listOf(GENERAL, CAMERA, dressingRoom, GRAPHICS, MotionSettings.controls, DIAGNOSTICS)
    }

    fun selectedMode(settings: JSONObject) = CameraMode.fromId(settings.getInt("cameraMode"))
    private val cameraParameters = CAMERA.filter { it.key != "cameraMode" && it.key != "cameraEnabled" }
    private val parameterKeys = cameraParameters.map { it.key }.toSet()

    private fun applies(key: String, mode: CameraMode): Boolean = when (key) {
        "followDistance", "followHeight", "orbitAzimuth", "orbitElevation", "targetBone", "smoothFollow" -> mode == CameraMode.FOLLOW
        "firstPersonRoll", "hideHead" -> mode == CameraMode.FIRST_PERSON
        "targetIndex", "followOffsetX", "followOffsetY", "followOffsetZ" -> mode != CameraMode.FREE
        else -> true
    }

    private fun initial(s: Setting, mode: CameraMode, orientation: Orientation): Any = when (s.key) {
        "cameraFov" -> mode.defaultFov
        "orbitElevation" -> if (mode == CameraMode.FOLLOW) 10 else s.initial
        "followOffsetX" -> if (mode == CameraMode.FIRST_PERSON) 0.06 else s.initial
        "followDistance" -> if (mode == CameraMode.FOLLOW && orientation == Orientation.PORTRAIT) OrbitDistance.PORTRAIT else OrbitDistance.LANDSCAPE
        else -> s.initial
    }

    private fun checked(input: JSONObject, s: Setting): Any {
        if (s.initial is Boolean) return input.getBoolean(s.key)
        val v = input.getDouble(s.key)
        if (!v.isFinite()) return s.initial
        val bounded = v.coerceIn(s.min, s.max)
        return if (s.initial is Int) Math.round(bounded).toInt() else bounded
    }

    // The named profiles store explicit overrides. Flat keys are the selected profile's
    // effective values for the companion widgets and previously embedded game clients.
    private fun project(settings: JSONObject) {
        val mode = selectedMode(settings)
        val profile = settings.getJSONObject("cameraProfiles").getJSONObject(mode.profileKey)
        for (s in cameraParameters)
            settings.put(s.key, profile.opt(s.key) ?: initial(s, mode, Orientation.fromId(settings.getInt("orientation"))))
    }

    fun set(settings: JSONObject, key: String, value: Any) {
        if (key in parameterKeys) {
            val mode = selectedMode(settings)
            settings.getJSONObject("cameraProfiles").getJSONObject(mode.profileKey).put(key, value)
        }
        settings.put(key, value)
        if (key == "cameraMode" || key == "orientation") project(settings)
    }

    fun resetCamera(settings: JSONObject) {
        val mode = selectedMode(settings)
        val profile = settings.getJSONObject("cameraProfiles").getJSONObject(mode.profileKey)
        for (key in listOf("cameraFov", "followOffsetX", "followOffsetY", "followOffsetZ")) profile.remove(key)
        if (mode == CameraMode.FOLLOW)
            for (key in listOf("orbitAzimuth", "orbitElevation", "followDistance", "followHeight")) profile.remove(key)
        project(settings)
    }

    fun defaults(): JSONObject = sanitize(JSONObject())

    fun sanitize(input: JSONObject): JSONObject {
        val output = JSONObject()
        val mirror = input.opt(CustomServer.KEY) as? String ?: ""
        output.put(CustomServer.KEY, CustomServer.origin(mirror).orEmpty())
        for (group in groups()) for (s in group) {
            if (s.key !in parameterKeys)
                output.put(s.key, if (input.has(s.key)) checked(input, s) else s.initial)
        }
        val saved = input.optJSONObject("cameraProfiles")
        val profiles = JSONObject()
        for (mode in CameraMode.entries) {
            val profile = JSONObject()
            val source = if (saved == null) input else saved.optJSONObject(mode.profileKey)
            for (s in cameraParameters) {
                if (!applies(s.key, mode) || source == null || !source.has(s.key)) continue
                val value = checked(source, s)
                if (saved == null) {
                    if (s.key == "cameraFov" && mode != selectedMode(output)) continue
                    // Old files include every default. Leave those values inheriting the new defaults.
                    val legacyDefault = when (s.key) {
                        "followDistance" -> OrbitDistance.LEGACY_FLAT_DEFAULT
                        "smoothFollow" -> true
                        else -> s.initial
                    }
                    if (value == legacyDefault || (value is Number && legacyDefault is Number &&
                        kotlin.math.abs(value.toDouble() - legacyDefault.toDouble()) < 0.00001)) continue
                }
                profile.put(s.key, value)
            }
            profiles.put(mode.profileKey, profile)
        }
        output.put("cameraProfiles", profiles)
        project(output)
        return output
    }
}
