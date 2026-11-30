param(
    [string]$JavaHome = $env:JAVA_HOME,
    [string]$GameDirectory = '',
    [string]$ModuleApk = '',
    [string]$KotlinHome = $env:KOTLIN_HOME,
    [switch]$PatchEngine
)
$ErrorActionPreference = 'Stop'
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
if (-not $JavaHome) { throw 'Set JAVA_HOME or pass -JavaHome for JDK 21.' }
$java = Join-Path $JavaHome 'bin\java.exe'
$env:JAVA_HOME = $JavaHome
if ($KotlinHome) { $kotlinc = Join-Path $KotlinHome 'bin\kotlinc.bat' }
elseif (Get-Command kotlinc.bat -ErrorAction SilentlyContinue) { $kotlinc = (Get-Command kotlinc.bat).Source }
else { $kotlinc = Join-Path $env:ProgramFiles 'Android\Android Studio\plugins\Kotlin\kotlinc\bin\kotlinc.bat' }
if (-not (Test-Path -LiteralPath $kotlinc)) { throw 'Pass -KotlinHome for the Kotlin compiler or add kotlinc to PATH.' }
$jar = Join-Path $project 'app\libs\lspatch-v1.2-487-android.jar'
$agp = [regex]::Match((Get-Content -Raw (Join-Path $project 'gradle\libs.versions.toml')), '(?m)^agp = "([^"]+)"').Groups[1].Value
$cache = if ($env:GRADLE_USER_HOME) { $env:GRADLE_USER_HOME } else { Join-Path $env:USERPROFILE '.gradle' }
$zipflinger = Get-ChildItem (Join-Path $cache "caches/modules-2/files-2.1/com.android/zipflinger/$agp") -Recurse -Filter "zipflinger-$agp.jar" | Select-Object -First 1
if (-not $zipflinger) { throw 'Build the companion first to resolve Zipflinger.' }
$libraries = "$jar;$($zipflinger.FullName)"
$payloads = Join-Path $project 'app\libs\lspatch-resources'
$work = Join-Path $project ('app\build\distribution-test\run-' + [Guid]::NewGuid().ToString('N'))
# Recreate APK resource names for the host class loader. Android's assets source
# set adds this prefix automatically, whereas a JVM directory classpath does not.
$assetResources = Join-Path $work 'runtime-resources'
$assetTarget = Join-Path $assetResources 'assets'
New-Item -ItemType Directory -Force $assetTarget | Out-Null
Copy-Item -LiteralPath (Join-Path $project 'app\libs\lspatch-assets\lspatch') -Destination $assetTarget -Recurse
$source = Join-Path $project 'app\src\main\kotlin\com\github\vertesan\solis_patch\distribution'
$testJar = Join-Path $work 'checks.jar'
$sources = @(
    (Join-Path $source 'Progress.kt')
    (Join-Path $source 'OperationProblem.kt')
    (Join-Path $source 'ArchiveIO.kt')
    (Join-Path $source 'ApkIdentity.kt')
    (Join-Path $source 'SingleGameApk.kt')
    (Join-Path $source '..\ui\operations\DiagnosticsArchive.kt')
    (Join-Path $PSScriptRoot 'ArchiveIOTest.kt')
    (Join-Path $PSScriptRoot 'ApkIdentityTest.kt')
    (Join-Path $PSScriptRoot 'PatchEngineTest.kt')
)
$compilerArguments = Join-Path $work 'compiler.args'
$arguments = @('-jvm-target', '21', '-classpath', $libraries, '-include-runtime', '-d', $testJar) + $sources
[IO.File]::WriteAllLines($compilerArguments, [string[]]($arguments | ForEach-Object { '"' + $_.Replace('\', '/') + '"' }))
& $kotlinc "@$compilerArguments"
if ($LASTEXITCODE -ne 0) { throw 'Host test compilation failed.' }
$classpath = $testJar + ';' + $libraries + ';' + $payloads + ';' + $assetResources
& $java -cp $classpath ArchiveIOTestKt
if ($LASTEXITCODE -ne 0) { throw 'ArchiveIOTest failed.' }
if ($GameDirectory) {
    & $java -cp $classpath ApkIdentityTestKt (Join-Path $GameDirectory 'base.apk') (Join-Path $GameDirectory 'split_config.arm64_v8a.apk')
    if ($LASTEXITCODE -ne 0) { throw 'ApkIdentityTest failed.' }
}
if ($PatchEngine) {
    if (-not $GameDirectory -or -not $ModuleApk) { throw '-PatchEngine needs -GameDirectory and -ModuleApk.' }
    $keystore = Join-Path $work 'test-keystore.p12'
    & (Join-Path $JavaHome 'bin\keytool.exe') -genkeypair -keystore $keystore -storetype PKCS12 -storepass test-only-password -keypass test-only-password -alias test -keyalg RSA -keysize 2048 -validity 365 -dname 'CN=Offline patch smoke test' -noprompt
    if ($LASTEXITCODE -ne 0) { throw 'Test signer creation failed.' }
    & $java -Xmx1024m -cp $classpath PatchEngineTestKt $ModuleApk (Join-Path $GameDirectory 'base.apk') (Join-Path $GameDirectory 'split_config.arm64_v8a.apk') (Join-Path $work 'patch-smoke') $keystore
    if ($LASTEXITCODE -ne 0) { throw 'PatchEngineTest failed.' }
}
Write-Output ('Test outputs: ' + $work)
