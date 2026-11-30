plugins {
  alias(libs.plugins.agp.app)
  alias(libs.plugins.compose.compiler)
}

val moduleId = providers.gradleProperty("module.id").get()
val moduleName = providers.gradleProperty("module.name").get()
val nativeLibraryName = providers.gradleProperty("module.libName").get()
val moduleVersion = providers.gradleProperty("module.version").get()
val moduleVersionCode = providers.gradleProperty("module.versionCode").get().toInt()
val moduleDescription = providers.gradleProperty("module.description").get()
val targetApp = providers.gradleProperty("module.targetApp").get()
val moduleLogTag = providers.gradleProperty("module.logTag").get()

abstract class GenerateXposedScope : DefaultTask() {
  @get:Input
  abstract val targetPackage: Property<String>

  @get:OutputDirectory
  abstract val outputDirectory: DirectoryProperty

  @TaskAction
  fun generate() {
    val scopeFile = outputDirectory.get().file("META-INF/xposed/scope.list").asFile
    scopeFile.parentFile.mkdirs()
    scopeFile.writeText("${targetPackage.get()}\n")
  }
}

val generateXposedScope = tasks.register<GenerateXposedScope>("generateXposedScope") {
  targetPackage.set(targetApp)
  outputDirectory.set(layout.buildDirectory.dir("generated/xposedResources"))
}

android {
  namespace = "com.github.vertesan.solis_patch"
  compileSdk {
    version = release(37) { minorApiLevel = 1 }
  }
  bundle { language { enableSplit = false } }
  ndkVersion = "27.2.12479018"

  buildFeatures {
    compose = true
    prefab = true
    buildConfig = true
    resValues = true
  }

  defaultConfig {
    applicationId = moduleId
    manifestPlaceholders["targetGame"] = targetApp
    minSdk = 30
    targetSdk = 37
    versionCode = moduleVersionCode
    versionName = moduleVersion

    resValue("string", "app_name", moduleName)
    resValue("string", "configured_module_description", moduleDescription)
    buildConfigField("String", "TARGET_APP", "\"$targetApp\"")
    buildConfigField("String", "NATIVE_LIBRARY_NAME", "\"$nativeLibraryName\"")
    buildConfigField("String", "LOG_TAG", "\"$moduleLogTag\"")

    externalNativeBuild {
      cmake {
        arguments += listOf(
          "-DMOD_NAME:STRING=$nativeLibraryName",
          "-DMOD_VERSION:STRING=$moduleVersion",
          "-DMOD_LOG_TAG:STRING=$moduleLogTag",
          "-DANDROID_STL=c++_static",
        )
      }
    }
    ndk {
      abiFilters += "arm64-v8a"
    }
  }

  compileOptions {
    sourceCompatibility = JavaVersion.VERSION_21
    targetCompatibility = JavaVersion.VERSION_21
  }

  buildTypes {
    release {
      isMinifyEnabled = true
      isShrinkResources = true
      proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
    }
  }

  externalNativeBuild {
    cmake {
      path = file("src/main/cpp/CMakeLists.txt")
      version = "3.31.5"
    }
  }

  packaging {
    resources {
      merges += "META-INF/xposed/*"
      excludes += setOf("META-INF/*.SF", "META-INF/*.RSA", "META-INF/*.DSA", "META-INF/versions/**", "module-info.class")
    }
    // Vector/LSPatch load the module's native libraries directly from its APK.
    jniLibs.useLegacyPackaging = false
    jniLibs.pickFirsts += listOf("**/libxdl.so", "**/libshadowhook.so", "**/libshadowhook_nothing.so")
  }
  sourceSets.getByName("main").resources.srcDir("libs/lspatch-resources")
  sourceSets.getByName("main").assets.srcDir("libs/lspatch-assets")
}

androidComponents {
  onVariants { variant ->
    variant.sources.resources?.addGeneratedSourceDirectory(generateXposedScope, GenerateXposedScope::outputDirectory)
  }
}

dependencies {
  constraints {
    implementation("com.google.guava:listenablefuture:9999.0-empty-to-avoid-conflict-with-guava") {
      because("The bundled LSPatch engine already provides Guava's ListenableFuture interface")
    }
  }
  implementation(platform(libs.compose.bom))
  implementation(libs.compose.material3)
  implementation(libs.activity.compose)
  compileOnly(libs.libxposed.api)
  implementation(libs.xdl)
  implementation(libs.shadowhook)
  implementation(libs.zipflinger)
  implementation(files("libs/lspatch-v1.2-487-android.jar"))
}

tasks.register<Copy>("packageArtifacts") {
  dependsOn("assembleDebug", "assembleRelease")
  into(rootProject.layout.buildDirectory.dir("distributions"))
  from(layout.buildDirectory.file("outputs/apk/debug/app-debug.apk")) {
    rename { "solis-patch-$moduleVersion-debug.apk" }
  }
  from(layout.buildDirectory.file("outputs/apk/release/app-release-unsigned.apk")) {
    rename { "solis-patch-$moduleVersion-release-unsigned.apk" }
  }
}
