package com.github.vertesan.solis_patch.ui

import android.app.Application
import android.os.Handler
import android.os.Looper
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import com.github.vertesan.solis_patch.config.MotionSettings
import com.github.vertesan.solis_patch.config.ConfigStore
import com.github.vertesan.solis_patch.config.GraphicsPreset
import com.github.vertesan.solis_patch.config.SettingsSchema
import org.json.JSONObject

/** Owns the companion's editable snapshot. IPC writes use the existing provider contract. */
class CompanionSettings(app: Application) : AndroidViewModel(app) {
    private val context = app.applicationContext
    private val handler = Handler(Looper.getMainLooper())
    private var dirty = false
    private val persist = Runnable { flush() }

    var values by mutableStateOf(ConfigStore.read(context))
        private set

    fun change(key: String, value: Any) {
        val next = JSONObject(values.toString())
        SettingsSchema.set(next, key, value)
        values = next
        dirty = true
        handler.removeCallbacks(persist)
        if (key == "cameraMode" || value !is Number) flush()
        else handler.postDelayed(persist, 150)
    }

    fun preset(preset: GraphicsPreset) {
        publish(JSONObject(values.toString()).apply {
            put("graphicsEnabled", true)
            put("renderScale", preset.scale)
            put("qualityLevel", preset.unityQualityIndex)
            put("maxBufferPixel", preset.maxPixels)
            put("reflectionQuality", preset.reflection.id)
            put("lodQuality", preset.lod.id)
        })
    }

    fun resetCamera() {
        val next = JSONObject(values.toString())
        SettingsSchema.resetCamera(next)
        publish(next, resetCamera = true)
    }

    fun resetMotion() = publish(JSONObject(values.toString()).also(MotionSettings::reset))

    fun resetAll() = publish(SettingsSchema.defaults(), resetAll = true)

    private fun publish(next: JSONObject, resetCamera: Boolean = false, resetAll: Boolean = false) {
        handler.removeCallbacks(persist)
        ConfigStore.write(context, next, resetCamera = resetCamera, resetAll = resetAll)
        values = next
        dirty = false
    }

    fun flush() {
        handler.removeCallbacks(persist)
        if (dirty) publish(values)
    }

    override fun onCleared() = flush()
}
