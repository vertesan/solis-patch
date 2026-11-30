package com.github.vertesan.solis_patch.distribution

import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.util.zip.ZipFile
import pxb.android.axml.AxmlReader
import pxb.android.axml.AxmlVisitor
import pxb.android.axml.NodeVisitor

/** Parses declared package identity; never executes input APK code. */
class ApkIdentity {
    @JvmField var packageName: String? = null
    @JvmField var splitName: String? = null
    @JvmField var versionCode: Long = 0L
    @JvmField var componentFactory: String? = null
    @JvmField var hasArm64Libraries: Boolean = false

    companion object {
        @JvmStatic
        @Throws(IOException::class)
        fun read(apk: File): ApkIdentity {
            val identity = ApkIdentity()
            try {
                ZipFile(apk).use { zip ->
                    identity.hasArm64Libraries =
                        zip.stream()
                            .anyMatch({ e ->
                                e.name.startsWith("lib/arm64-v8a/") && e.name.endsWith(".so")
                            })
                    val entry = zip.getEntry("AndroidManifest.xml")
                    if (entry == null) throw OperationException(Problem.INVALID_APK)
                    val bytes = ByteArrayOutputStream()
                    zip.getInputStream(entry).use { inputStream ->
                        ArchiveIO.copy(
                            inputStream,
                            bytes,
                            4L * 1024 * 1024,
                            Progress.NONE,
                            WorkStage.READ_MANIFEST,
                            entry.getSize(),
                        )
                    }
                    AxmlReader(bytes.toByteArray())
                        .accept(
                            object : AxmlVisitor() {
                                override fun child(ns: String?, name: String): NodeVisitor? {
                                    if (!"manifest".equals(name)) return null
                                    return object : NodeVisitor() {
                                        override fun attr(
                                            ns: String?,
                                            name: String,
                                            resourceId: Int,
                                            type: Int,
                                            value: Any?,
                                        ) {
                                            if ("package".equals(name))
                                                identity.packageName = value.toString()
                                            if ("split".equals(name))
                                                identity.splitName = value.toString()
                                            if ("versionCode".equals(name) && value is Number) {
                                                identity.versionCode =
                                                    identity.versionCode or
                                                        (value.toLong() and 0xffffffffL)
                                            }
                                            if (
                                                "versionCodeMajor".equals(name) && value is Number
                                            ) {
                                                identity.versionCode =
                                                    identity.versionCode or (value.toLong() shl 32)
                                            }
                                        }

                                        override fun child(
                                            ns: String?,
                                            name: String,
                                        ): NodeVisitor? {
                                            if (!"application".equals(name)) return null
                                            return object : NodeVisitor() {
                                                override fun attr(
                                                    ns: String?,
                                                    name: String,
                                                    id: Int,
                                                    type: Int,
                                                    value: Any?,
                                                ) {
                                                    if ("appComponentFactory".equals(name))
                                                        identity.componentFactory = value.toString()
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        )
                }
            } catch (exception: RuntimeException) {
                throw OperationException(Problem.INVALID_APK, cause = exception)
            }
            if (identity.packageName.isNullOrBlank()) throw OperationException(Problem.INVALID_APK)
            return identity
        }
    }
}
