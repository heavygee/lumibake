# Build projectM 4.2, FreeType, and lumibake.exe on GitHub-hosted windows-latest.
param(
    [string]$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path,
    [string]$WorkRoot = ""
)

$ErrorActionPreference = "Stop"
if (-not $WorkRoot) { $WorkRoot = Join-Path $RepoRoot "artifacts\windows-deps" }
New-Item -ItemType Directory -Force -Path $WorkRoot | Out-Null

$ProjectMSha = "569b46e305eeb7c4c23ba09cd24a471c1e940d90"
$ProjectMSrc = Join-Path $WorkRoot "projectm"
$ProjectMInstall = Join-Path $WorkRoot "projectm-install"
$FreetypePrefix = Join-Path $WorkRoot "freetype"

function Invoke-Checked([string]$File, [string[]]$ArgList) {
    & $File @ArgList
    if ($LASTEXITCODE -ne 0) { throw "$File failed ($LASTEXITCODE)" }
}

function Save-HashedDownload([string]$Url, [string]$Dest, [string]$Sha512) {
    $want = $Sha512.ToLowerInvariant()
    if (Test-Path $Dest) {
        $got = (Get-FileHash $Dest -Algorithm SHA512).Hash.ToLowerInvariant()
        if ($got -eq $want) { return }
        Remove-Item $Dest -Force
    }
    New-Item -ItemType Directory -Force -Path (Split-Path $Dest) | Out-Null
    $partial = "$Dest.partial"
    for ($attempt = 1; $attempt -le 8; $attempt++) {
        try {
            if (Test-Path $partial) { Remove-Item $partial -Force }
            Invoke-WebRequest -Uri $Url -OutFile $partial -UseBasicParsing
            $got = (Get-FileHash $partial -Algorithm SHA512).Hash.ToLowerInvariant()
            if ($got -ne $want) { throw "hash mismatch $got" }
            Move-Item $partial $Dest -Force
            return
        } catch {
            Write-Host "download attempt $attempt failed for $Url : $_"
            Start-Sleep -Seconds ([Math]::Min(30, $attempt * $attempt * 2))
        }
    }
    throw "download failed after retries: $Url"
}

if (-not (Test-Path (Join-Path $ProjectMInstall "include\projectM-4\projectM.h"))) {
    if (-not (Test-Path (Join-Path $ProjectMSrc ".git"))) {
        Invoke-Checked git @("clone", "--recursive", "https://github.com/projectM-visualizer/projectm.git", $ProjectMSrc)
    }
    Invoke-Checked git @("-C", $ProjectMSrc, "fetch", "--depth", "1", "origin", $ProjectMSha)
    Invoke-Checked git @("-C", $ProjectMSrc, "checkout", "--force", $ProjectMSha)
    Invoke-Checked git @("-C", $ProjectMSrc, "submodule", "update", "--init", "--recursive")
    $pmBuild = Join-Path $ProjectMSrc "build"
    Invoke-Checked cmake @(
        "-S", $ProjectMSrc, "-B", $pmBuild,
        "-G", "Visual Studio 18 2026", "-A", "x64",
        "-DCMAKE_INSTALL_PREFIX=$ProjectMInstall",
        "-DENABLE_SDL_UI=OFF",
        "-DBUILD_TESTING=OFF"
    )
    Invoke-Checked cmake @("--build", $pmBuild, "--config", "Release")
    Invoke-Checked cmake @("--install", $pmBuild, "--config", "Release")
}

