package com.github.vertesan.solis_patch.runtime

import android.app.Activity
import android.content.Context
import android.database.ContentObserver
import android.hardware.input.InputManager
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.util.Log
import android.view.ViewGroup
import com.github.vertesan.solis_patch.BuildConfig
import com.github.vertesan.solis_patch.SolisModule
import com.github.vertesan.solis_patch.config.ConfigStore
import com.github.vertesan.solis_patch.config.SettingsSchema
import java.lang.ref.WeakReference
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.concurrent.thread
import org.json.JSONArray
import org.json.JSONObject

object RuntimeClient {
    private val worker = Executors.newSingleThreadScheduledExecutor()
    private val fileWorker = Executors.newSingleThreadScheduledExecutor()
    private val main = Handler(Looper.getMainLooper())
    private val settingsQueued = AtomicBoolean()
    private val statusQueued = AtomicBoolean()
    private val settingsObserver = object : ContentObserver(main) {
        override fun onChange(selfChange: Boolean) = requestSettings()
    }
    private lateinit var context: Context
    private lateinit var files: RuntimeFiles
    private val cache get() = context.getSharedPreferences("solis-patch-runtime", Context.MODE_PRIVATE)
    private var lastApplied: String? = null
    private var observing = false
    private var supportsHeartbeat = false

    @Volatile private var showStartup = true
    @Volatile private var companionOnline = false
    @Volatile private var ready = false
    @Volatile private var progressLabel: String? = null
    private var activity = WeakReference<Activity>(null)
    private var refreshOnResume = false
    private var progress: StartupProgressView? = null

    @Synchronized
    fun attach(c: Context) {
        if (::context.isInitialized) return
        context = c.applicationContext ?: c
        files = RuntimeFiles(context)
        progressLabel = cache.getString("startupLabel", null)

        // Apply before Unity starts. Corrupt local state must not prevent a fresh provider read.
        connect()
        if (!companionOnline) {
            val initial = runCatching {
                val saved = JSONObject(cache.getString("settings", "{}") ?: "{}")
                SettingsSchema.sanitize(saved)
                    .put("cameraResetGeneration", saved.optLong("cameraResetGeneration"))
                    .put("cameraProfileResets", saved.optJSONArray("cameraProfileResets"))
            }.getOrElse { SettingsSchema.defaults() }
            publish(initial)
        }

        context.getSystemService(InputManager::class.java)?.registerInputDeviceListener(
            object : InputManager.InputDeviceListener {
                override fun onInputDeviceAdded(id: Int) {}
                override fun onInputDeviceChanged(id: Int) {}
                override fun onInputDeviceRemoved(id: Int) = InputRouter.reset()
            }, main)
        thread(name = "SolisPatch-status", isDaemon = true) {
            var revision = 0L
            while (true) {
                revision = SolisModule.nativeAwaitStatusChange(revision)
                // A single Unity initialization step can install dozens of hooks.
                if (statusQueued.compareAndSet(false, true)) worker.schedule({
                    statusQueued.set(false)
                    updateStatus()
                }, 100, TimeUnit.MILLISECONDS)
            }
        }
        worker.scheduleWithFixedDelay({
            if (!companionOnline || !observing) {
                val wasOnline = companionOnline
                connect()
                if (!wasOnline && companionOnline) updateStatus()
            }
        }, 10, 10, TimeUnit.SECONDS)
        worker.scheduleWithFixedDelay(::heartbeat, 5, 5, TimeUnit.SECONDS)
        fileWorker.scheduleWithFixedDelay(::transferExports, 0, 5, TimeUnit.SECONDS)
    }

    private inline fun withCompanion(block: () -> Unit) {
        try {
            block()
        } catch (_: Exception) {
            disconnect()
        }
    }

    private fun disconnect() {
        companionOnline = false
        if (!observing) return
        observing = false
        try {
            context.contentResolver.unregisterContentObserver(settingsObserver)
        } catch (_: RuntimeException) {
            // The observer service may already be gone.
        }
    }

    private fun connect() = withCompanion {
        // Avoid ActivityThread's noisy failed acquisition when the companion is missing or hidden.
        if (context.packageManager.resolveContentProvider(ConfigStore.AUTHORITY, 0) == null) {
            disconnect()
            return@withCompanion
        }
        if (!observing) {
            try {
                context.contentResolver.registerContentObserver(ConfigStore.URI, true, settingsObserver)
                observing = true
            } catch (_: RuntimeException) {
                // Keep settings usable and retry registration on the slower reconnect timer.
            }
        }
        // Subscribe before the snapshot so an edit during connection queues a second read.
        refreshSettings()
    }

