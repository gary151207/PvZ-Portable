<#
.SYNOPSIS
    Builds the release Android APK (arm64-v8a, bundled game resources) on Windows.

.DESCRIPTION
    Reproduces the Android build from .github\workflows\ci.yml locally:
      1. Build SDL2 as a shared library with the Android NDK.
      2. Configure and build libmain.so with CMake + vcpkg (arm64-android).
      3. Copy and strip the native libraries into android\app\src\main\jniLibs.
      4. Run Gradle assembleRelease, which bundles res\main + res\properties
         into the APK assets.

    Run scripts\setup-android-build.ps1 once beforehand to install the tools.

.PARAMETER ToolsDir
    Directory containing cmake, ninja and gradle (default: E:\opt\dev\tools).

.PARAMETER VcpkgRoot
    vcpkg checkout directory (default: E:\opt\vcpkg).

.PARAMETER SdkDir
    Android SDK directory. Defaults to ANDROID_HOME, ANDROID_SDK_ROOT or
    %LOCALAPPDATA%\Android\Sdk.

.PARAMETER NdkVersion
    Android NDK version installed under <SdkDir>\ndk (default: 27.2.12479018).

.PARAMETER PythonExe
    Python 3.9+ interpreter used by scripts\pak.py. Auto-detected by default.

.PARAMETER JavaHome
    JDK directory for Gradle. Defaults to the JDK 17 installed by the setup script.

.PARAMETER Proxy
    Optional HTTP(S) proxy for vcpkg/Gradle downloads, e.g. http://127.0.0.1:7897.

.PARAMETER Rebuild
    Delete previous native/SDL2 build directories before building.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\build-android.ps1
#>
[CmdletBinding()]
param(
    [string]$ToolsDir = 'E:\opt\dev\tools',
    [string]$VcpkgRoot = 'E:\opt\vcpkg',
    [string]$SdkDir = '',
    [string]$NdkVersion = '27.2.12479018',
    [string]$PythonExe = '',
    [string]$JavaHome = '',
    [string]$Proxy = '',
    [switch]$Rebuild
)

$ErrorActionPreference = 'Stop'

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path

function Write-Step([string]$Message) {
    Write-Host ''
    Write-Host "==> $Message"
}

