package com.github.vertesan.solis_patch.distribution

import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.content.pm.PackageInstaller
import android.net.Uri
import android.provider.Settings
import com.github.vertesan.solis_patch.BuildConfig
import java.io.File
import java.io.FileInputStream
import java.io.IOException
import java.util.HashSet

/** Uses Android's supported split-install API and preserves the system consent step. */
object Installer {
    val STATUS_ACTION: String = BuildConfig.APPLICATION_ID + ".INSTALL_STATUS"

    fun install(context: Context, apks: List<File>, progress: Progress): Int {
        if (!context.packageManager.canRequestPackageInstalls()) {
            context.startActivity(
                Intent(
                        Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                        Uri.parse("package:" + context.packageName),
                    )
                    .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            )
            throw OperationException(Problem.INSTALL_PERMISSION)
        }
        if (apks.isEmpty()) throw OperationException(Problem.NO_OUTPUT)
        var bytes: Long = 0
        var version: Long? = null
        val names: MutableSet<String> = HashSet()
        var bases: Int = 0
        for (apk in apks) {
            val id: ApkIdentity = ApkIdentity.read(apk)
            if (id.packageName != BuildConfig.TARGET_APP)
                throw OperationException(Problem.WRONG_GAME)
            if (version == null) version = id.versionCode
            if (version != id.versionCode) throw OperationException(Problem.VERSION_MISMATCH)
            if (id.splitName.isNullOrBlank()) bases++
            else if (!names.add(requireNotNull(id.splitName)))
                throw OperationException(Problem.DUPLICATE_SPLIT)
            bytes += apk.length()
        }
        if (bases != 1) throw OperationException(Problem.BASE_COUNT)
        val installer: PackageInstaller = context.packageManager.getPackageInstaller()
        val params =
            PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL)
        params.setAppPackageName(BuildConfig.TARGET_APP)
        params.setSize(bytes)
        if (android.os.Build.VERSION.SDK_INT >= 31)
            params.setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_REQUIRED)
        val sessionId: Int = installer.createSession(params)
        var committed: Boolean = false
        try {
            installer.openSession(sessionId).use { session ->
                for (i in apks.indices) {
                    val apk: File = apks.get(i)
                    FileInputStream(apk).use { inputStream ->
                        session.openWrite("part-" + i + ".apk", 0, apk.length()).use { output ->
                            ArchiveIO.copy(
                                inputStream,
                                output,
                                apk.length(),
                                progress,
                                WorkStage.INSTALL,
                                apk.length(),
                            )
                            session.fsync(output)
                        }
                    }
                }
                val callback = Intent(context, InstallReceiver::class.java).setAction(STATUS_ACTION)
                val result: PendingIntent =
                    PendingIntent.getBroadcast(
                        context,
                        sessionId,
                        callback,
                        PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_MUTABLE,
                    )
                session.commit(result.getIntentSender())
                committed = true
                return sessionId
            }
        } finally {
            if (!committed) installer.abandonSession(sessionId)
        }
    }

}
