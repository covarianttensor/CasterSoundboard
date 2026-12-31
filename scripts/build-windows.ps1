<#
.SYNOPSIS
    Builds, tests, stages, and packages Caster Soundboard for Windows 64-bit (MSVC + Qt 6.8 + LGPL FFmpeg).
#>
param(
    [string]$BuildDir = "build-win",
    [string]$DistDir = "dist-win",
    [string]$FfmpegZipPath = "",
    [string]$FfmpegUrl = "https://github.com/BtbN/FFmpeg-Builds/releases/download/autobuild-2026-07-31-14-10/ffmpeg-n7.1.5-12-g1fdbca85aa-win64-lgpl-shared-7.1.zip",
    [switch]$SkipTests
)

$ErrorActionPreference = "Stop"

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$BuildPath = if ([System.IO.Path]::IsPathRooted($BuildDir)) { $BuildDir } else { Join-Path $RepoRoot $BuildDir }
$DistPath = if ([System.IO.Path]::IsPathRooted($DistDir)) { $DistDir } else { Join-Path $RepoRoot $DistDir }

# Resolve version from GITHUB_REF_NAME tag or VERSION file
$Version = ""
if ($env:GITHUB_REF_TYPE -eq "tag" -and $env:GITHUB_REF_NAME) {
    $Version = $env:GITHUB_REF_NAME -replace '^v', ''
}
if (-not $Version -and (Test-Path (Join-Path $RepoRoot "VERSION"))) {
    $Version = (Get-Content (Join-Path $RepoRoot "VERSION") -Raw).Trim()
}
if (-not $Version) {
    $Version = "0.0.0-dev"
}

Write-Host "=== Caster Soundboard Windows Build v$Version ===" -ForegroundColor Cyan

# Configure & Build (Release, Ninja)
cmake -S $RepoRoot -B $BuildPath -G Ninja -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)" }

cmake --build $BuildPath --parallel
if ($LASTEXITCODE -ne 0) { throw "CMake build failed ($LASTEXITCODE)" }

if (-not $SkipTests) {
    ctest --test-dir $BuildPath --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw "Unit tests failed ($LASTEXITCODE)" }
}

# Stage fresh portable directory
if (Test-Path $DistPath) {
    Remove-Item -Recurse -Force $DistPath
}
New-Item -ItemType Directory -Force -Path $DistPath | Out-Null

$ExeSrc = Join-Path $BuildPath "bin\CasterSoundboard.exe"
if (-not (Test-Path $ExeSrc)) {
    throw "Built executable not found: $ExeSrc"
}
Copy-Item -Force $ExeSrc (Join-Path $DistPath "CasterSoundboard.exe")

# Run windeployqt
$WinDeployQt = (Get-Command windeployqt.exe -ErrorAction Stop).Source
& $WinDeployQt `
    --qmldir (Join-Path $RepoRoot "src\qml") `
    --no-translations `
    --release `
    (Join-Path $DistPath "CasterSoundboard.exe")
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed ($LASTEXITCODE)" }

# Explicitly copy platforms\qoffscreen.dll (windeployqt omits it) for --headless mode
$QtPaths = (Get-Command qtpaths6.exe -ErrorAction SilentlyContinue)
if (-not $QtPaths) {
    $QtPaths = (Get-Command qtpaths.exe -ErrorAction SilentlyContinue)
}
if ($QtPaths) {
    $PluginsDir = (& $QtPaths.Source --query QT_INSTALL_PLUGINS).Trim()
    $OffscreenSrc = Join-Path $PluginsDir "platforms\qoffscreen.dll"
    if (Test-Path $OffscreenSrc) {
        $PlatformsDst = Join-Path $DistPath "platforms"
        New-Item -ItemType Directory -Force -Path $PlatformsDst | Out-Null
        Copy-Item -Force $OffscreenSrc (Join-Path $PlatformsDst "qoffscreen.dll")
        Write-Host "Bundled platforms\qoffscreen.dll"
    } else {
        Write-Warning "qoffscreen.dll not found at $OffscreenSrc"
    }
} else {
    Write-Warning "qtpaths6 not found; skipped copying qoffscreen.dll"
}

