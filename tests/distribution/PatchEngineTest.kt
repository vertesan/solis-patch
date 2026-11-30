import com.github.vertesan.solis_patch.distribution.ApkIdentity
import com.github.vertesan.solis_patch.distribution.SingleGameApk
import com.github.vertesan.solis_patch.distribution.Progress
import com.github.vertesan.solis_patch.distribution.OperationException
import com.github.vertesan.solis_patch.distribution.Problem
import com.android.apksig.ApkSigner
import java.io.File
import java.security.KeyStore
import java.security.PrivateKey
import java.security.cert.X509Certificate
import java.nio.file.Files
import java.util.zip.ZipFile
import org.lsposed.patch.ApkPatcher
import org.lsposed.patch.KeystoreSpec
import org.lsposed.patch.PatchSpec
import org.lsposed.patch.util.Logger

fun main(args: Array<String>) {
    require(args.size == 5) { "module.apk base.apk split.apk empty-work-directory test-keystore" }
    val work = File(args[3])
    require(!work.exists()) { "Use a new test work directory" }
    Files.createDirectories(work.toPath())
    val base = File(args[1]).copyTo(work.resolve("base.apk"))
    val split = File(args[2]).copyTo(work.resolve("split_config.arm64_v8a.apk"))
    val module = File(args[0])
    val packageName = ApkIdentity.read(module).packageName
    val logger =
        object : Logger() {
            override fun d(text: String) {}

            override fun i(text: String) = println(text)

            override fun e(text: String) = System.err.println(text)
        }
    val spec =
        PatchSpec.builder()
            .apks(listOf(base, split))
            .module(module)
            .outputDir(work.resolve("output"))
            .keystore(
                KeystoreSpec.of(File(args[4]), "test-only-password", "test", "test-only-password")
            )
            .build()
    val outputs = ApkPatcher(logger, spec).patch()
    check(outputs.size == 2)
    for (output in outputs) {
        val identity = ApkIdentity.read(output)
        check(identity.packageName == "game.qualiarts.idolypride" && identity.versionCode == 414L)
        ZipFile(output).use { zip ->
            if (identity.splitName == null) {
                check(zip.getEntry("assets/lspatch/modules/$packageName.apk") != null)
                check(zip.getEntry("assets/lspatch/loader.dex") != null)
            } else check(zip.getEntry("classes.dex") == null)
        }
    }
    val keys = KeyStore.getInstance("PKCS12")
    val password = "test-only-password".toCharArray()
    File(args[4]).inputStream().use { keys.load(it, password) }
    val signer = ApkSigner.SignerConfig.Builder("test", keys.getKey("test", password) as PrivateKey,
        listOf(keys.getCertificate("test") as X509Certificate)).build()
    val single = SingleGameApk.prepare(outputs.reversed(), work, { signer }, Progress.NONE)
    val identity = ApkIdentity.read(single)
    check(identity.hasArm64Libraries && identity.splitName == null && identity.packageName == "game.qualiarts.idolypride")
    ZipFile(single).use { apk ->
        ZipFile(split).use { original ->
            val libs = original.entries().toList().filter { !it.isDirectory && it.name.startsWith("lib/") }
            check(libs.isNotEmpty())
            for (lib in libs) check(apk.getEntry(lib.name)?.crc == lib.crc)
        }
        ZipFile(outputs.single { ApkIdentity.read(it).splitName == null }).use { patched ->
            for (entry in listOf("assets/lspatch/origin.apk", "assets/lspatch/modules/$packageName.apk", "classes.dex", "resources.arsc"))
                check(apk.getEntry(entry).crc == patched.getEntry(entry).crc)
        }
    }
    check(SingleGameApk.prepare(listOf(single), work, { error("Already signed") }, Progress.NONE) == single)
    val patchedBase = outputs.single { ApkIdentity.read(it).splitName == null }
    val missing = runCatching { SingleGameApk.prepare(listOf(patchedBase), work, { signer }, Progress.NONE) }.exceptionOrNull()
    check(missing is OperationException && missing.problem == Problem.UNSUPPORTED_SPLIT)
    val managerWork = Files.createDirectory(work.resolve("manager").toPath()).toFile()
    val manager = PatchSpec.builder().apks(listOf(base)).useManager(true)
        .managerPackageName("org.lsposed.lspatch").keystore(spec.keystore()).outputDir(managerWork.resolve("output")).build()
    val managerBase = ApkPatcher(logger, manager).patch().single()
    val managerApk = SingleGameApk.prepare(listOf(managerBase, outputs.single { it != patchedBase }), managerWork, { signer }, Progress.NONE)
    ZipFile(managerApk).use { apk ->
        check(apk.getEntry("assets/lspatch/modules/$packageName.apk") == null)
        check(apk.getEntry("lib/arm64-v8a/libunity.so") != null)
        check(apk.getInputStream(apk.getEntry("assets/lspatch/config.json")).bufferedReader().use { it.readText() }.contains("org.lsposed.lspatch"))
    }
    println("PASS: signed single game APK in integrated and manager modes, native libraries, split requirements and standalone re-export")
}
