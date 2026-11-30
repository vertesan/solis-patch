package com.github.vertesan.solis_patch.distribution

import android.content.Context
import android.content.pm.PackageManager
import android.net.Uri
import android.provider.OpenableColumns
import com.android.apksig.ApkVerifier
import com.github.vertesan.solis_patch.BuildConfig
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream
import java.nio.file.Files
import java.util.ArrayList
import java.util.HashSet
import java.util.Locale
import java.util.UUID
import java.util.concurrent.CancellationException
import java.util.zip.ZipInputStream
import org.lsposed.patch.ApkPatcher
import org.lsposed.patch.PatchSpec
import org.lsposed.patch.util.Logger

/** Worker-thread APK preparation. Sources are copied; original documents are never modified. */
object Patcher {
    private val MAX_APK: Long = 1024L * 1024 * 1024
    private val MAX_JOB: Long = 3L * 1024 * 1024 * 1024
    const val MANAGER_PACKAGE: String = "org.lsposed.lspatch"
    const val ENGINE_VERSION: String = "LSPatch 1.2 (487)"

    enum class SignatureCompatibility(val id: Int) {
        DISABLED(0), PACKAGE_INFORMATION(1), PACKAGE_AND_APK(2)
    }

    data class Options(
        val integrated: Boolean,
        val debuggable: Boolean,
        val signatureBypassLevel: Int,
    ) {
        companion object {
            fun defaults(): Options {
                return Options(true, false, SignatureCompatibility.DISABLED.id)
            }
        }
    }

    data class Result(
        val directory: File,
        val apks: List<File>,
        val packageName: String,
        val versionCode: Long,
    )

