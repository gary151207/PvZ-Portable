<#
.SYNOPSIS
    Downloads and configures the Windows toolchain for building the Android APK.

.DESCRIPTION
    Installs JDK 17, CMake, Ninja, Gradle, the Android NDK, vcpkg and the SDL2 source
    tree used by the Android build. Existing installations are reused, so the
    script can be run again safely.

    The script only prepares tools; it does not build the APK. Run
    scripts\build-android.ps1 afterwards.

.PARAMETER ToolsDir
    Directory for CMake, Ninja and Gradle (default: E:\opt\dev\tools).

.PARAMETER VcpkgRoot
    Directory for the vcpkg checkout (default: E:\opt\vcpkg).

.PARAMETER SdkDir
    Android SDK directory. Defaults to ANDROID_HOME, ANDROID_SDK_ROOT or
    %LOCALAPPDATA%\Android\Sdk.

.PARAMETER NdkVersion
    Android NDK version to install (default: 27.2.12479018, NDK r27c).

.PARAMETER Proxy
    HTTP(S) proxy for downloads and git, e.g. http://127.0.0.1:7897.
    Defaults to HTTPS_PROXY / HTTP_PROXY from the environment.

.PARAMETER GithubMirror
    Optional prefix for GitHub URLs, e.g. https://gh-proxy.com/.

.PARAMETER PersistEnv
    Write ANDROID_HOME, ANDROID_NDK_HOME, VCPKG_ROOT and PATH entries to the
    user environment. scripts\build-android.ps1 does not require this.

.PARAMETER Force
    Re-download and replace tools even when they already exist.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\setup-android-build.ps1 -Proxy http://127.0.0.1:7897
#>
[CmdletBinding()]
param(
    [string]$ToolsDir = 'E:\opt\dev\tools',
    [string]$VcpkgRoot = 'E:\opt\vcpkg',
    [string]$SdkDir = '',
    [string]$NdkVersion = '27.2.12479018',
    [string]$Proxy = '',
    [string]$GithubMirror = '',
    [switch]$PersistEnv,
    [switch]$Force
)

$ErrorActionPreference = 'Stop'

$CMakeVersion = '3.31.6'
$NinjaVersion = '1.12.1'
$GradleVersion = '8.12'
$Sdl2Version = '2.32.10'

$NdkReleases = @{
    '27.2.12479018' = @{ Zip = 'android-ndk-r27c-windows.zip'; Dir = 'android-ndk-r27c' }
    '27.0.12077973' = @{ Zip = 'android-ndk-r27-windows.zip'; Dir = 'android-ndk-r27' }
}

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$Sdl2Dir = Join-Path $RepoRoot 'sdl2-src'

function Write-Step([string]$Message) {
    Write-Host ''
    Write-Host "==> $Message"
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
            $resolved = (Resolve-Path -LiteralPath $candidate).Path
            if (Test-Path -LiteralPath (Join-Path $resolved 'platforms')) {
                return $resolved
            }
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
    throw "Python 3.9+ was not found. Install Python or pass it via the build script -PythonExe."
}

$EffectiveProxy = Resolve-ProxyValue $Proxy
if ($EffectiveProxy) {
    $env:HTTPS_PROXY = $EffectiveProxy
    $env:HTTP_PROXY = $EffectiveProxy
}

if (-not (Get-Command git.exe -ErrorAction SilentlyContinue)) {
    throw "git was not found in PATH."
}
$PythonExe = Resolve-PythonExe ''
$PythonVersion = & $PythonExe -c "import sys; print('%d.%d' % sys.version_info[:2])"
if ([version]$PythonVersion -lt [version]'3.9') {
    throw "Python 3.9+ is required; found $PythonVersion at $PythonExe"
}
$SdkDir = Resolve-SdkDirectory $SdkDir

if (-not $NdkReleases.ContainsKey($NdkVersion)) {
    $known = ($NdkReleases.Keys | Sort-Object) -join ', '
    throw "Unsupported -NdkVersion '$NdkVersion'. Known versions: $known"
}
$NdkRelease = $NdkReleases[$NdkVersion]

$DownloadsDir = Join-Path $ToolsDir 'downloads'
New-Item -ItemType Directory -Force -Path $ToolsDir | Out-Null
New-Item -ItemType Directory -Force -Path $DownloadsDir | Out-Null

