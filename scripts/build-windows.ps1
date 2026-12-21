# Configure, build, and test lumibake on Windows.
param(
    [switch]$TestsOnly
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Build = Join-Path $Root "build"

$ffmpegDir = "C:\Users\heavygee\Documents\lumibake-win\ffmpeg-7.1.1\ffmpeg-7.1.1-essentials_build\bin"
if (Test-Path (Join-Path $ffmpegDir "ffmpeg.exe")) {
    $env:Path = "$ffmpegDir;" + $env:Path
    $env:LUMIBAKE_FFMPEG = Join-Path $ffmpegDir "ffmpeg.exe"
    $env:LUMIBAKE_FFPROBE = Join-Path $ffmpegDir "ffprobe.exe"
}

$cmakeArgs = @("-S", $Root, "-B", $Build, "-G", "Visual Studio 18 2026", "-A", "x64")
if ($TestsOnly) {
    $cmakeArgs += "-DLUMIBAKE_BUILD_BAKER=OFF"
} else {
    if (-not $env:PROJECTM4_ROOT) {
        $env:PROJECTM4_ROOT = "C:\Users\heavygee\Documents\lumibake-42-src\projectm-install"
    }
    if (-not $env:FREETYPE_ROOT) {
        $env:FREETYPE_ROOT = "C:\Users\heavygee\Documents\lumibake-win\deps\freetype-install"
    }
    $cmakeArgs += "-DPROJECTM4_ROOT=$($env:PROJECTM4_ROOT)"
    $cmakeArgs += "-DFREETYPE_ROOT=$($env:FREETYPE_ROOT)"
}

cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build $Build --config Release
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
ctest --test-dir $Build -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
