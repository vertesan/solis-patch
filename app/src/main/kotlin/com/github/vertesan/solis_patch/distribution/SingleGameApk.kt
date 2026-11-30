package com.github.vertesan.solis_patch.distribution

import com.android.apksig.ApkSigner
import com.android.apksig.ApkVerifier
import com.android.zipflinger.BytesSource
import com.android.zipflinger.Entry
import com.android.zipflinger.ZipArchive
import com.android.zipflinger.ZipSource
import java.io.ByteArrayOutputStream
import java.io.File
import java.util.zip.Deflater
import java.util.zip.ZipFile
import pxb.android.axml.Axml
import pxb.android.axml.AxmlReader
import pxb.android.axml.AxmlWriter
import pxb.android.axml.NodeVisitor

/** Builds an installable APK from the patcher's private, already-signed outputs. */
internal object SingleGameApk {
    const val MAX_BYTES = 3L shl 30
    private const val ANDROID = "http://schemas.android.com/apk/res/android"
    private const val MANIFEST = "AndroidManifest.xml"
    private const val ORIGIN = "assets/lspatch/origin.apk"
    private val signature = Regex("META-INF/(MANIFEST\\.MF|[^/]+\\.(SF|RSA|DSA|EC))", RegexOption.IGNORE_CASE)
    private val library = Regex("lib/([A-Za-z0-9_-]+)/[A-Za-z0-9_.+-]+\\.so")
    private val splitMetadata = setOf("com.android.vending.splits", "com.android.vending.splits.required")

    private fun manifest(apk: File): Axml = ZipFile(apk).use { zip ->
        val entry = zip.getEntry(MANIFEST) ?: throw OperationException(Problem.INVALID_APK)
        val bytes = ByteArrayOutputStream()
        zip.getInputStream(entry).use { ArchiveIO.copy(it, bytes, 4L shl 20, Progress.NONE, WorkStage.READ_MANIFEST, entry.size) }
        Axml().also { AxmlReader(bytes.toByteArray()).accept(it) }
    }

    private fun Axml.Node.attr(name: String, ns: String? = ANDROID) =
        attrs.firstOrNull { it.ns == ns && it.name == name }?.value

    private fun Axml.root() = firsts.singleOrNull { it.name == "manifest" }
        ?: throw OperationException(Problem.INVALID_APK)

    private fun types(value: Any?) = value?.toString().orEmpty().split(',').map(String::trim).filter(String::isNotEmpty)

    private fun validateLibrarySplit(split: Axml.Node, base: Axml.Node) {
        if (split.attr("package", null) != base.attr("package", null) ||
            split.attr("versionCode") != base.attr("versionCode") || split.attr("versionCodeMajor") != base.attr("versionCodeMajor"))
            throw OperationException(Problem.VERSION_MISMATCH)
        // Resource tables and feature manifests need a different merger to retain their meaning.
        val app = split.children.singleOrNull { it.name == "application" }
        if (split.attr("configForSplit", null) != null || split.attr("isFeatureSplit") == true ||
            split.children.any { it.name != "application" } || app?.attr("hasCode") != false ||
            app.children.any { it.name != "meta-data" || it.attr("name") != "com.android.vending.derived.apk.id" })
            throw OperationException(Problem.UNSUPPORTED_SPLIT)
    }

    private fun standaloneManifest(document: Axml, root: Axml.Node, app: Axml.Node): BytesSource {
        root.attrs.removeAll { it.ns == ANDROID && it.name in setOf("requiredSplitTypes", "splitTypes", "isSplitRequired") }
        app.attrs.removeAll { it.ns == ANDROID && it.name == "isSplitRequired" }
        // LSPatch loads game code from the embedded original base. Let Android put the
        // merged libraries in nativeLibraryDir, which that class loader can also search.
        if (app.attr("extractNativeLibs") != true) {
            app.attrs.removeAll { it.ns == ANDROID && it.name == "extractNativeLibs" }
            app.attr(ANDROID, "extractNativeLibs", 0x010104ea, NodeVisitor.TYPE_INT_BOOLEAN, true)
        }
        app.children.removeAll { it.name == "meta-data" && it.attr("name") in splitMetadata }
        val writer = AxmlWriter()
        document.accept(writer)
        return BytesSource(writer.toByteArray(), MANIFEST, Deflater.DEFAULT_COMPRESSION)
    }