function Invoke-Download {
    param([string]$Url, [string]$OutFile)
    Write-Host "Downloading $Url"
    $curl = Get-Command curl.exe -ErrorAction SilentlyContinue
    if ($curl) {
        $curlArgs = @('--fail', '--location', '--retry', '3', '--connect-timeout', '30', '--output', $OutFile)
        if ($EffectiveProxy) { $curlArgs += @('--proxy', $EffectiveProxy) }
        $curlArgs += $Url
        & $curl.Source @curlArgs
        if ($LASTEXITCODE -ne 0) {
            Remove-Item -LiteralPath $OutFile -Force -ErrorAction SilentlyContinue
            throw "Download failed: $Url"
        }
    } else {
        if ($EffectiveProxy) {
            Invoke-WebRequest -Uri $Url -OutFile $OutFile -Proxy $EffectiveProxy -UseBasicParsing
        } else {
            Invoke-WebRequest -Uri $Url -OutFile $OutFile -UseBasicParsing
        }
    }
}

function Invoke-DownloadFallback {
    param([string[]]$Urls, [string]$OutFile)
    $lastError = $null
    foreach ($url in $Urls) {
        try {
            Invoke-Download $url $OutFile
            return
        } catch {
            $lastError = $_
            Write-Warning $_.Exception.Message
        }
    }
    throw "All download sources failed for $OutFile. Last error: $($lastError.Exception.Message)"
}

function Get-GitHubUrl {
    param([string]$Url)
    if ($GithubMirror) {
        return ($GithubMirror.TrimEnd('/') + '/' + $Url)
    }
    return $Url
}

function Expand-ZipArchive {
    param([string]$ZipPath, [string]$Destination)
    New-Item -ItemType Directory -Force -Path $Destination | Out-Null
    $tar = Get-Command tar.exe -ErrorAction SilentlyContinue
    if ($tar) {
        & $tar.Source -xf $ZipPath -C $Destination
        if ($LASTEXITCODE -ne 0) {
            throw "Failed to extract $ZipPath"
        }
    } else {
        Expand-Archive -LiteralPath $ZipPath -DestinationPath $Destination -Force
    }
}

function Remove-DirectoryIfExists {
    param([string]$Path)
    if (Test-Path -LiteralPath $Path) {
        Remove-Item -LiteralPath $Path -Recurse -Force
    }
}

