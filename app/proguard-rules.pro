# libxposed annotations are build-time metadata, not a runtime dependency.
-dontwarn io.github.libxposed.annotation.**

# The framework instantiates this entry from META-INF/xposed/java_init.list.
# Preserve its name and native members: the C++ JNI export includes the class
# and method names, so the example's allowobfuscation rule is not suitable here.
-keep,allowoptimization public class * extends io.github.libxposed.api.XposedModule {
    *;
}

# The bundled patcher's JSON and crypto provider use field/algorithm names at runtime.
-keep class org.lsposed.lspatch.share.** { *; }
-keep class org.bouncycastle.** { *; }
# Build-time AutoValue annotations and unused desktop LDAP/DANE adapters in the
# pinned patcher are not part of the local APK-signing execution path.
-dontwarn com.google.auto.value.**
-dontwarn javax.naming.**