function Convert-ToUnixPath([string]$Path) {
    return $Path.Replace('\', '/')
}

function Resolve-SdkDirectory {
    param([string]$Explicit)
    $candidates = @()
    if ($Explicit) { $candidates += $Explicit }
    if ($env:ANDROID_HOME) { $candidates += $env:ANDROID_HOME }
    if ($env:ANDROID_SDK_ROOT) { $candidates += $env:ANDROID_SDK_ROOT }
    if ($env:LOCALAPPDATA) { $candidates += (Join-Path $env:LOCALAPPDATA 'Android\Sdk') }
    foreach ($candidate in $candidates) {
        if ($candidate -and (Test-Path -LiteralPath $candidate)) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }
    throw "Android SDK not found. Install Android Studio or pass -SdkDir <path>."
}

function Resolve-ProxyValue {
    param([string]$Explicit)
    if ($Explicit) { return $Explicit }
    foreach ($name in @('HTTPS_PROXY', 'https_proxy', 'HTTP_PROXY', 'http_proxy')) {
        $value = [Environment]::GetEnvironmentVariable($name)
        if ($value) { return $value }
    }
    return ''
}

function Resolve-PythonExe {
    param([string]$Explicit)
    if ($Explicit) {
        if (-not (Test-Path -LiteralPath $Explicit)) {
            throw "Python executable not found: $Explicit"
        }
        return (Resolve-Path -LiteralPath $Explicit).Path
    }
    $pyLauncher = Get-Command py.exe -ErrorAction SilentlyContinue
    if ($pyLauncher) {
        $candidate = $null
        try {
            $candidate = & $pyLauncher.Source -3 -c "import sys; print(sys.executable)" 2>$null
        } catch {
            $candidate = $null
        }
        if ($candidate -and $LASTEXITCODE -eq 0) {
            return $candidate.Trim()
        }
    }
    foreach ($name in @('python3', 'python')) {
        $command = Get-Command $name -ErrorAction SilentlyContinue
        if ($command -and $command.Source) {
            $candidate = $null
            try {
                $candidate = & $command.Source -c "import sys; print(sys.executable)" 2>$null
            } catch {
                $candidate = $null
            }
            if ($LASTEXITCODE -eq 0 -and $candidate) {
                return $candidate.Trim()
            }
        }
    }
    throw "Python 3.9+ was not found. Install Python or pass -PythonExe <path>."
}

function Invoke-Checked {
    param(
        [string]$FilePath,
        [string[]]$Arguments,
        [string]$WorkingDirectory
    )
    Write-Host "> $FilePath $($Arguments -join ' ')"
    Push-Location -LiteralPath $WorkingDirectory
    try {
        & $FilePath @Arguments
        $exitCode = $LASTEXITCODE
    } finally {
        Pop-Location
    }
    if ($exitCode -ne 0) {
        throw "Command failed with exit code ${exitCode}: $FilePath"
    }
}

function Remove-BuildDirectory {
    param([string]$Path)
    if (-not $Path.StartsWith($RepoRoot, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to remove directory outside the repository: $Path"
    }
    if (Test-Path -LiteralPath $Path) {
        Remove-Item -LiteralPath $Path -Recurse -Force
    }
}

# --- Resolve and validate tool paths ------------------------------------
$CMakeExe = Join-Path $ToolsDir 'cmake\bin\cmake.exe'
$NinjaExe = Join-Path $ToolsDir 'ninja\ninja.exe'
$GradleBat = Join-Path $ToolsDir 'gradle\bin\gradle.bat'
$VcpkgExe = Join-Path $VcpkgRoot 'vcpkg.exe'
$VcpkgToolchain = Join-Path $VcpkgRoot 'scripts\buildsystems\vcpkg.cmake'
$Sdl2SourceDir = Join-Path $RepoRoot 'sdl2-src'

$missing = @()
foreach ($required in @($CMakeExe, $NinjaExe, $GradleBat, $VcpkgExe, $VcpkgToolchain)) {
    if (-not (Test-Path -LiteralPath $required)) { $missing += $required }
}
if (-not (Test-Path -LiteralPath (Join-Path $Sdl2SourceDir 'android-project\app\src\main\java'))) {
    $missing += $Sdl2SourceDir
}
if ($missing.Count -gt 0) {
    throw "Missing build tools/sources:`n  - $($missing -join "`n  - ")`nRun scripts\setup-android-build.ps1 first."
}

$SdkDir = Resolve-SdkDirectory $SdkDir
$NdkDir = Join-Path $SdkDir "ndk\$NdkVersion"
if (-not (Test-Path -LiteralPath (Join-Path $NdkDir 'source.properties'))) {
    throw "Android NDK $NdkVersion not found at $NdkDir. Run scripts\setup-android-build.ps1 or pass -NdkVersion."
}
$PythonExe = Resolve-PythonExe $PythonExe
$EffectiveProxy = Resolve-ProxyValue $Proxy

if (-not $JavaHome) { $JavaHome = Join-Path $ToolsDir 'jdk-17' }
$JavaExe = Join-Path $JavaHome 'bin\java.exe'
$JavaRelease = Join-Path $JavaHome 'release'
if (-not (Test-Path -LiteralPath $JavaExe) -or -not (Test-Path -LiteralPath $JavaRelease)) {
    throw "JDK not found at $JavaHome. Run scripts\setup-android-build.ps1 or pass -JavaHome <JDK directory>."
}
$versionLine = Get-Content -LiteralPath $JavaRelease | Where-Object { $_ -match '^JAVA_VERSION="(\d+)' } | Select-Object -First 1
if (-not $versionLine -or $versionLine -notmatch '^JAVA_VERSION="(\d+)' -or [int]$Matches[1] -lt 17 -or [int]$Matches[1] -gt 23) {
    throw "Gradle 8.12 requires a JDK from 17 through 23; check $JavaRelease or pass -JavaHome <JDK directory>."
}
Write-Host "Gradle JDK : $JavaHome (Java $($Matches[1]))"

# Environment used by all child processes (CMake, vcpkg, Ninja, Gradle).
$env:JAVA_HOME = (Resolve-Path -LiteralPath $JavaHome).Path
$env:ANDROID_HOME = $SdkDir
$env:ANDROID_SDK_ROOT = $SdkDir
$env:ANDROID_NDK = $NdkDir
$env:ANDROID_NDK_HOME = $NdkDir
$env:ANDROID_NDK_ROOT = $NdkDir
$env:VCPKG_ROOT = $VcpkgRoot
$env:VCPKG_BINARY_SOURCES = 'clear'
$env:PATH = "$(Join-Path $ToolsDir 'cmake\bin');$(Join-Path $ToolsDir 'ninja');$(Join-Path $ToolsDir 'gradle\bin');$env:PATH"

if ($EffectiveProxy) {
    $env:HTTPS_PROXY = $EffectiveProxy
    $env:HTTP_PROXY = $EffectiveProxy
    try {
        $proxyUri = [Uri]$EffectiveProxy
        if (($proxyUri.Scheme -eq 'http' -or $proxyUri.Scheme -eq 'https') -and $proxyUri.Host -and $proxyUri.Port -gt 0) {
            $gradleProxyArgs = "-Dhttp.proxyHost=$($proxyUri.Host) -Dhttp.proxyPort=$($proxyUri.Port) -Dhttps.proxyHost=$($proxyUri.Host) -Dhttps.proxyPort=$($proxyUri.Port)"
            $existingGradleOpts = @()
            if ($env:GRADLE_OPTS) { $existingGradleOpts += $env:GRADLE_OPTS }
            $existingGradleOpts += $gradleProxyArgs
            $env:GRADLE_OPTS = $existingGradleOpts -join ' '
        }
    } catch {
        Write-Warning "Could not parse proxy '$EffectiveProxy' for Gradle; using environment proxy only."
    }
}

$BuildSdl2Dir = Join-Path $RepoRoot 'build-sdl2-android'
$Sdl2InstallDir = Join-Path $RepoRoot 'sdl2-android'
$BuildNativeDir = Join-Path $RepoRoot 'build-android-arm64-v8a'
$JniLibDir = Join-Path $RepoRoot 'android\app\src\main\jniLibs\arm64-v8a'

$CMakeUnix = Convert-ToUnixPath $CMakeExe
$NdkUnix = Convert-ToUnixPath $NdkDir
$RepoUnix = Convert-ToUnixPath $RepoRoot
$Sdl2SourceUnix = Convert-ToUnixPath $Sdl2SourceDir
$Sdl2InstallUnix = Convert-ToUnixPath $Sdl2InstallDir
$BuildSdl2Unix = Convert-ToUnixPath $BuildSdl2Dir
$BuildNativeUnix = Convert-ToUnixPath $BuildNativeDir
$VcpkgToolchainUnix = Convert-ToUnixPath $VcpkgToolchain

if ($Rebuild) {
    Write-Step "Cleaning previous build directories (-Rebuild)"
    Remove-BuildDirectory $BuildSdl2Dir
    Remove-BuildDirectory $Sdl2InstallDir
    Remove-BuildDirectory $BuildNativeDir
    Remove-BuildDirectory $JniLibDir
}

# --- Build SDL2 shared library ------------------------------------------
Write-Step "Building SDL2 for Android arm64-v8a"
$Sdl2Library = Join-Path $Sdl2InstallDir 'lib\libSDL2.so'
if ($Rebuild -or -not (Test-Path -LiteralPath $Sdl2Library)) {
    Invoke-Checked $CMakeUnix @(
        '-G', 'Ninja',
        '-S', $Sdl2SourceUnix,
        '-B', $BuildSdl2Unix,
        "-DCMAKE_TOOLCHAIN_FILE=$NdkUnix/build/cmake/android.toolchain.cmake",
        '-DANDROID_ABI=arm64-v8a',
        '-DANDROID_PLATFORM=android-28',
        '-DSDL_SHARED=ON',
        '-DSDL_STATIC=OFF',
        '-DCMAKE_BUILD_TYPE=Release',
        "-DCMAKE_INSTALL_PREFIX=$Sdl2InstallUnix"
    ) $RepoRoot
    Invoke-Checked $CMakeUnix @('--build', $BuildSdl2Unix, '--parallel') $RepoRoot
    Invoke-Checked $CMakeUnix @('--install', $BuildSdl2Unix) $RepoRoot
} else {
    Write-Host "SDL2 already built: $Sdl2Library"
}

# --- Build native game library ------------------------------------------
Write-Step "Configuring PvZ-Portable for Android arm64-v8a (vcpkg manifest mode)"
Invoke-Checked $CMakeUnix @(
    '-G', 'Ninja',
    '-S', $RepoUnix,
    '-B', $BuildNativeUnix,
    "-DCMAKE_TOOLCHAIN_FILE=$VcpkgToolchainUnix",
    '-DVCPKG_TARGET_TRIPLET=arm64-android',
    '-DVCPKG_CMAKE_SYSTEM_VERSION=28',
    "-DVCPKG_CHAINLOAD_TOOLCHAIN_FILE=$NdkUnix/build/cmake/android.toolchain.cmake",
    '-DANDROID_ABI=arm64-v8a',
    '-DANDROID_PLATFORM=android-28',
    "-DSDL2_DIR=$Sdl2InstallUnix/lib/cmake/SDL2",
    '-DCMAKE_BUILD_TYPE=Release'
) $RepoRoot

Write-Step "Building libmain.so"
Invoke-Checked $CMakeUnix @('--build', $BuildNativeUnix, '--parallel') $RepoRoot

# --- Stage and strip native libraries -----------------------------------
Write-Step "Collecting native libraries into jniLibs"
New-Item -ItemType Directory -Force -Path $JniLibDir | Out-Null

$MainLibrary = Join-Path $BuildNativeDir 'libmain.so'
if (-not (Test-Path -LiteralPath $MainLibrary)) {
    throw "Native library was not produced: $MainLibrary"
}
Copy-Item -LiteralPath $MainLibrary -Destination $JniLibDir -Force
Copy-Item -LiteralPath $Sdl2Library -Destination $JniLibDir -Force

$VcpkgLibDir = Join-Path $BuildNativeDir 'vcpkg_installed\arm64-android\lib'
if (Test-Path -LiteralPath $VcpkgLibDir) {
    Get-ChildItem -LiteralPath $VcpkgLibDir -Filter '*.so*' -File -ErrorAction SilentlyContinue | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $JniLibDir -Force
    }
}

$StripExe = Join-Path $NdkDir 'toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-strip.exe'
if (-not (Test-Path -LiteralPath $StripExe)) {
    throw "llvm-strip not found in NDK: $StripExe"
}
Get-ChildItem -LiteralPath $JniLibDir -Filter '*.so*' -File | ForEach-Object {
    Invoke-Checked $StripExe @('--strip-unneeded', $_.FullName) $RepoRoot
}

# --- Gradle APK build ----------------------------------------------------
Write-Step "Writing android\local.properties"
$LocalProperties = Join-Path $RepoRoot 'android\local.properties'
$SdkLine = 'sdk.dir=' + (Convert-ToUnixPath $SdkDir)
$OtherLines = @()
if (Test-Path -LiteralPath $LocalProperties) {
    $OtherLines = Get-Content -LiteralPath $LocalProperties | Where-Object { $_ -notmatch '^\s*sdk\.dir\s*=' }
}
Set-Content -LiteralPath $LocalProperties -Value (@($SdkLine) + $OtherLines) -Encoding ASCII

Write-Step "Running Gradle assembleRelease"
Invoke-Checked $GradleBat @(
    'assembleRelease',
    '-PusePrebuiltLibs=true',
    "-PpvzPython=$PythonExe",
    "-PpvzNdkVersion=$NdkVersion",
    '--no-daemon',
    '--console=plain'
) (Join-Path $RepoRoot 'android')

$BuiltApk = Join-Path $RepoRoot 'android\app\build\outputs\apk\release\app-release.apk'
if (-not (Test-Path -LiteralPath $BuiltApk)) {
    throw "APK was not produced: $BuiltApk"
}

$DistDir = Join-Path $RepoRoot 'dist'
New-Item -ItemType Directory -Force -Path $DistDir | Out-Null
$OutputApk = Join-Path $DistDir 'pvz-portable-android-arm64-v8a.apk'
Copy-Item -LiteralPath $BuiltApk -Destination $OutputApk -Force

# --- Sanity-check bundled assets/libs -----------------------------------
Write-Step "Verifying APK contents"
Add-Type -AssemblyName System.IO.Compression.FileSystem
$requiredEntries = @(
    'assets/main.pak',
    'assets/game_resources.version',
    'lib/arm64-v8a/libmain.so',
    'lib/arm64-v8a/libSDL2.so'
)
$zip = [System.IO.Compression.ZipFile]::OpenRead($OutputApk)
try {
    $entryNames = @($zip.Entries | ForEach-Object { $_.FullName })
    foreach ($entry in $requiredEntries) {
        if ($entryNames -notcontains $entry) {
            throw "APK is missing expected entry: $entry"
        }
    }
    $propertyEntries = @($entryNames | Where-Object { $_ -like 'assets/properties/*' })
    if ($propertyEntries.Count -eq 0) {
        throw "APK is missing bundled assets/properties files."
    }
    Write-Host "  assets/main.pak             : present"
    Write-Host "  assets/properties/*         : $($propertyEntries.Count) file(s)"
    Write-Host "  lib/arm64-v8a/*.so          : $($entryNames | Where-Object { $_ -like 'lib/arm64-v8a/*' } | Measure-Object | Select-Object -ExpandProperty Count) file(s)"
} finally {
    $zip.Dispose()
}

$apkSizeMb = [math]::Round((Get-Item -LiteralPath $OutputApk).Length / 1MB, 1)
Write-Host ''
Write-Host "Build succeeded."
Write-Host "APK: $OutputApk ($apkSizeMb MB)"
