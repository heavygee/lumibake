#Requires -Version 5.1
<#
.SYNOPSIS
  Pack the Windows baker as a Velopack MSI wizard and Setup.exe with self-update packages.
#>
param(
    [string]$Version = "",
    [string]$PackId = "lumibake",
    [string]$VpkVersion = "1.2.161",
    [string]$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path,
    [string]$ReleaseNotesPath = "",
    [switch]$SkipToolInstall
)

$ErrorActionPreference = "Stop"
if (-not $Version) { throw "Version is required" }

$publishDir = Join-Path $RepoRoot "artifacts\publish"
$velopackOut = Join-Path $RepoRoot "artifacts\velopack"
$releaseDir = Join-Path $RepoRoot "build\Release"
$python = (Get-Command python -ErrorAction Stop).Source

if (Test-Path $publishDir) { Remove-Item $publishDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path $publishDir, $velopackOut | Out-Null

$baker = Join-Path $releaseDir "lumibake.exe"
if (-not (Test-Path $baker)) { throw "lumibake.exe missing: $baker" }
Copy-Item $baker (Join-Path $publishDir "lumibake.exe") -Force
Get-ChildItem $releaseDir -Filter "*.dll" | ForEach-Object {
    Copy-Item $_.FullName (Join-Path $publishDir $_.Name) -Force
}
foreach ($neededDll in @("libpng16.dll", "brotlidec.dll", "brotlicommon.dll")) {
    if (-not (Test-Path (Join-Path $publishDir $neededDll))) {
        throw "$neededDll missing from publish dir"
    }
}
if (-not ((Test-Path (Join-Path $publishDir "libz.dll")) -or (Test-Path (Join-Path $publishDir "zlib1.dll")))) {
    throw "zlib runtime DLL missing from publish dir"
}
if (-not ((Test-Path (Join-Path $publishDir "bz2.dll")) -or (Test-Path (Join-Path $publishDir "libbz2.dll")))) {
    throw "bzip2 runtime DLL missing from publish dir"
}

$ffmpegZip = Join-Path $RepoRoot "artifacts\ffmpeg-7.1.1-essentials_build.zip"
$ffmpegUrl = "https://github.com/GyanD/codexffmpeg/releases/download/7.1.1/ffmpeg-7.1.1-essentials_build.zip"
$ffmpegSha = "04861D3339C5EBE38B56C19A15CF2C0CC97F5DE4FA8910E4D47E5E6404E4A2D4"
if (-not (Test-Path $ffmpegZip)) {
    New-Item -ItemType Directory -Force -Path (Split-Path $ffmpegZip) | Out-Null
    Invoke-WebRequest -Uri $ffmpegUrl -OutFile $ffmpegZip -UseBasicParsing
}
$got = (Get-FileHash $ffmpegZip -Algorithm SHA256).Hash
if ($got -ne $ffmpegSha) { throw "ffmpeg zip hash mismatch: $got" }
$ffmpegExtract = Join-Path $RepoRoot "artifacts\ffmpeg-extract"
if (Test-Path $ffmpegExtract) { Remove-Item $ffmpegExtract -Recurse -Force }
Expand-Archive -Path $ffmpegZip -DestinationPath $ffmpegExtract -Force
$ffmpegBin = Get-ChildItem $ffmpegExtract -Recurse -Filter ffmpeg.exe | Select-Object -First 1
if (-not $ffmpegBin) { throw "ffmpeg.exe missing from essentials zip" }
$ffmpegDest = Join-Path $publishDir "ffmpeg"
New-Item -ItemType Directory -Force -Path $ffmpegDest | Out-Null
Copy-Item $ffmpegBin.FullName (Join-Path $ffmpegDest "ffmpeg.exe") -Force
Copy-Item (Join-Path $ffmpegBin.DirectoryName "ffprobe.exe") (Join-Path $ffmpegDest "ffprobe.exe") -Force
$ffmpegRoot = $ffmpegBin.Directory.Parent.FullName
foreach ($notice in @("LICENSE", "README.txt")) {
    $src = Join-Path $ffmpegRoot $notice
    if (-not (Test-Path $src)) { throw "ffmpeg zip missing $notice" }
    Copy-Item $src (Join-Path $ffmpegDest $notice) -Force
}

$presetSrc = Join-Path $RepoRoot "artifacts\presets-cream-of-the-crop"
$presetSha = "0180df21f5e0bd39b9060cc5de420ed2f1f9e509"
if (-not (Test-Path (Join-Path $presetSrc ".git"))) {
    git clone --depth 1 https://github.com/projectM-visualizer/presets-cream-of-the-crop.git $presetSrc
    if ($LASTEXITCODE -ne 0) { throw "preset clone failed" }
}
git -C $presetSrc fetch --depth 1 origin $presetSha
git -C $presetSrc checkout --force $presetSha
$presetDest = Join-Path $publishDir "presets"
if (Test-Path $presetDest) { Remove-Item $presetDest -Recurse -Force }
New-Item -ItemType Directory -Force -Path $presetDest | Out-Null
Get-ChildItem $presetSrc -Force | Where-Object { $_.Name -ne ".git" } | ForEach-Object {
    Copy-Item $_.FullName (Join-Path $presetDest $_.Name) -Recurse -Force
}

Copy-Item (Join-Path $RepoRoot "scripts\bake-server.py") (Join-Path $publishDir "bake-server.py") -Force
Copy-Item (Join-Path $RepoRoot "scripts\run-bake-server.py") (Join-Path $publishDir "run-bake-server.py") -Force
Set-Content -Path (Join-Path $publishDir "VERSION") -Value $Version -Encoding ascii

$nssmZip = Join-Path $RepoRoot "artifacts\nssm-2.24-101-g897c7ad.zip"
$nssmUrl = "https://nssm.cc/ci/nssm-2.24-101-g897c7ad.zip"
$nssmSha = "99F5045FFFBFFB745D67FE3A065A953C4A3D9C253B868892D9B685B0EE7D07B8"
if (-not (Test-Path $nssmZip)) {
    Invoke-WebRequest -Uri $nssmUrl -OutFile $nssmZip -UseBasicParsing
}
$nssmGot = (Get-FileHash $nssmZip -Algorithm SHA256).Hash
if ($nssmGot -ne $nssmSha) { throw "nssm zip hash mismatch: $nssmGot" }
$nssmExtract = Join-Path $RepoRoot "artifacts\nssm-extract"
if (Test-Path $nssmExtract) { Remove-Item $nssmExtract -Recurse -Force }
Expand-Archive -Path $nssmZip -DestinationPath $nssmExtract -Force
$nssmExe = Get-ChildItem $nssmExtract -Recurse -Filter nssm.exe | Where-Object { $_.DirectoryName -match "win64" } | Select-Object -First 1
if (-not $nssmExe) { throw "win64 nssm.exe missing from zip" }
Copy-Item $nssmExe.FullName (Join-Path $publishDir "nssm.exe") -Force

& $python -m pip install --upgrade pip
& $python -m pip install -r (Join-Path $RepoRoot "requirements-windows.txt")
if ($LASTEXITCODE -ne 0) { throw "windows python deps failed" }

$icon = Join-Path $RepoRoot "packaging\lumibake.ico"
if (-not (Test-Path $icon)) {
    & $python (Join-Path $RepoRoot "packaging\make_icon.py")
    if ($LASTEXITCODE -ne 0) { throw "make_icon.py failed" }
}

$pyiDist = Join-Path $RepoRoot "artifacts\pyinstaller"
$pyiWork = Join-Path $RepoRoot "artifacts\pyinstaller-work"
if (Test-Path $pyiDist) { Remove-Item $pyiDist -Recurse -Force }
& $python -m PyInstaller `
    --noconfirm `
    --clean `
    --windowed `
    --name LumibakeTray `
    --icon $icon `
    --distpath $pyiDist `
    --workpath $pyiWork `
    --paths (Join-Path $RepoRoot "windows") `
    --collect-all velopack `
    --collect-all pystray `
    --hidden-import lumibake_app `
    --hidden-import lumibake_app.app `
    --hidden-import http.server `
    --hidden-import email.parser `
    --hidden-import email.policy `
    --hidden-import shutil `
    --hidden-import subprocess `
    --hidden-import tempfile `
    --hidden-import json `
    --hidden-import hashlib `
    --hidden-import threading `
    (Join-Path $RepoRoot "packaging\entrypoint.py")
if ($LASTEXITCODE -ne 0) { throw "PyInstaller failed" }
$trayDir = Join-Path $pyiDist "LumibakeTray"
if (-not (Test-Path (Join-Path $trayDir "LumibakeTray.exe"))) {
    throw "LumibakeTray.exe missing from PyInstaller output"
}
Copy-Item -Path (Join-Path $trayDir "*") -Destination $publishDir -Recurse -Force
Copy-Item $baker (Join-Path $publishDir "lumibake.exe") -Force
if (-not (Test-Path (Join-Path $publishDir "lumibake.exe"))) { throw "C++ lumibake.exe missing from publish dir" }
if (-not (Test-Path (Join-Path $publishDir "LumibakeTray.exe"))) { throw "LumibakeTray.exe missing from publish dir" }
if (-not (Test-Path (Join-Path $publishDir "ffmpeg\ffmpeg.exe"))) { throw "bundled ffmpeg missing" }
if (-not (Get-ChildItem (Join-Path $publishDir "presets") -Recurse -Filter "*.milk" | Select-Object -First 1)) {
    throw "bundled presets missing"
}

Copy-Item (Join-Path $RepoRoot "LICENSE") (Join-Path $publishDir "LICENSE") -Force
Copy-Item (Join-Path $RepoRoot "THIRD-PARTY-NOTICES.md") (Join-Path $publishDir "THIRD-PARTY-NOTICES.md") -Force
$licenseSrc = Join-Path $RepoRoot "licenses"
$licenseDest = Join-Path $publishDir "licenses"
if (Test-Path $licenseDest) { Remove-Item $licenseDest -Recurse -Force }
Copy-Item $licenseSrc $licenseDest -Recurse -Force
foreach ($needed in @(
    "LICENSE",
    "THIRD-PARTY-NOTICES.md",
    "licenses\LGPL-2.1.txt",
    "licenses\LGPL-3.0.txt",
    "licenses\GPL-3.0.txt",
    "licenses\FTL.TXT",
    "licenses\CREAM-OF-THE-CROP.txt",
    "licenses\PYINSTALLER-COPYING.txt",
    "licenses\PILLOW-LICENSE.txt",
    "licenses\PYTHON-LICENSE.txt",
    "licenses\VELOPACK-LICENSE.txt",
    "licenses\HLSLPARSER-LICENSE.txt",
    "licenses\PROJECTM-EVAL-LICENSE.txt",
    "licenses\GLM-LICENSE.txt",
    "licenses\STB-IMAGE-LICENSE.txt",
    "licenses\APACHE-2.0.txt",
    "licenses\ZLIB-LICENSE.txt",
    "licenses\LIBPNG-LICENSE.txt",
    "licenses\BZIP2-LICENSE.txt",
    "licenses\BROTLI-LICENSE.txt",
    "ffmpeg\LICENSE",
    "ffmpeg\README.txt"
)) {
    if (-not (Test-Path (Join-Path $publishDir $needed))) { throw "license payload missing: $needed" }
}

if (-not $SkipToolInstall) {
    dotnet tool update -g vpk --version $VpkVersion
    if ($LASTEXITCODE -ne 0) {
        dotnet tool install -g vpk --version $VpkVersion
        if ($LASTEXITCODE -ne 0) { throw "vpk tool install failed" }
    }
}

$packArgs = @(
    "pack",
    "--packId", $PackId,
    "--packVersion", $Version,
    "--packDir", $publishDir,
    "--mainExe", "LumibakeTray.exe",
    "--packTitle", "lumibake",
    "--packAuthors", "heavygee",
    "--runtime", "win-x64",
    "--framework", "vcredist145-x64",
    "--icon", $icon,
    "--msi",
    "--msiVersion", "$Version.0",
    "--instLocation", "PerUser",
    "--instLicense", (Join-Path $RepoRoot "packaging\INSTALL-LICENSE.md"),
    "--outputDir", $velopackOut
)
if ($ReleaseNotesPath -and (Test-Path $ReleaseNotesPath)) {
    $packArgs += @("--releaseNotes", $ReleaseNotesPath)
}
& vpk @packArgs
if ($LASTEXITCODE -ne 0) { throw "vpk pack failed" }

$setup = Get-ChildItem $velopackOut -Filter "*Setup.exe" | Select-Object -First 1
if (-not $setup) { throw "Velopack Setup.exe missing" }
$wanted = Join-Path $velopackOut "lumibake-win-Setup.exe"
if ($setup.Name -ne "lumibake-win-Setup.exe") {
    Copy-Item $setup.FullName $wanted -Force
}
$msi = Get-ChildItem $velopackOut -Filter "*.msi" | Select-Object -First 1
if (-not $msi) { throw "Velopack MSI wizard missing" }
$wantedMsi = Join-Path $velopackOut "lumibake-win.msi"
if ($msi.Name -ne "lumibake-win.msi") {
    Copy-Item $msi.FullName $wantedMsi -Force
}
Get-ChildItem $velopackOut | ForEach-Object {
    Write-Host "Built $($_.FullName) ($([math]::Round($_.Length/1MB,1)) MB)"
}
if (-not (Test-Path $wanted) -and -not (Test-Path (Join-Path $velopackOut "lumibake-win-Setup.exe"))) {
    throw "lumibake-win-Setup.exe missing"
}
if (-not (Test-Path $wantedMsi) -and -not (Test-Path (Join-Path $velopackOut "lumibake-win.msi"))) {
    throw "lumibake-win.msi missing"
}
