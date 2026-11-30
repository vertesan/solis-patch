package com.github.vertesan.solis_patch.distribution

import java.io.File
import java.io.IOException
import java.io.InputStream
import java.io.InterruptedIOException
import java.io.OutputStream
import java.nio.file.Files
import java.nio.file.LinkOption
import java.nio.file.Path
import java.util.Comparator

/** Bounded file operations shared by the patcher and data-pack importer. */
object ArchiveIO {
    @JvmStatic
    @Throws(IOException::class)
    fun copy(
        inputStream: InputStream,
        output: OutputStream,
        limit: Long,
        progress: Progress,
        stage: WorkStage,
        expected: Long,
    ): Long {
        val buffer = ByteArray(64 * 1024)
        var count: Long = 0
        var reported: Long = 0
        while (true) {
            val read = inputStream.read(buffer)
            if (read == -1) break
            checkCancelled()
            count += read
            if (count > limit) throw OperationException(Problem.FILE_SIZE)
            output.write(buffer, 0, read)
            if (count - reported >= 256 * 1024) {
                progress.update(stage, count, expected)
                reported = count
            }
        }
        progress.update(stage, count, expected)
        return count
    }

    @JvmStatic
    @Throws(IOException::class)
    fun checkCancelled() {
        if (Thread.currentThread().isInterrupted) throw InterruptedIOException()
    }

    @JvmStatic
    @Throws(IOException::class)
    fun child(root: File, relative: String?): File {
        if (
            relative == null ||
                relative.isBlank() ||
                relative.startsWith("/") ||
                relative.contains("\\") ||
                relative.indexOf(':') >= 0 ||
                relative.indexOf('\u0000') >= 0
        ) {
            throw OperationException(Problem.UNSAFE_PATH)
        }
        for (part in relative.split("/")) {
            if (part.equals("..") || part.equals("."))
                throw OperationException(Problem.UNSAFE_PATH)
        }
        val canonicalRoot: File = root.canonicalFile
        val result = File(canonicalRoot, relative).canonicalFile
        if (!result.toPath().startsWith(canonicalRoot.toPath()) || result.equals(canonicalRoot)) {
            throw OperationException(Problem.UNSAFE_PATH)
        }
        return result
    }

    @JvmStatic
    @Throws(IOException::class)
    fun mkdir(directory: File) {
        if (!directory.isDirectory && !directory.mkdirs())
            throw OperationException(Problem.STORAGE)
    }

    /** Only deletes a descendant of the explicitly supplied application-owned root. */
    @JvmStatic
    @Throws(IOException::class)
    fun deleteTree(ownedRoot: File, target: File) {
        val root: Path = ownedRoot.canonicalFile.toPath()
        val path: Path = target.canonicalFile.toPath()
        if (path.equals(root) || !path.startsWith(root))
            throw OperationException(Problem.UNSAFE_PATH)
        if (!Files.exists(path, LinkOption.NOFOLLOW_LINKS)) return
        Files.walk(path).use { walk ->
            walk.sorted(Comparator.reverseOrder()).forEach { Files.deleteIfExists(it) }
        }
    }
}