    private fun requestSettings() {
        if (settingsQueued.compareAndSet(false, true)) worker.execute {
            settingsQueued.set(false)
            if (companionOnline) withCompanion { refreshSettings() }
        }
    }

    private fun refreshSettings() {
        val request = if (!companionOnline) Bundle().apply { putBoolean("requestStartupLabel", true) } else null
        val result = checkNotNull(context.contentResolver.call(ConfigStore.URI, "settings", null, request))
        supportsHeartbeat = result.getBoolean("supportsHeartbeat")
        val startup = result.getString("startupLabel")
        if (startup != null && startup != cache.getString("startupLabel", null)) {
            cache.edit().putString("startupLabel", startup).apply()
        }
        if (!ready && startup != null) progressLabel = startup
        val settings = SettingsSchema.sanitize(JSONObject(result.getString("json", "{}") ?: "{}"))
            .put("cameraResetGeneration", result.getLong("cameraResetGeneration"))
            .put("cameraProfileResets", result.getLongArray("cameraProfileResets")?.let { JSONArray(it) })
        check(publish(settings))
        companionOnline = true
    }

    private fun publish(next: JSONObject): Boolean {
        // Compute private paths in the game process for both online and cached starts.
        next.put("exportDirectory", files.exports.absolutePath)
        val serialized = next.toString()
        if (lastApplied == serialized) return true
        if (!SolisModule.nativeApplySettings(serialized)) return false
        lastApplied = serialized
        val show = next.optBoolean("showProgress", true)
        if (showStartup != show) {
            showStartup = show
            main.post(::showProgress)
        }
        cache.edit().putString("settings", serialized).apply()
        InputRouter.enabled(next.optBoolean("enabled") && next.optBoolean("cameraEnabled"))
        return true
    }

    private fun transferExports() {
        if (!companionOnline) return
        try {
            files.syncExports()
        } catch (e: Exception) {
            Log.w(BuildConfig.LOG_TAG, "Export sync deferred", e)
        }
    }

    private fun heartbeat() {
        if (!companionOnline) return
        if (supportsHeartbeat) withCompanion {
            val reply = checkNotNull(context.contentResolver.call(ConfigStore.URI, "heartbeat", null, null))
            if (reply.getBoolean("needsSnapshot")) {
                // Companion data can be reset between two successful calls.
                disconnect()
                connect()
                if (companionOnline) updateStatus()
            }
        } else {
            // An embedded module and the separately installed companion can be different versions.
            updateStatus()
        }
    }

    private fun updateStatus() {
        val previousLabel = progressLabel
        val previousReady = ready
        val report = SolisModule.nativeStatus()
        val phase = JSONObject(report).optString("runtime", "Waiting for Unity")
        ready = phase == "Ready"
        if (ready) progressLabel = null
        if (companionOnline) withCompanion {
            val status = Bundle().apply {
                putString("json", report)
                putInt("performerCount", SolisModule.nativePerformerCount())
                putString("runtimePhase", phase)
            }
            val response = checkNotNull(context.contentResolver.call(ConfigStore.URI, "report", null, status))
            if (!ready) progressLabel = response.getString("progressLabel") ?: progressLabel
        }
        if (previousLabel != progressLabel || previousReady != ready) main.post(::showProgress)
    }

    fun activity(a: Activity) {
        attach(a)
        if (refreshOnResume) {
            refreshOnResume = false
            // Android may defer observer callbacks while the companion is in the foreground.
            requestSettings()
        }
        if (activity.get() !== a) removeProgress()
        activity = WeakReference(a)
        showProgress()
    }

    fun pause(a: Activity) {
        if (activity.get() !== a) return
        refreshOnResume = true
        removeProgress()
        activity.clear()
    }

    private fun removeProgress() {
        progress?.animate()?.cancel()
        (progress?.parent as? ViewGroup)?.removeView(progress)
        progress = null
    }

    private fun showProgress() {
        val a = activity.get() ?: return
        if (!showStartup || a.isFinishing || a.isDestroyed) {
            removeProgress()
            return
        }
        if (ready) {
            progress?.let { view -> view.fadeOut { if (progress === view) removeProgress() } }
            return
        }
        val view = progress ?: StartupProgressView(a).also {
            val decor = a.window.decorView as? ViewGroup ?: return
            decor.addView(it)
            it.requestApplyInsets()
            progress = it
        }
        view.setLabel(progressLabel)
    }
}
