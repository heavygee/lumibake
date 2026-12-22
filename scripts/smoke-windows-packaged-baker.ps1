#Requires -Version 5.1
<#
.SYNOPSIS
  Start the packaged tray baker and require /healthz. Catches a frozen tray that
  cannot import the stdlib modules bake-server.py needs.
#>
param(
    [string]$PublishDir = "",
    [int]$Port = 18766
)

$ErrorActionPreference = "Stop"
if (-not $PublishDir) {
    $PublishDir = Join-Path (Resolve-Path (Join-Path $PSScriptRoot "..")).Path "artifacts\publish"
}

$tray = Join-Path $PublishDir "LumibakeTray.exe"
$bin = Join-Path $PublishDir "lumibake.exe"
if (-not (Test-Path $tray)) { throw "LumibakeTray.exe missing: $tray" }
if (-not (Test-Path $bin)) { throw "lumibake.exe missing: $bin" }
$usage = & $bin 2>&1 | Out-String
$usageExit = $LASTEXITCODE
Write-Host "packaged lumibake.exe usage exit $usageExit"
if ($usage -notmatch "usage: lumibake") {
    throw "packaged lumibake.exe did not start far enough to print usage (exit $usageExit):`n$usage"
}

$state = Join-Path $env:TEMP "lumibake-packaged-baker-smoke"
if (Test-Path $state) { Remove-Item $state -Recurse -Force }
New-Item -ItemType Directory -Force -Path $state, (Join-Path $state "jobs") | Out-Null
$envFile = Join-Path $state "baker.env"
@(
    "LUMIBAKE_BAKE_TOKEN=pack-smoke-token"
    "LUMIBAKE_BAKE_HOST=127.0.0.1"
    "LUMIBAKE_BAKE_PORT=$Port"
    "LUMIBAKE_BIN=$bin"
    "LUMIBAKE_BAKE_WORKDIR=$(Join-Path $state 'jobs')"
    "LUMIBAKE_FFMPEG=$(Join-Path $PublishDir 'ffmpeg\ffmpeg.exe')"
    "LUMIBAKE_FFPROBE=$(Join-Path $PublishDir 'ffmpeg\ffprobe.exe')"
    "LUMIBAKE_PRESET_DIR=$(Join-Path $PublishDir 'presets')"
    "LUMIBAKE_BAKER_ENV=$envFile"
) | Set-Content -Encoding ascii $envFile

$env:LUMIBAKE_BAKER_ENV = $envFile
$outLog = Join-Path $state "baker.out.log"
$errLog = Join-Path $state "baker.err.log"
$proc = Start-Process -FilePath $tray -ArgumentList "--baker" -PassThru -WindowStyle Hidden -RedirectStandardOutput $outLog -RedirectStandardError $errLog
function Show-BakerLogs {
    foreach ($log in @($outLog, $errLog)) {
        if (Test-Path $log) {
            Write-Host "--- $log ---"
            Get-Content $log -ErrorAction SilentlyContinue | Write-Host
        }
    }
}
try {
    $ok = $false
    for ($i = 0; $i -lt 30; $i++) {
        Start-Sleep -Seconds 1
        if ($proc.HasExited) {
            Show-BakerLogs
            throw "packaged baker exited $($proc.ExitCode) before /healthz"
        }
        try {
            $resp = Invoke-WebRequest -Uri "http://127.0.0.1:$Port/healthz" -UseBasicParsing -TimeoutSec 2
            if ($resp.Content.Trim() -eq "ok") {
                $ok = $true
                break
            }
        } catch {
        }
    }
    if (-not $ok) {
        Show-BakerLogs
        throw "packaged baker /healthz did not return ok"
    }
    Write-Host "packaged baker /healthz ok on port $Port"
} finally {
    if ($proc -and -not $proc.HasExited) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
    }
}
# GitHub pwsh appends `exit $LASTEXITCODE`. lumibake.exe usage exits non-zero.
exit 0