    @Synchronized
    fun patch(context: Context, sources: List<Uri>, options: Options, listener: Progress?): Result {
        val progress: Progress = listener ?: Progress.NONE
        if (sources.isEmpty())
            throw OperationException(Problem.MISSING_INPUT)
        if (sources.size > 128) throw OperationException(Problem.TOO_MANY_FILES)
        if (SignatureCompatibility.entries.none { it.id == options.signatureBypassLevel }) {
            throw OperationException(Problem.INVALID_OPTIONS)
        }
        if (!options.integrated) {
            try {
                context.packageManager.getApplicationInfo(MANAGER_PACKAGE, 0)
            } catch (exception: PackageManager.NameNotFoundException) {
                throw OperationException(Problem.MANAGER_REQUIRED)
            }
        }
        val owned = File(context.filesDir, "patches")
        ArchiveIO.mkdir(owned)
        val job = File(owned, "job-" + UUID.randomUUID())
        val input = File(job, "input")
        val output = File(job, "output")
        ArchiveIO.mkdir(input)
        try {
            val apks: MutableList<File> = ArrayList()
            var total: Long = 0
            for (uri in sources) {
                ArchiveIO.checkCancelled()
                val label: String = documentName(context, uri)
                if (label.lowercase(Locale.ROOT).endsWith(".apk")) {
                    val file = File(input, "selected-" + apks.size + ".apk")
                    requireStream(context, uri).use { inputStream ->
                        FileOutputStream(file).use { output ->
                            total +=
                                ArchiveIO.copy(
                                    inputStream,
                                    output,
                                    Math.min(MAX_APK, MAX_JOB - total),
                                    progress,
                                    WorkStage.COPY,
                                    -1,
                                )
                        }
                    }
                    apks.add(file)
                } else {
                    if (sources.size != 1)
                        throw OperationException(Problem.INPUT_FORMAT)
                    val lower: String = label.lowercase(Locale.ROOT)
                    if (
                        !(lower.endsWith(".xapk") ||
                            lower.endsWith(".apks") ||
                            lower.endsWith(".zip"))
                    ) {
                        throw OperationException(Problem.INPUT_FORMAT)
                    }
                    ZipInputStream(requireStream(context, uri)).use { zip ->
                        var count: Int = 0
                        while (true) {
                            val entry = zip.nextEntry ?: break
                            ArchiveIO.checkCancelled()
                            if (++count > 10000) throw OperationException(Problem.TOO_MANY_FILES)
                            ArchiveIO.child(input, entry.name)
                            // Validate even ignored entry names.
                            if (
                                !entry.isDirectory &&
                                    entry.name.lowercase(Locale.ROOT).endsWith(".apk")
                            ) {
                                if (apks.size >= 128)
                                    throw OperationException(Problem.TOO_MANY_FILES)
                                val file = File(input, "selected-" + apks.size + ".apk")
                                FileOutputStream(file).use { output ->
                                    total +=
                                        ArchiveIO.copy(
                                            zip,
                                            output,
                                            Math.min(MAX_APK, MAX_JOB - total),
                                            progress,
                                            WorkStage.EXTRACT,
                                            entry.getSize(),
                                        )
                                }
                                apks.add(file)
                            } else if (!entry.isDirectory) {
                                // Count decompressed ignored data too, so a huge auxiliary member
                                // cannot bypass the archive budget while closeEntry() drains it.
                                total +=
                                    ArchiveIO.copy(
                                        zip,
                                        object : OutputStream() {
                                            override fun write(b: Int) {}

                                            override fun write(
                                                b: ByteArray,
                                                offset: Int,
                                                length: Int,
                                            ) {}
                                        },
                                        MAX_JOB - total,
                                        Progress.NONE,
                                        WorkStage.EXTRACT,
                                        -1,
                                    )
                            }
                            zip.closeEntry()
                        }
                    }
                }
            }
            if (apks.isEmpty()) throw OperationException(Problem.MISSING_INPUT)
            val normalized: MutableList<File> = ArrayList()
            val splits: MutableSet<String> = HashSet()
            var version: Long? = null
            var bases: Int = 0
            var hasArm64: Boolean = false
            for (apk in apks) {
                val id: ApkIdentity = ApkIdentity.read(apk)
                hasArm64 = hasArm64 || id.hasArm64Libraries
                if (id.packageName != BuildConfig.TARGET_APP)
                    throw OperationException(Problem.WRONG_GAME)
                if (version == null) version = id.versionCode
                if (version != id.versionCode)
                    throw OperationException(Problem.VERSION_MISMATCH)
                val base: Boolean = id.splitName.isNullOrBlank()
                if (base) bases++
                else if (!splits.add(requireNotNull(id.splitName)))
                    throw OperationException(Problem.DUPLICATE_SPLIT, id.splitName.orEmpty())
                if (!base && id.componentFactory != null)
                    throw OperationException(Problem.SPLIT_FACTORY, id.splitName.orEmpty())
                val staged =
                    File(input, if (base) "base.apk" else "split_" + normalized.size + ".apk")
                Files.move(apk.toPath(), staged.toPath())
                normalized.add(staged)
            }
            if (bases != 1)
                throw OperationException(Problem.BASE_COUNT)
            if (!hasArm64)
                throw OperationException(Problem.MISSING_ARM64)
            normalized.sortBy { it.name != "base.apk" }
            progress.update(WorkStage.SIGN, 0, -1)
            val spec: PatchSpec.Builder =
                PatchSpec.builder()
                    .apks(normalized)
                    .outputDir(output)
                    .useManager(!options.integrated)
                    .debuggable(options.debuggable)
                    .sigBypassLevel(options.signatureBypassLevel)
                    .keystore(SigningKey.get(context))
            if (options.integrated) spec.module(File(context.applicationInfo.sourceDir))
            else spec.managerPackageName(MANAGER_PACKAGE)
            val logger: Logger =
                object : Logger() {
                    override fun d(text: String) {
                        i(text)
                    }

                    override fun i(text: String) {
                        if (Thread.currentThread().isInterrupted)
                            throw CancellationException()
                        progress.update(WorkStage.PATCH, 0, -1)
                    }

                    override fun e(text: String) {
                        i(text)
                    }

                    override fun stage(stage: Stage, current: Int, total: Int) {
                        if (Thread.currentThread().isInterrupted)
                            throw CancellationException()
                        progress.update(WorkStage.PATCH, current.toLong(), total.toLong())
                    }
                }
            val patched: List<File> = ApkPatcher(logger, spec.build()).patch()
            ArchiveIO.checkCancelled()
            var signingCertificate: ByteArray? = null
            for (file in patched) {
                if (!file.isFile || file.length() == 0L)
                    throw OperationException(Problem.PATCH_VALIDATION)
                val id: ApkIdentity = ApkIdentity.read(file)
                if (id.packageName != BuildConfig.TARGET_APP || id.versionCode != version)
                    throw OperationException(Problem.PATCH_VALIDATION)
                val verification: ApkVerifier.Result =
                    ApkVerifier.Builder(file).setMinCheckedPlatformVersion(30).build().verify()
                if (!verification.isVerified || verification.getSignerCertificates().size != 1)
                    throw OperationException(Problem.PATCH_VALIDATION)
                val certificate: ByteArray =
                    verification.getSignerCertificates().get(0).getEncoded()
                if (
                    signingCertificate != null &&
                        !java.util.Arrays.equals(signingCertificate, certificate)
                )
                    throw OperationException(Problem.PATCH_VALIDATION)
                signingCertificate = certificate
            }
            ArchiveIO.deleteTree(owned, input)
            progress.update(
                WorkStage.FINISH,
                patched.size.toLong(),
                patched.size.toLong(),
            )
            return Result(job, patched.toList(), BuildConfig.TARGET_APP, requireNotNull(version))
        } catch (exception: Exception) {
            try {
                ArchiveIO.deleteTree(owned, job)
            } catch (cleanup: IOException) {
                exception.addSuppressed(cleanup)
            }
            if (exception is IOException || exception is CancellationException) throw exception
            throw OperationException(Problem.PATCH_FAILED, cause = exception)
        }
    }