function Set-LocalProperties {
    param([string]$SdkPath)
    $localProperties = Join-Path $RepoRoot 'android\local.properties'
    $sdkLine = 'sdk.dir=' + $SdkPath.Replace('\', '/')
    $otherLines = @()
    if (Test-Path -LiteralPath $localProperties) {
        $otherLines = Get-Content -LiteralPath $localProperties | Where-Object { $_ -notmatch '^\s*sdk\.dir\s*=' }
    }
    Set-Content -LiteralPath $localProperties -Value (@($sdkLine) + $otherLines) -Encoding ASCII
}

Write-Step "Checking basic tools"
Write-Host "Repository : $RepoRoot"
Write-Host "Tools dir  : $ToolsDir"
Write-Host "Android SDK: $SdkDir"
Write-Host "Python     : $PythonExe ($PythonVersion)"
if ($EffectiveProxy) { Write-Host "Proxy      : $EffectiveProxy" }

# --- JDK -----------------------------------------------------------------
$JdkDir = Join-Path $ToolsDir 'jdk-17'
$JdkExe = Join-Path $JdkDir 'bin\java.exe'
Write-Step 'JDK 17'
if ($Force -or -not (Test-Path -LiteralPath $JdkExe)) {
    $archive = Join-Path $DownloadsDir 'jdk-17-windows-x64.zip'
    Invoke-DownloadFallback @('https://api.adoptium.net/v3/binary/latest/17/ga/windows/x64/jdk/hotspot/normal/eclipse') $archive
    $extractDir = Join-Path $ToolsDir 'extract-jdk-17'
    Remove-DirectoryIfExists $extractDir
    Expand-ZipArchive $archive $extractDir
    $sourceDir = Get-ChildItem -LiteralPath $extractDir -Directory | Where-Object {
        Test-Path -LiteralPath (Join-Path $_.FullName 'bin\java.exe')
    } | Select-Object -First 1
    if (-not $sourceDir) { throw 'Unexpected JDK archive layout: bin\java.exe not found.' }
    Remove-DirectoryIfExists $JdkDir
    Move-Item -LiteralPath $sourceDir.FullName -Destination $JdkDir
    Remove-DirectoryIfExists $extractDir
    Remove-Item -LiteralPath $archive -Force
} else {
    Write-Host "Already installed: $JdkExe"
}
$env:JAVA_HOME = $JdkDir

# --- CMake ---------------------------------------------------------------
$CMakeDir = Join-Path $ToolsDir 'cmake'
$CMakeExe = Join-Path $CMakeDir 'bin\cmake.exe'
Write-Step "CMake $CMakeVersion"
if ($Force -or -not (Test-Path -LiteralPath $CMakeExe)) {
    $archive = Join-Path $DownloadsDir "cmake-$CMakeVersion-windows-x86_64.zip"
    $url = Get-GitHubUrl "https://github.com/Kitware/CMake/releases/download/v$CMakeVersion/cmake-$CMakeVersion-windows-x86_64.zip"
    Invoke-DownloadFallback @($url) $archive
    $extractDir = Join-Path $ToolsDir 'extract-cmake'
    Remove-DirectoryIfExists $extractDir
    Expand-ZipArchive $archive $extractDir
    $sourceDir = Join-Path $extractDir "cmake-$CMakeVersion-windows-x86_64"
    if (-not (Test-Path -LiteralPath $sourceDir)) {
        throw "Unexpected CMake archive layout: $sourceDir not found"
    }
    Remove-DirectoryIfExists $CMakeDir
    Move-Item -LiteralPath $sourceDir -Destination $CMakeDir
    Remove-DirectoryIfExists $extractDir
    Remove-Item -LiteralPath $archive -Force
} else {
    Write-Host "Already installed: $CMakeExe"
}

# --- Ninja ---------------------------------------------------------------
$NinjaDir = Join-Path $ToolsDir 'ninja'
$NinjaExe = Join-Path $NinjaDir 'ninja.exe'
Write-Step "Ninja $NinjaVersion"
if ($Force -or -not (Test-Path -LiteralPath $NinjaExe)) {
    $archive = Join-Path $DownloadsDir "ninja-$NinjaVersion-win.zip"
    $url = Get-GitHubUrl "https://github.com/ninja-build/ninja/releases/download/v$NinjaVersion/ninja-win.zip"
    Invoke-DownloadFallback @($url) $archive
    $extractDir = Join-Path $ToolsDir 'extract-ninja'
    Remove-DirectoryIfExists $extractDir
    Expand-ZipArchive $archive $extractDir
    $sourceExe = Join-Path $extractDir 'ninja.exe'
    if (-not (Test-Path -LiteralPath $sourceExe)) {
        throw "Unexpected Ninja archive layout: ninja.exe not found"
    }
    New-Item -ItemType Directory -Force -Path $NinjaDir | Out-Null
    Copy-Item -LiteralPath $sourceExe -Destination $NinjaExe -Force
    Remove-DirectoryIfExists $extractDir
    Remove-Item -LiteralPath $archive -Force
} else {
    Write-Host "Already installed: $NinjaExe"
}

# --- Gradle --------------------------------------------------------------
$GradleDir = Join-Path $ToolsDir 'gradle'
$GradleBat = Join-Path $GradleDir 'bin\gradle.bat'
Write-Step "Gradle $GradleVersion"
if ($Force -or -not (Test-Path -LiteralPath $GradleBat)) {
    $archive = Join-Path $DownloadsDir "gradle-$GradleVersion-bin.zip"
    $urls = @(
        "https://mirrors.cloud.tencent.com/gradle/gradle-$GradleVersion-bin.zip",
        "https://services.gradle.org/distributions/gradle-$GradleVersion-bin.zip"
    )
    Invoke-DownloadFallback $urls $archive
    $extractDir = Join-Path $ToolsDir 'extract-gradle'
    Remove-DirectoryIfExists $extractDir
    Expand-ZipArchive $archive $extractDir
    $sourceDir = Join-Path $extractDir "gradle-$GradleVersion"
    if (-not (Test-Path -LiteralPath $sourceDir)) {
        throw "Unexpected Gradle archive layout: $sourceDir not found"
    }
    Remove-DirectoryIfExists $GradleDir
    Move-Item -LiteralPath $sourceDir -Destination $GradleDir
    Remove-DirectoryIfExists $extractDir
    Remove-Item -LiteralPath $archive -Force
} else {
    Write-Host "Already installed: $GradleBat"
}

# --- Android NDK ---------------------------------------------------------
$NdkDir = Join-Path $SdkDir "ndk\$NdkVersion"
$NdkProperties = Join-Path $NdkDir 'source.properties'
Write-Step "Android NDK $NdkVersion"
if ($Force -or -not (Test-Path -LiteralPath $NdkProperties)) {
    $archive = Join-Path $DownloadsDir $NdkRelease.Zip
    $urls = @(
        "https://mirrors.cloud.tencent.com/AndroidSDK/$($NdkRelease.Zip)",
        "https://dl.google.com/android/repository/$($NdkRelease.Zip)"
    )
    Invoke-DownloadFallback $urls $archive
    $extractDir = Join-Path $ToolsDir 'extract-ndk'
    Remove-DirectoryIfExists $extractDir
    Expand-ZipArchive $archive $extractDir
    $sourceDir = Join-Path $extractDir $NdkRelease.Dir
    if (-not (Test-Path -LiteralPath $sourceDir)) {
        throw "Unexpected NDK archive layout: $sourceDir not found"
    }
    $ndkParent = Join-Path $SdkDir 'ndk'
    New-Item -ItemType Directory -Force -Path $ndkParent | Out-Null
    Remove-DirectoryIfExists $NdkDir
    Move-Item -LiteralPath $sourceDir -Destination $NdkDir
    Remove-DirectoryIfExists $extractDir
    Remove-Item -LiteralPath $archive -Force
} else {
    Write-Host "Already installed: $NdkDir"
}

# --- vcpkg ---------------------------------------------------------------
Write-Step "vcpkg"
$VcpkgExe = Join-Path $VcpkgRoot 'vcpkg.exe'
$VcpkgConfig = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $RepoRoot 'vcpkg-configuration.json') | ConvertFrom-Json
$Baseline = $VcpkgConfig.'default-registry'.baseline
if (-not (Test-Path -LiteralPath (Join-Path $VcpkgRoot '.git'))) {
    if (Test-Path -LiteralPath $VcpkgRoot) {
        throw "$VcpkgRoot exists but is not a git checkout. Remove it or pass another -VcpkgRoot."
    }
    $vcpkgParent = Split-Path -Parent $VcpkgRoot
    if ($vcpkgParent) { New-Item -ItemType Directory -Force -Path $vcpkgParent | Out-Null }
    & git clone --depth 1 https://github.com/microsoft/vcpkg.git $VcpkgRoot
    if ($LASTEXITCODE -ne 0) { throw "Failed to clone vcpkg into $VcpkgRoot" }
}
$hasBaseline = $false
try {
    & git -C $VcpkgRoot cat-file -e "$Baseline^{commit}" 2>$null
    $hasBaseline = ($LASTEXITCODE -eq 0)
} catch {
    $hasBaseline = $false
}
if (-not $hasBaseline) {
    Write-Host "Fetching vcpkg baseline $Baseline"
    & git -C $VcpkgRoot fetch --depth 1 origin $Baseline
    if ($LASTEXITCODE -ne 0) { throw "Failed to fetch vcpkg baseline $Baseline" }
}
if ($Force -or -not (Test-Path -LiteralPath $VcpkgExe)) {
    $bootstrap = Join-Path $VcpkgRoot 'bootstrap-vcpkg.bat'
    if (-not (Test-Path -LiteralPath $bootstrap)) {
        throw "bootstrap-vcpkg.bat not found in $VcpkgRoot"
    }
    & $bootstrap -disableMetrics
    if ($LASTEXITCODE -ne 0) { throw "vcpkg bootstrap failed" }
} else {
    Write-Host "Already bootstrapped: $VcpkgExe"
}