    fun prepare(files: List<File>, work: File, signer: () -> ApkSigner.SignerConfig, progress: Progress): File {
        if (files.isEmpty()) throw OperationException(Problem.NO_OUTPUT)
        val base = files.singleOrNull { ApkIdentity.read(it).splitName.isNullOrBlank() }
            ?: throw OperationException(Problem.BASE_COUNT)
        val document = manifest(base)
        val root = document.root()
        val required = types(root.attr("requiredSplitTypes"))
        val app = root.children.single { it.name == "application" }
        val requiresSplits = root.attr("isSplitRequired") == true || app.attr("isSplitRequired") == true ||
            app.children.any { it.name == "meta-data" && it.attr("name") == "com.android.vending.splits.required" && it.attr("value") == true }
        if (files.size == 1) {
            if (required.isNotEmpty() || requiresSplits || root.children.any { it.name == "uses-split" })
                throw OperationException(Problem.UNSUPPORTED_SPLIT)
            return base
        }

        val provided = mutableSetOf<String>()
        val names = mutableSetOf<String>()
        val unsigned = File(work, "unsigned.apk")
        val signed = File(work, "solis-patch-game.apk")
        var payloadBytes = 0L
        fun select(source: ZipSource, entry: Entry, fileSize: Long) {
            ArchiveIO.checkCancelled()
            if (entry.compressedSize !in 0..(MAX_BYTES - payloadBytes)) throw OperationException(Problem.FILE_SIZE)
            if (entry.payloadLocation.first < 0 || entry.payloadLocation.last >= fileSize)
                throw OperationException(Problem.INVALID_APK)
            payloadBytes += entry.compressedSize
            val name = entry.name
            val alignment = if (entry.isCompressed) 0L else if (name.endsWith(".so") || name == ORIGIN) 16384L else 4L
            source.select(name, name, ZipSource.COMPRESSION_NO_CHANGE, alignment)
        }
        ZipArchive(unsigned.toPath()).use { output ->
            for (file in files) {
                if (file == base) continue
                val split = manifest(file).root()
                validateLibrarySplit(split, root)
                val splitName = split.attr("split", null)
                val source = ZipSource(file.toPath())
                val fileSize = file.length()
                var hasLibraries = false
                for ((name, entry) in source.entries()) {
                    if (entry.isDirectory || name == MANIFEST || name == ORIGIN || name == "stamp-cert-sha256" || signature.matches(name)) continue
                    val abi = library.matchEntire(name)?.groupValues?.get(1)
                        ?: throw OperationException(Problem.UNSUPPORTED_SPLIT)
                    if (splitName != "config." + abi.replace('-', '_') || !names.add(name))
                        throw OperationException(Problem.UNSUPPORTED_SPLIT)
                    select(source, entry, fileSize)
                    hasLibraries = true
                }
                if (!hasLibraries) throw OperationException(Problem.UNSUPPORTED_SPLIT)
                provided.addAll(types(split.attr("splitTypes")))
                ArchiveIO.checkCancelled()
                output.add(source)
            }
            if (!provided.containsAll(required) || root.children.any { it.name == "uses-split" })
                throw OperationException(Problem.UNSUPPORTED_SPLIT)

            output.add(standaloneManifest(document, root, app))
            val source = ZipSource(base.toPath())
            val fileSize = base.length()
            for ((name, entry) in source.entries()) {
                if (entry.isDirectory || name == MANIFEST || name == "stamp-cert-sha256" || signature.matches(name)) continue
                if (name in names) throw OperationException(Problem.UNSUPPORTED_SPLIT)
                // Copy compressed bytes directly, including the embedded module and original APK.
                select(source, entry, fileSize)
            }
            ArchiveIO.checkCancelled()
            output.add(source)
        }
        ArchiveIO.checkCancelled()
        if (unsigned.length() > MAX_BYTES) throw OperationException(Problem.FILE_SIZE)
        progress.update(WorkStage.SIGN, 0, -1)
        val key = signer()
        ApkSigner.Builder(listOf(key)).setInputApk(unsigned).setOutputApk(signed)
            .setV1SigningEnabled(false).setV2SigningEnabled(true).setV3SigningEnabled(false)
            .setV4SigningEnabled(false).build().sign()
        val verification = ApkVerifier.Builder(signed).setMinCheckedPlatformVersion(30).build().verify()
        if (!verification.isVerified || verification.signerCertificates != key.certificates)
            throw OperationException(Problem.PATCH_VALIDATION)
        return signed
    }
}
