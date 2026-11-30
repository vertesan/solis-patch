package com.github.vertesan.solis_patch.runtime

import android.content.Context
import android.content.res.Configuration
import com.github.vertesan.solis_patch.R
import java.util.Locale

/** Presentation of native diagnostics in the companion process. Exported logs keep their original text. */
object HookMessages {
    private val titles = mapOf(
        "runtime" to R.string.rt_stage_runtime,
        "content.assetBundle" to R.string.op_content_bundle,
        "content.master" to R.string.op_content_master,
        "camera" to R.string.rt_stage_camera,
        "camera.depthOfField" to R.string.rt_stage_depth,
        "camera.dressingRoom" to R.string.control_group_dressing_room,
        "camera.dressingOrbit" to R.string.control_dressing_orbit,
        "camera.dressingZoom" to R.string.control_group_dressing_room,
        "camera.disable" to R.string.rt_stage_disable,
        "camera.frame" to R.string.rt_stage_frame,
        "camera.lifecycle" to R.string.rt_stage_lifecycle,
        "camera.live" to R.string.rt_stage_live,
        "camera.manual" to R.string.rt_stage_manual,
        "camera.previewCover" to R.string.rt_stage_cover,
        "camera.previewRender" to R.string.rt_stage_render_end,
        "graphics.apply" to R.string.rt_stage_graphics,
        "graphics.fps" to R.string.rt_stage_fps,
        "graphics.gameFps" to R.string.rt_stage_game_fps,
        "graphics.liveUpdate" to R.string.rt_stage_update,
        "graphics.orientationAsync" to R.string.rt_stage_orientation,
        "graphics.planarReflections" to R.string.rt_stage_reflections,
        "graphics.portraitLive" to R.string.rt_stage_portrait,
        "graphics.portraitLive.preview" to R.string.rt_stage_portrait_start,
        "graphics.portraitLive.reset" to R.string.rt_stage_portrait_end,
        "graphics.portraitLive.panorama" to R.string.rt_stage_360_start,
        "graphics.portraitLive.panoramaReset" to R.string.rt_stage_360_end,
        "graphics.portraitLive.controls" to R.string.rt_stage_360_controls,
        "graphics.renderScale" to R.string.rt_stage_render,
        "graphics.volumeIndex" to R.string.rt_stage_volume,
        "logs.exceptions" to R.string.rt_stage_exceptions,
        "logs.messages" to R.string.rt_stage_messages,
        "physics" to R.string.rt_stage_physics,
        "physics.skinScale" to R.string.rt_stage_skin_scale,
        "physics.skinBindings" to R.string.rt_stage_skin_bindings,
        "physics.rigs" to R.string.rt_stage_physics_rigs,
        "physics.unsupported" to R.string.rt_stage_physics_limits,
        "textures.canvas" to R.string.rt_stage_canvas,
        "textures.export" to R.string.rt_stage_export,
        "il2cpp_init" to R.string.rt_stage_init,
        "yaha_build_client" to R.string.rt_stage_transport,
    )
    private val preview = Regex("""full-screen concert preview at (\d+) x (\d+)""")
    private const val rosterPrefix = "unavailable: unexpected SetActors parameter: "
    @Volatile private var nativeMessages: Map<String, Int>? = null

    fun title(context: Context, feature: String): String =
        titles[feature]?.let(context::getString) ?: feature

    fun describe(context: Context, feature: String, raw: String): String {
        messageIndex(context)[raw]?.let { return context.getString(it) }
        if (feature == "graphics.portraitLive") {
            preview.matchEntire(raw)?.let { match ->
                return context.getString(R.string.rt_fmt_preview, match.groupValues[1], match.groupValues[2])
            }
        }
        if (feature == "textures.export" && raw.startsWith("saved "))
            return context.getString(R.string.rt_fmt_saved, raw.removePrefix("saved "))
        if (feature == "camera.live" && raw.startsWith(rosterPrefix))
            return context.getString(R.string.rt_fmt_roster, raw.removePrefix(rosterPrefix))
        // Preserve library errors and diagnostics from game versions this app has never seen.
        return raw
    }

    private fun messageIndex(context: Context): Map<String, Int> {
        nativeMessages?.let { return it }
        return synchronized(this) {
            nativeMessages ?: run {
                val english = context.createConfigurationContext(Configuration(context.resources.configuration).apply {
                    setLocale(Locale.ENGLISH)
                }).resources
                val entries = english.obtainTypedArray(R.array.rt_static_messages)
                try {
                    buildMap {
                        for (i in 0 until entries.length()) {
                            val id = entries.getResourceId(i, 0)
                            put(english.getString(id), id)
                        }
                    }.also { nativeMessages = it }
                } finally {
                    entries.recycle()
                }
            }
        }
    }
}
