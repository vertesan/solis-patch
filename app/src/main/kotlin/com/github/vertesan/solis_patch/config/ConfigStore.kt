package com.github.vertesan.solis_patch.config

import android.content.Context
import android.net.Uri
import android.os.Bundle
import com.github.vertesan.solis_patch.BuildConfig
import org.json.JSONObject

object ConfigStore {
    const val AUTHORITY: String = BuildConfig.APPLICATION_ID + ".config"
    val URI: Uri = Uri.parse("content://" + AUTHORITY + "/settings")

    @Synchronized
    fun read(context: Context): JSONObject {
        try {
            return SettingsSchema.sanitize(
                JSONObject(
                    context.getSharedPreferences("settings", 0).getString("json", "{}") ?: "{}"
                )
            )
        } catch (e: Exception) {
            return SettingsSchema.defaults()
        }
    }

    @Synchronized
    fun write(context: Context, value: JSONObject, resetCamera: Boolean = false, resetAll: Boolean = false) {
        val safe: JSONObject = SettingsSchema.sanitize(value)
        val prefs = context.getSharedPreferences("settings", 0)
        val edit = prefs.edit().putString("json", safe.toString())
        if (resetCamera || resetAll) {
            val generation = prefs.getLong("cameraResetGeneration", 0) + 1
            edit.putLong("cameraResetGeneration", generation)
            for (mode in CameraMode.entries)
                if (resetAll || mode == SettingsSchema.selectedMode(safe)) edit.putLong("cameraReset.${mode.id}", generation)
        }
        if (!edit.commit()) throw IllegalStateException("Cannot save settings")
        context.contentResolver.notifyChange(URI, null)
    }

    @Synchronized
    fun runtimeSnapshot(context: Context): Bundle = Bundle().apply {
        putString("json", read(context).toString())
        putLong("cameraResetGeneration", context.getSharedPreferences("settings", 0).getLong("cameraResetGeneration", 0))
        val prefs = context.getSharedPreferences("settings", 0)
        putLongArray("cameraProfileResets", LongArray(CameraMode.entries.size) { prefs.getLong("cameraReset.$it", 0) })
    }
}
