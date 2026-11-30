package com.github.vertesan.solis_patch.config

import android.content.ContentProvider
import android.content.ContentValues
import android.database.Cursor
import android.net.Uri
import android.os.Binder
import android.os.Bundle
import android.os.ParcelFileDescriptor
import android.os.Process
import com.github.vertesan.solis_patch.BuildConfig
import com.github.vertesan.solis_patch.R
import com.github.vertesan.solis_patch.runtime.HookMessages
import java.io.File
import java.io.FileNotFoundException

class SettingsProvider : ContentProvider() {
    override fun onCreate(): Boolean {
        return true
    }

    private fun authorize() {
        if (Binder.getCallingUid() == Process.myUid()) return
        val packages =
            requireNotNull(context).packageManager.getPackagesForUid(Binder.getCallingUid())
        if (packages?.contains(BuildConfig.TARGET_APP) == true) return
        throw SecurityException("Only the selected game may access module data")
    }

    override fun call(method: String, arg: String?, extras: Bundle?): Bundle {
        authorize()
        val b = Bundle()
        try {
            when (method) {
                "settings" -> {
                    b.putAll(ConfigStore.runtimeSnapshot(requireNotNull(context)))
                    b.putBoolean("supportsHeartbeat", true)
                    if (extras?.getBoolean("requestStartupLabel") == true) {
                        val localized = Appearance.localized(requireNotNull(context))
                        b.putString("startupLabel", localized.getString(R.string.rt_fmt_overlay,
                            localized.getString(R.string.app_name), localized.getString(R.string.rt_msg_waiting)))
                    }
                }
                "report" -> {
                    val report: String = if (extras == null) "" else extras.getString("json", "")
                    if (report.length > 65536) throw IllegalArgumentException("Status too large")
                    val owner = requireNotNull(context)
                    val prefs = owner.getSharedPreferences("status", 0)
                    val count = extras?.getInt("performerCount") ?: 0
                    val now = System.currentTimeMillis()
                    if (prefs.getString("json", null) != report || prefs.getInt("performerCount", -1) != count ||
                        now - prefs.getLong("time", 0) !in 0L..3_000L) {
                        prefs.edit().putString("json", report).putInt("performerCount", count).putLong("time", now).apply()
                    }
                    extras?.getString("runtimePhase")?.takeUnless { it == "Ready" }?.let { phase ->
                        val localized = Appearance.localized(owner)
                        b.putString("progressLabel", localized.getString(R.string.rt_fmt_overlay,
                            localized.getString(R.string.app_name), HookMessages.describe(localized, "runtime", phase)))
                    }
                }
                "heartbeat" -> {
                    val prefs = requireNotNull(context).getSharedPreferences("status", 0)
                    if (prefs.contains("json")) prefs.edit().putLong("time", System.currentTimeMillis()).apply()
                    else b.putBoolean("needsSnapshot", true)
                }
                "status" -> {
                    val p = requireNotNull(context).getSharedPreferences("status", 0)
                    b.putString("json", p.getString("json", "{}"))
                    b.putLong("time", p.getLong("time", 0))
                }
                // Older embedded clients still poll this operation. They can skip resource sync.
                "resources" -> b.putBoolean("unchanged", true)
                else -> throw IllegalArgumentException("Unknown operation")
            }
        } catch (e: RuntimeException) {
            throw IllegalStateException(e)
        }
        return b
    }

    override fun openFile(uri: Uri, mode: String): ParcelFileDescriptor {
        authorize()
        try {
            val parts = uri.pathSegments
            if (parts.size < 2) throw SecurityException("Missing path")
            if (parts.first() != "exports") throw SecurityException("Invalid root")
            val base = File(requireNotNull(context).filesDir, "exports").canonicalFile
            val relative: String = parts.subList(1, parts.size).joinToString("/")
            val file = File(base, relative).canonicalFile
            if (!file.toPath().startsWith(base.toPath()) || file.equals(base))
                throw SecurityException("Invalid path")
            if (!relative.endsWith(".png") && !relative.endsWith(".log"))
                throw SecurityException("Invalid export")
            file.parentFile?.mkdirs()
            return ParcelFileDescriptor.open(file, ParcelFileDescriptor.parseMode(mode))
        } catch (e: java.io.IOException) {
            throw FileNotFoundException(e.message)
        }
    }

    override fun getType(uri: Uri): String {
        return "application/octet-stream"
    }

    override fun query(
        u: Uri,
        p: Array<out String>?,
        s: String?,
        a: Array<out String>?,
        o: String?,
    ): Cursor? {
        authorize()
        return null
    }

    override fun insert(u: Uri, v: ContentValues?): Uri {
        throw UnsupportedOperationException()
    }

    override fun update(u: Uri, v: ContentValues?, s: String?, a: Array<out String>?): Int {
        throw UnsupportedOperationException()
    }

    override fun delete(u: Uri, s: String?, a: Array<out String>?): Int {
        throw UnsupportedOperationException()
    }
}