if (-not (Test-Path (Join-Path $FreetypePrefix "include\freetype2\ft2build.h")) -and
    -not (Test-Path (Join-Path $FreetypePrefix "include\ft2build.h"))) {
    $vcpkg = $env:VCPKG_ROOT
    if (-not $vcpkg) { $vcpkg = "C:\vcpkg" }
    if (-not (Test-Path (Join-Path $vcpkg "vcpkg.exe"))) {
        throw "vcpkg missing at $vcpkg"
    }
    $ftName = "freetype-freetype-VER-2-15-0.tar.gz"
    $ftUrl = "https://gitlab.freedesktop.org/freetype/freetype/-/archive/VER-2-15-0/freetype-VER-2-15-0.tar.gz"
    $ftSha = "ee8e234a8cf13b89698480e4805516ace966d94ffa8054825ba3bc3f28069fba51a7939b7ec3e99ec6cbb18519be5b74840f16faefcf58eff24911f777866905"
    $vendoredTar = Join-Path $RepoRoot "packaging\$ftName"
    $cachedTar = Join-Path $WorkRoot $ftName
    if (Test-Path $vendoredTar) {
        $got = (Get-FileHash $vendoredTar -Algorithm SHA512).Hash.ToLowerInvariant()
        if ($got -ne $ftSha) { throw "vendored FreeType source hash mismatch: $got" }
        Copy-Item $vendoredTar $cachedTar -Force
    } else {
        Save-HashedDownload $ftUrl $cachedTar $ftSha
    }
    $vcpkgDownloads = Join-Path $vcpkg "downloads"
    New-Item -ItemType Directory -Force -Path $vcpkgDownloads | Out-Null
    Copy-Item $cachedTar (Join-Path $vcpkgDownloads $ftName) -Force
    $installedOk = $false
    for ($attempt = 1; $attempt -le 4; $attempt++) {
        & (Join-Path $vcpkg "vcpkg.exe") @("install", "freetype:x64-windows")
        if ($LASTEXITCODE -eq 0) { $installedOk = $true; break }
        Write-Host "vcpkg install freetype attempt $attempt failed ($LASTEXITCODE)"
        Start-Sleep -Seconds (5 * $attempt)
    }
    if (-not $installedOk) { throw "vcpkg install freetype:x64-windows failed" }
    $installed = Join-Path $vcpkg "installed\x64-windows"
    New-Item -ItemType Directory -Force -Path $FreetypePrefix | Out-Null
    Copy-Item (Join-Path $installed "include") (Join-Path $FreetypePrefix "include") -Recurse -Force
    New-Item -ItemType Directory -Force -Path (Join-Path $FreetypePrefix "lib") | Out-Null
    Copy-Item (Join-Path $installed "lib\freetype.lib") (Join-Path $FreetypePrefix "lib\freetype.lib") -Force
    $dll = Join-Path $installed "bin\freetype.dll"
    if (Test-Path $dll) {
        New-Item -ItemType Directory -Force -Path (Join-Path $FreetypePrefix "bin") | Out-Null
        Copy-Item $dll (Join-Path $FreetypePrefix "bin\freetype.dll") -Force
    }
    foreach ($name in @("libz.dll", "zlib1.dll", "bz2.dll", "libbz2.dll", "libpng16.dll", "brotlidec.dll", "brotlicommon.dll")) {
        $src = Join-Path $installed "bin\$name"
        if (Test-Path $src) {
            New-Item -ItemType Directory -Force -Path (Join-Path $FreetypePrefix "bin") | Out-Null
            Copy-Item $src (Join-Path $FreetypePrefix "bin\$name") -Force
        }
    }
}

$env:PROJECTM4_ROOT = $ProjectMInstall
$env:FREETYPE_ROOT = $FreetypePrefix
$build = Join-Path $RepoRoot "build"
Invoke-Checked cmake @(
    "-S", $RepoRoot, "-B", $build,
    "-G", "Visual Studio 18 2026", "-A", "x64",
    "-DPROJECTM4_ROOT=$ProjectMInstall",
    "-DFREETYPE_ROOT=$FreetypePrefix"
)
Invoke-Checked cmake @("--build", $build, "--config", "Release")

