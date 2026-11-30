package com.github.vertesan.solis_patch.ui

import com.github.vertesan.solis_patch.distribution.ArchiveIO
import com.github.vertesan.solis_patch.distribution.Progress
import com.github.vertesan.solis_patch.distribution.WorkStage
import java.io.File
import java.io.OutputStream
import java.nio.file.Files
import java.nio.file.LinkOption
import java.nio.file.Path
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

/** Streams the complete captured inventory and the current native hook report to a document. */
internal fun writeDiagnosticsArchive(destination: OutputStream, exports: Path, report: String, progress: Progress) {
    ZipOutputStream(destination).use { zip ->
        zip.putNextEntry(ZipEntry("hook-status.json"))
        zip.write(report.toByteArray())
        zip.closeEntry()
        if (!Files.isDirectory(exports)) return
        Files.walk(exports).use { paths ->
            paths.filter { Files.isRegularFile(it, LinkOption.NOFOLLOW_LINKS) }.forEach { path ->
                ArchiveIO.checkCancelled()
                zip.putNextEntry(ZipEntry(exports.relativize(path).toString().replace(File.separatorChar, '/')))
                Files.newInputStream(path).use { input ->
                    ArchiveIO.copy(input, zip, Long.MAX_VALUE, progress, WorkStage.EXPORT, Files.size(path))
                }
                zip.closeEntry()
            }
        }
    }
}
