package com.github.vertesan.solis_patch.runtime

import android.content.Context
import android.net.Uri
import com.github.vertesan.solis_patch.config.ConfigStore
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream

/** Transfers diagnostic captures and logs on the export worker. */
internal class RuntimeFiles(private val context: Context) {
    val exports = File(context.filesDir, "solis-patch/exports")
    private val uploaded = mutableMapOf<String, Pair<Long, Long>>()

    private fun exportUri(relative: String): Uri =
        Uri.Builder().scheme("content").authority(ConfigStore.AUTHORITY).appendPath("exports")
            .apply { relative.split('/').forEach { appendPath(it) } }.build()

    fun syncExports() {
        if (!exports.isDirectory) return
        var count = 0
        for (file in exports.walkTopDown()) {
            if (!file.isFile || file.extension !in exportExtensions) continue
            val path = file.relativeTo(exports).invariantSeparatorsPath
            val size = file.length()
            val stamp = file.lastModified() to size
            if (size > MAX_EXPORT_BYTES || uploaded[path] == stamp) continue
            file.inputStream().use { input ->
                context.contentResolver.openOutputStream(exportUri(path), "wt").use { output ->
                    copy(input, output)
                }
            }
            uploaded[path] = stamp
            // Count transfers, not directory entries. Previously the first 300 unchanged
            // files could permanently starve all subsequent captures.
            if (++count == 300) break
        }
    }

    private fun copy(input: InputStream, output: OutputStream?) {
        if (output == null) throw IOException("Cannot open export stream")
        val buffer = ByteArray(32 * 1024)
        var total = 0L
        while (true) {
            val n = input.read(buffer)
            if (n == -1) return
            total += n
            if (total > MAX_EXPORT_BYTES) throw IOException("File exceeds limit")
            output.write(buffer, 0, n)
        }
    }

    private companion object {
        const val MAX_EXPORT_BYTES = 32L * 1024 * 1024
        val exportExtensions = setOf("png", "log")
    }
}
