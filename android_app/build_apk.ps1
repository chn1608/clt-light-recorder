# 手动构建 APK（无需 Gradle/Android Studio）
# 用法：.\build_apk.ps1 [-BuildDir C:\LRBuild]
param([string]$BuildDir = "")
$ErrorActionPreference = "Stop"

$sdk = $env:ANDROID_SDK_ROOT
$jdk = $env:JAVA_HOME
if ([string]::IsNullOrWhiteSpace($sdk)) { throw "Set ANDROID_SDK_ROOT to the Android SDK directory." }
if ([string]::IsNullOrWhiteSpace($jdk)) { throw "Set JAVA_HOME to a JDK 17 directory." }
$bt  = Join-Path $sdk "build-tools\35.0.0"
$jar = Join-Path $sdk "platforms\android-35\android.jar"

$env:JAVA_HOME = $jdk
$env:PATH = "$jdk\bin;$env:PATH"

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $here

if (!(Test-Path $jar)) { throw "Android platform 35 not found: $jar" }
if (!(Test-Path $bt)) { throw "Build tools 35 not found: $bt" }

if ($BuildDir -ne "") { $out = $BuildDir } else { $out = Join-Path $here "build" }
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
New-Item -ItemType Directory -Path $out | Out-Null
New-Item -ItemType Directory -Path "$out\classes" | Out-Null
New-Item -ItemType Directory -Path "$out\dex" | Out-Null

# 1. resources
& "$bt\aapt2.exe" compile --dir "$here\res" -o "$out\compiled.zip"
if ($LASTEXITCODE -ne 0) { throw "aapt2 compile failed" }

# 2. link manifest/resources
& "$bt\aapt2.exe" link -o "$out\unsigned.apk" -I $jar `
    --manifest "$here\AndroidManifest.xml" -R "$out\compiled.zip" `
    --auto-add-overlay --min-sdk-version 26 --target-sdk-version 35
if ($LASTEXITCODE -ne 0) { throw "aapt2 link failed" }

# 3. javac
$src = Get-ChildItem "$here\src" -Recurse -Filter *.java | ForEach-Object { $_.FullName }
& "$jdk\bin\javac.exe" -encoding UTF-8 -source 8 -target 8 `
    -bootclasspath "$jar;$bt\core-lambda-stubs.jar" -d "$out\classes" $src
if ($LASTEXITCODE -ne 0) { throw "javac failed" }

# 4. d8 -> classes.dex
$classes = Get-ChildItem "$out\classes" -Recurse -Filter *.class | ForEach-Object { $_.FullName }
& "$bt\d8.bat" --lib $jar --min-api 26 --output "$out\dex" $classes
if ($LASTEXITCODE -ne 0) { throw "d8 failed" }

# 5. put classes.dex into APK
Copy-Item "$out\unsigned.apk" "$out\withdex.apk" -Force
& "$jdk\bin\jar.exe" uf "$out\withdex.apk" -C "$out\dex" classes.dex
if ($LASTEXITCODE -ne 0) { throw "jar update failed" }

# 6. zipalign
& "$bt\zipalign.exe" -f 4 "$out\withdex.apk" "$out\aligned.apk"
if ($LASTEXITCODE -ne 0) { throw "zipalign failed" }

# 7. debug keystore + sign
$ks = Join-Path $out "debug.keystore"
if (!(Test-Path $ks)) {
    & "$jdk\bin\keytool.exe" -genkeypair -keystore $ks -alias androiddebugkey `
        -storepass android -keypass android -keyalg RSA -keysize 2048 -validity 10000 `
        -dname "CN=Android Debug,O=Android,C=US"
    if ($LASTEXITCODE -ne 0) { throw "keytool failed" }
}

& "$bt\apksigner.bat" sign --ks $ks --ks-pass pass:android --key-pass pass:android `
    --out "$out\LightRecorderRemote.apk" "$out\aligned.apk"
if ($LASTEXITCODE -ne 0) { throw "apksigner failed" }

Write-Host "APK: $out\LightRecorderRemote.apk"
Get-Item "$out\LightRecorderRemote.apk" | Select-Object Name, Length, LastWriteTime