$ffmpegZip = Join-Path $RepoRoot "artifacts\ffmpeg-7.1.1-essentials_build.zip"
$ffmpegUrl = "https://github.com/GyanD/codexffmpeg/releases/download/7.1.1/ffmpeg-7.1.1-essentials_build.zip"
$ffmpegSha = "04861D3339C5EBE38B56C19A15CF2C0CC97F5DE4FA8910E4D47E5E6404E4A2D4"
New-Item -ItemType Directory -Force -Path (Split-Path $ffmpegZip) | Out-Null
if (-not (Test-Path $ffmpegZip)) {
    Invoke-WebRequest -Uri $ffmpegUrl -OutFile $ffmpegZip -UseBasicParsing
}
$got = (Get-FileHash $ffmpegZip -Algorithm SHA256).Hash
if ($got -ne $ffmpegSha) { throw "ffmpeg zip hash mismatch: $got" }
$ffmpegExtract = Join-Path $RepoRoot "artifacts\ffmpeg-extract"
if (-not (Test-Path $ffmpegExtract)) {
    Expand-Archive -Path $ffmpegZip -DestinationPath $ffmpegExtract -Force
}
$ffmpegBin = Get-ChildItem $ffmpegExtract -Recurse -Filter ffmpeg.exe | Select-Object -First 1
if (-not $ffmpegBin) { throw "ffmpeg.exe missing from essentials zip" }
$env:Path = "$($ffmpegBin.DirectoryName);" + $env:Path
$env:LUMIBAKE_FFMPEG = $ffmpegBin.FullName

Invoke-Checked ctest @("--test-dir", $build, "-C", "Release", "--output-on-failure")

$release = Join-Path $build "Release"
if (-not (Test-Path (Join-Path $release "lumibake.exe"))) {
    throw "lumibake.exe missing after Windows build"
}
$dllSrc = Join-Path $ProjectMInstall "bin\projectM-4.dll"
if (Test-Path $dllSrc) {
    Copy-Item $dllSrc (Join-Path $release "projectM-4.dll") -Force
}
$ftDll = Join-Path $FreetypePrefix "bin\freetype.dll"
if (Test-Path $ftDll) {
    Copy-Item $ftDll (Join-Path $release "freetype.dll") -Force
}
foreach ($name in @("libz.dll", "zlib1.dll", "bz2.dll", "libbz2.dll", "libpng16.dll", "brotlidec.dll", "brotlicommon.dll")) {
    $src = Join-Path $FreetypePrefix "bin\$name"
    if (-not (Test-Path $src)) {
        $vcpkg = $env:VCPKG_ROOT
        if (-not $vcpkg) { $vcpkg = "C:\vcpkg" }
        $src = Join-Path $vcpkg "installed\x64-windows\bin\$name"
    }
    if (Test-Path $src) {
        Copy-Item $src (Join-Path $release $name) -Force
    }
}
if (-not (Test-Path (Join-Path $release "libz.dll")) -and (Test-Path (Join-Path $release "zlib1.dll"))) {
    Copy-Item (Join-Path $release "zlib1.dll") (Join-Path $release "libz.dll") -Force
}
if (-not (Test-Path (Join-Path $release "zlib1.dll")) -and (Test-Path (Join-Path $release "libz.dll"))) {
    Copy-Item (Join-Path $release "libz.dll") (Join-Path $release "zlib1.dll") -Force
}
if (-not (Test-Path (Join-Path $release "bz2.dll")) -and (Test-Path (Join-Path $release "libbz2.dll"))) {
    Copy-Item (Join-Path $release "libbz2.dll") (Join-Path $release "bz2.dll") -Force
}
if (-not ((Test-Path (Join-Path $release "libz.dll")) -or (Test-Path (Join-Path $release "zlib1.dll")))) {
    throw "zlib runtime DLL missing next to lumibake.exe"
}
foreach ($neededDll in @("libpng16.dll", "brotlidec.dll", "brotlicommon.dll")) {
    if (-not (Test-Path (Join-Path $release $neededDll))) {
        throw "$neededDll missing next to lumibake.exe"
    }
}
if (-not ((Test-Path (Join-Path $release "bz2.dll")) -or (Test-Path (Join-Path $release "libbz2.dll")))) {
    throw "bzip2 runtime DLL missing next to lumibake.exe"
}
Write-Host "Windows baker built at $release\lumibake.exe"
