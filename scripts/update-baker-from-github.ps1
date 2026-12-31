# Pull the latest lumibake main from GitHub and restart the Windows baker service.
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
$moved = $local -ne $remote

if ($moved) {
    # Never restart mid-bake: try again on the next run.
    try {
        Invoke-WebRequest -Uri "http://127.0.0.1:8766/drain" -Method Post -UseBasicParsing -TimeoutSec 5 | Out-Null
    } catch {
        if ($_.Exception.Response.StatusCode.value__ -eq 409) { Write-Output "baker busy; updating later"; exit 0 }
    }
    git checkout main
    git pull --ff-only origin main
    if ($LASTEXITCODE -ne 0) { throw "git pull failed" }

    $build = Join-Path $RepoRoot "scripts\build-windows.ps1"
    $cmake = Get-Command cmake -ErrorAction SilentlyContinue
    if ((Test-Path $build) -and $cmake) {
        powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File $build
        if ($LASTEXITCODE -ne 0) { throw "windows rebuild failed" }
    } else {
        Write-Output "runtime host; keeping existing lumibake.exe"
    }
}

$install = Join-Path $RepoRoot "scripts\install-windows-baker.ps1"
$svc = Get-Service -Name "LumibakeBaker" -ErrorAction SilentlyContinue
$legacy = $false
cmd /c "schtasks /Query /TN LumibakeBaker >nul 2>&1" | Out-Null
if ($LASTEXITCODE -eq 0) { $legacy = $true }

if (-not $svc -or $legacy) {
    & $install -RepoRoot $RepoRoot
    if ($LASTEXITCODE -ne 0) { throw "windows service migrate failed" }
} elseif ($moved) {
    Restart-Service -Name "LumibakeBaker" -Force
}

if ($moved) {
    Write-Output "baker updated to $(git rev-parse --short HEAD)"
} else {
    Write-Output "baker already at $local"
}
