import com.github.vertesan.solis_patch.distribution.ApkIdentity
import java.io.File

fun main(args: Array<String>) {
    require(args.size == 2) { "Pass base.apk and ARM64 split.apk" }
    val base = ApkIdentity.read(File(args[0]))
    val split = ApkIdentity.read(File(args[1]))
    check(base.packageName == "game.qualiarts.idolypride")
    check(split.packageName == base.packageName && split.versionCode == base.versionCode)
    check(base.splitName == null && split.splitName == "config.arm64_v8a")
    check(split.componentFactory == null)
    println(
        "PASS: target APK manifests, base/split distinction, matching version ${base.versionCode}"
    )
}