# --- SDL2 source ---------------------------------------------------------
$Sdl2JavaDir = Join-Path $Sdl2Dir 'android-project\app\src\main\java'
Write-Step "SDL2 $Sdl2Version source"
if ($Force -or -not (Test-Path -LiteralPath $Sdl2JavaDir)) {
    $archive = Join-Path $DownloadsDir "SDL-$Sdl2Version.tar.gz"
    if ($GithubMirror) {
        $codeloadUrl = $GithubMirror.TrimEnd('/') + "/https://github.com/libsdl-org/SDL/archive/refs/tags/release-$Sdl2Version.tar.gz"
    } else {
        $codeloadUrl = "https://codeload.github.com/libsdl-org/SDL/tar.gz/refs/tags/release-$Sdl2Version"
    }
    $urls = @($codeloadUrl, "https://www.libsdl.org/release/SDL2-$Sdl2Version.tar.gz")
    Invoke-DownloadFallback $urls $archive

    $tar = Get-Command tar.exe -ErrorAction SilentlyContinue
    if (-not $tar) { throw "tar.exe is required to extract the SDL2 source archive." }
    $extractDir = Join-Path $ToolsDir 'extract-sdl2'
    Remove-DirectoryIfExists $extractDir
    New-Item -ItemType Directory -Force -Path $extractDir | Out-Null
    # These legacy Ant project entries are symlinks; creating them can fail on Windows.
    & $tar.Source -xzf $archive -C $extractDir `
        --exclude '*/android-project-ant/AndroidManifest.xml' `
        --exclude '*/android-project-ant/src'
    if ($LASTEXITCODE -ne 0) { throw "Failed to extract $archive" }
    $sourceDir = Get-ChildItem -LiteralPath $extractDir -Directory | Select-Object -First 1
    if (-not $sourceDir) { throw "SDL2 archive did not contain a source directory." }
    Remove-DirectoryIfExists $Sdl2Dir
    Move-Item -LiteralPath $sourceDir.FullName -Destination $Sdl2Dir
    Remove-DirectoryIfExists $extractDir
    Remove-Item -LiteralPath $archive -Force
} else {
    Write-Host "Already present: $Sdl2Dir"
}