# Bundle LGPL FFmpeg 7.1.5 shared DLLs + ffmpeg.exe (includes libdav1d for AV1 decode)
$TempRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("caster-ffmpeg-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $TempRoot | Out-Null

try {
    $ZipToExtract = $FfmpegZipPath
    if (-not $ZipToExtract -or -not (Test-Path $ZipToExtract)) {
        $ZipToExtract = Join-Path $TempRoot "ffmpeg-lgpl-shared.zip"
        Write-Host "Downloading LGPL FFmpeg 7.1.5 shared build..."
        Invoke-WebRequest -Uri $FfmpegUrl -OutFile $ZipToExtract -UseBasicParsing
    } else {
        Write-Host "Using cached FFmpeg archive: $ZipToExtract"
    }

    $ExtractDir = Join-Path $TempRoot "extracted"
    Expand-Archive -Path $ZipToExtract -DestinationPath $ExtractDir -Force

    $FfmpegRoot = Get-ChildItem -Path $ExtractDir -Directory | Select-Object -First 1
    if (-not $FfmpegRoot) {
        throw "Extracted FFmpeg archive was empty."
    }
    $FfmpegBin = Join-Path $FfmpegRoot.FullName "bin"
    $RequiredFiles = @(
        "avcodec-61.dll",
        "avformat-61.dll",
        "avutil-59.dll",
        "swresample-5.dll",
        "swscale-8.dll",
        "avdevice-61.dll",
        "avfilter-10.dll",
        "ffmpeg.exe"
    )
    foreach ($f in $RequiredFiles) {
        $src = Join-Path $FfmpegBin $f
        if (-not (Test-Path $src)) {
            throw "Missing required LGPL FFmpeg file: $src"
        }
        Copy-Item -Force $src (Join-Path $DistPath $f)
    }

    $LicenseCandidates = @("LICENSE.txt", "LICENSE")
    foreach ($lic in $LicenseCandidates) {
        $licSrc = Join-Path $FfmpegRoot.FullName $lic
        if (Test-Path $licSrc) {
            Copy-Item -Force $licSrc (Join-Path $DistPath "FFMPEG-LICENSE-LGPL.txt")
            break
        }
    }
}
finally {
    if (Test-Path $TempRoot) {
        Remove-Item -Recurse -Force $TempRoot -ErrorAction SilentlyContinue
    }
}

# Bundle LGPL-3.0 / GPL-3.0 / Third-Party compliance notices & exact FFmpeg build info
Copy-Item -Force (Join-Path $RepoRoot "LICENSE") (Join-Path $DistPath "LICENSE.txt")
Copy-Item -Force (Join-Path $RepoRoot "COPYING.GPLv3") (Join-Path $DistPath "COPYING.GPLv3.txt")
Copy-Item -Force (Join-Path $RepoRoot "dist\windows\THIRD-PARTY-NOTICES.txt") (Join-Path $DistPath "THIRD-PARTY-NOTICES.txt")

$FfmpegExe = Join-Path $DistPath "ffmpeg.exe"
$FfmpegVersionOutput = (& $FfmpegExe -version 2>&1) | Out-String
$BuildInfoContent = @(
    "Bundled FFmpeg Build Provenance",
    "===============================",
    "Download URL: $FfmpegUrl",
    "",
    'Verbatim ffmpeg.exe -version output:',
    "--------------------------------------",
    $FfmpegVersionOutput.TrimEnd()
) -join "`r`n"
Set-Content -Path (Join-Path $DistPath "FFMPEG-BUILD-INFO.txt") -Value $BuildInfoContent -Encoding UTF8

$ComplianceFiles = @(
    "LICENSE.txt",
    "COPYING.GPLv3.txt",
    "THIRD-PARTY-NOTICES.txt",
    "FFMPEG-LICENSE-LGPL.txt",
    "FFMPEG-BUILD-INFO.txt"
)
foreach ($cf in $ComplianceFiles) {
    $cfPath = Join-Path $DistPath $cf
    if (-not (Test-Path $cfPath)) {
        throw "Missing required license compliance file: $cfPath"
    }
}
Write-Host "Bundled all $($ComplianceFiles.Count) LGPL/third-party compliance files"

# Create portable zip archive
$ZipOut = Join-Path $RepoRoot "CasterSoundboard-$Version-win64-portable.zip"
if (Test-Path $ZipOut) {
    Remove-Item -Force $ZipOut
}
Compress-Archive -Path (Join-Path $DistPath "*") -DestinationPath $ZipOut -CompressionLevel Optimal

$SizeMB = [Math]::Round((Get-Item $ZipOut).Length / 1MB, 1)
Write-Host "Created portable package: $ZipOut ($SizeMB MB)" -ForegroundColor Green