    @Synchronized
    fun export(context: Context, apks: List<File>, destination: Uri, progress: Progress) {
        val work = Files.createTempDirectory(context.cacheDir.toPath(), "game-export-").toFile()
        try {
            val apk = SingleGameApk.prepare(apks, work, { SigningKey.apkSigner(context) }, progress)
            ArchiveIO.checkCancelled()
            if (apk.length() > SingleGameApk.MAX_BYTES) throw OperationException(Problem.FILE_SIZE)
            context.contentResolver.openOutputStream(destination, "wt").use { output ->
                if (output == null) throw OperationException(Problem.DOCUMENT)
                apk.inputStream().use { ArchiveIO.copy(it, output, SingleGameApk.MAX_BYTES, progress, WorkStage.EXPORT, apk.length()) }
            }
        } finally {
            ArchiveIO.deleteTree(context.cacheDir, work)
        }
    }

    @Synchronized
    fun latestOutputs(context: Context): List<File> {
        val jobs = File(context.filesDir, "patches").listFiles(File::isDirectory)
        if (jobs == null) return listOf()
        jobs.sortByDescending { it.lastModified() }
        for (job in jobs) {
            val apks = File(job, "output").listFiles({ f -> f.isFile && f.name.endsWith(".apk") })
            if (apks != null && apks.size > 0) return apks.toList()
        }
        return listOf()
    }

    @Synchronized
    fun clearOutputs(context: Context) {
        val root = File(context.filesDir, "patches")
        val jobs = root.listFiles(File::isDirectory)
        if (jobs != null) for (job in jobs) ArchiveIO.deleteTree(root, job)
    }

    fun documentName(context: Context, uri: Uri): String {
        try {
            context.contentResolver
                .query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)
                .use { cursor ->
                    if (cursor != null && cursor.moveToFirst()) return cursor.getString(0)
                }
        } catch (ignored: RuntimeException) {}

        return uri.lastPathSegment ?: "selection"
    }

    private fun requireStream(context: Context, uri: Uri): InputStream {
        val inputStream = context.contentResolver.openInputStream(uri)
        if (inputStream == null) throw OperationException(Problem.DOCUMENT)
        return inputStream
    }
}
