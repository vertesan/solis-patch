import com.github.vertesan.solis_patch.distribution.ArchiveIO
import com.github.vertesan.solis_patch.distribution.Progress
import com.github.vertesan.solis_patch.distribution.WorkStage
import com.github.vertesan.solis_patch.ui.writeDiagnosticsArchive
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.io.InterruptedIOException
import java.nio.file.Files

private fun expectIOException(action: () -> Unit) {
    try {
        action()
        error("Expected IOException")
    } catch (expected: IOException) {}
}

fun main() {
    val root = Files.createTempDirectory("solis-archive-test").toFile()
    try {
        for (path in
            listOf(
                "../outside",
                "folder/../../outside",
                "/absolute",
                "C:/absolute",
                "..\\outside",
                "a/./b",
                "",
            )) {
            expectIOException { ArchiveIO.child(root, path) }
        }
        check(
            ArchiveIO.child(root, "texture2d/ui/title.png")
                .toPath()
                .startsWith(root.canonicalFile.toPath())
        )
        val output = ByteArrayOutputStream()
        check(
            ArchiveIO.copy(
                ByteArray(1024).inputStream(),
                output,
                1024,
                Progress.NONE,
                WorkStage.COPY,
                1024,
            ) == 1024L
        )
        check(output.size() == 1024)
        expectIOException {
            ArchiveIO.copy(ByteArray(1025).inputStream(), output, 1024, Progress.NONE, WorkStage.COPY, -1)
        }
        Thread.currentThread().interrupt()
        try {
            ArchiveIO.checkCancelled()
            error("Cancellation ignored")
        } catch (expected: InterruptedIOException) {} finally {
            Thread.interrupted()
        }
        expectIOException { ArchiveIO.deleteTree(root, root) }
        val nested = root.resolve("temporary")
        ArchiveIO.mkdir(nested)
        nested.resolve("test.txt").writeBytes(byteArrayOf(1))
        ArchiveIO.deleteTree(root, nested)
        check(!nested.exists())
        println("PASS: archive containment, byte limits, cancellation and owned cleanup")
        val captures = root.resolve("captures").apply { mkdir() }
        repeat(305) { captures.resolve("$it.log").writeText("sample $it") }
        val diagnostics = ByteArrayOutputStream()
        writeDiagnosticsArchive(diagnostics, captures.toPath(), "{}", Progress.NONE)
        val entries = java.util.zip.ZipInputStream(diagnostics.toByteArray().inputStream()).use { zip ->
            generateSequence { zip.nextEntry }.associate { it.name to zip.readBytes().decodeToString() }
        }
        check(entries.size == 306 && entries["304.log"] == "sample 304" && entries["hook-status.json"] == "{}")
        ArchiveIO.deleteTree(root, captures)
        println("PASS: all 305 captures and the raw hook report are exported")
    } finally {
        Files.deleteIfExists(root.toPath())
    }
}
