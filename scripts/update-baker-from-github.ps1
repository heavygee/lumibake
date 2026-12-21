# Pull the latest lumibake main from GitHub and restart the Windows baker.
param(
    [string]$RepoRoot = ""
)

$ErrorActionPreference = "Stop"
if (-not $RepoRoot) { $RepoRoot = Split-Path -Parent $PSScriptRoot }
Set-Location $RepoRoot

git fetch origin main
if ($LASTEXITCODE -ne 0) { throw "git fetch failed" }
$local = (git rev-parse HEAD).Trim()
$remote = (git rev-parse origin/main).Trim()
if ($local -eq $remote) {
    Write-Output "baker already at $local"
    exit 0
}

git checkout main
git pull --ff-only origin main
if ($LASTEXITCODE -ne 0) { throw "git pull failed" }

$build = Join-Path $RepoRoot "scripts\build-windows.ps1"
$cmake = Get-Command cmake -ErrorAction SilentlyContinue
if ((Test-Path $build) -and $cmake) {
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File $build
    if ($LASTEXITCODE -ne 0) { throw "windows rebuild failed" }
} else {
    Write-Output "runtime host; keeping existing lumibake.exe"
}

schtasks /End /TN "LumibakeBaker" | Out-Null
schtasks /Run /TN "LumibakeBaker" | Out-Null
Write-Output "baker updated to $(git rev-parse --short HEAD)"