# --- Local SDK path ------------------------------------------------------
Set-LocalProperties $SdkDir

# --- Optional persisted environment -------------------------------------
$PathAdditions = @(
    (Join-Path $CMakeDir 'bin'),
    $NinjaDir,
    (Join-Path $GradleDir 'bin')
)
if ($PersistEnv) {
    Write-Step "Persisting user environment variables"
    [Environment]::SetEnvironmentVariable('ANDROID_HOME', $SdkDir, 'User')
    [Environment]::SetEnvironmentVariable('ANDROID_SDK_ROOT', $SdkDir, 'User')
    [Environment]::SetEnvironmentVariable('ANDROID_NDK_HOME', $NdkDir, 'User')
    [Environment]::SetEnvironmentVariable('ANDROID_NDK_ROOT', $NdkDir, 'User')
    [Environment]::SetEnvironmentVariable('VCPKG_ROOT', $VcpkgRoot, 'User')
    $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    $entries = @()
    if ($userPath) { $entries = $userPath.Split(';') | Where-Object { $_ } }
    foreach ($addition in $PathAdditions) {
        if ($entries -notcontains $addition) { $entries += $addition }
    }
    [Environment]::SetEnvironmentVariable('Path', ($entries -join ';'), 'User')
    Write-Host "User environment updated. Open a new terminal to use it."
}

# --- Summary -------------------------------------------------------------
Write-Step "Tool versions"
& $CMakeExe --version | Select-Object -First 1
& $NinjaExe --version
& $GradleBat --version | Select-String -Pattern '^Gradle '
Select-String -LiteralPath $NdkProperties -Pattern '^Pkg\.Revision' | ForEach-Object { $_.Line }
& $VcpkgExe version | Select-Object -First 1

$buildScript = Join-Path $PSScriptRoot 'build-android.ps1'
Write-Host ''
Write-Host "Android build toolchain is ready."
Write-Host "Next: powershell -ExecutionPolicy Bypass -File `"$buildScript`""
if ($EffectiveProxy) {
    Write-Host "Add -Proxy $EffectiveProxy if vcpkg or Gradle needs to download more packages."
}
