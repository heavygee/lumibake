# Install lumibake as a LAN baker service on a Windows GPU host.
# Default port is 8766 so Teemo ScreenCue can keep 8765.
param(
    [string]$RepoRoot = "",
    [string]$Bin = "",
    [string]$Token = "",
    [int]$Port = 8766,
    [string]$BindHost = "0.0.0.0",
    [string]$Python = "",
    [string]$FfmpegDir = "",
    [string]$PresetDir = ""
)

$ErrorActionPreference = "Stop"
if (-not $RepoRoot) { $RepoRoot = Split-Path -Parent $PSScriptRoot }
if (-not $Python) {
    $py = Get-Command python -ErrorAction SilentlyContinue
    if (-not $py) { throw "python is required for the baker service" }
    $Python = $py.Source
}
if (-not $Token) { $Token = $env:LUMIBAKE_BAKE_TOKEN }
if (-not $Token) { throw "LUMIBAKE_BAKE_TOKEN is required" }
if (-not $Bin) {
    $candidates = @(
        (Join-Path $RepoRoot "build\Release\lumibake.exe"),
        (Join-Path $RepoRoot "bin\lumibake.exe")
    )
    $Bin = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $Bin -or -not (Test-Path $Bin)) { throw "lumibake.exe not found" }

$State = Join-Path $env:LOCALAPPDATA "lumibake-baker"
New-Item -ItemType Directory -Force -Path $State | Out-Null
$EnvFile = Join-Path $State "baker.env"
$Log = Join-Path $State "baker.log"
$Runner = Join-Path $State "run-baker.ps1"

$ffmpeg = $FfmpegDir
if (-not $ffmpeg) {
    $guess = "C:\Users\heavygee\Documents\lumibake-win\ffmpeg-7.1.1\ffmpeg-7.1.1-essentials_build\bin"
    if (Test-Path (Join-Path $guess "ffmpeg.exe")) { $ffmpeg = $guess }
}
if (-not $PresetDir) {
    $presetGuess = @(
        "C:\Users\heavygee\Documents\lumibake-42-src\presets-classic",
        "C:\Users\heavygee\Documents\lumibake-42-proof\presets"
    ) | Where-Object { Test-Path $_ } | Select-Object -First 1
    if ($presetGuess) { $PresetDir = $presetGuess }
}

@(
    "LUMIBAKE_BAKE_TOKEN=$Token"
    "LUMIBAKE_BAKE_HOST=$BindHost"
    "LUMIBAKE_BAKE_PORT=$Port"
    "LUMIBAKE_BIN=$Bin"
    "LUMIBAKE_BAKE_WORKDIR=$(Join-Path $State 'jobs')"
    "LUMIBAKE_FFMPEG=$(Join-Path $ffmpeg 'ffmpeg.exe')"
    "LUMIBAKE_FFPROBE=$(Join-Path $ffmpeg 'ffprobe.exe')"
    "LUMIBAKE_PRESET_DIR=$PresetDir"
    "PYTHON=$Python"
    "REPO=$RepoRoot"
) | Set-Content -Encoding ascii $EnvFile

@"
`$ErrorActionPreference = 'Stop'
Get-Content '$EnvFile' | ForEach-Object {
    if (`$_ -match '^([^=]+)=(.*)$') { Set-Item -Path "Env:`$(`$Matches[1])" -Value `$Matches[2] }
}
if (`$env:LUMIBAKE_FFMPEG) {
    `$ffDir = Split-Path -Parent `$env:LUMIBAKE_FFMPEG
    `$env:Path = "`$ffDir;`$env:Path"
}
`$server = Join-Path `$env:REPO 'scripts\bake-server.py'
& `$env:PYTHON `$server *>> '$Log'
"@ | Set-Content -Encoding ascii $Runner

$task = "LumibakeBaker"
cmd /c "schtasks /Query /TN $task >nul 2>&1" | Out-Null
if ($LASTEXITCODE -eq 0) { cmd /c "schtasks /Delete /TN $task /F >nul 2>&1" | Out-Null }
schtasks /Create /TN $task /SC ONLOGON /RL HIGHEST /F /TR "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$Runner`""
if ($LASTEXITCODE -ne 0) { throw "failed to create $task" }

$update = "LumibakeBakerUpdate"
$updateScript = Join-Path $RepoRoot "scripts\update-baker-from-github.ps1"
cmd /c "schtasks /Query /TN $update >nul 2>&1" | Out-Null
if ($LASTEXITCODE -eq 0) { cmd /c "schtasks /Delete /TN $update /F >nul 2>&1" | Out-Null }
schtasks /Create /TN $update /SC MINUTE /MO 15 /RL LIMITED /F /TR "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$updateScript`" -RepoRoot `"$RepoRoot`""
if ($LASTEXITCODE -ne 0) { throw "failed to create $update" }

cmd /c "netsh advfirewall firewall delete rule name=lumibake-baker >nul 2>&1" | Out-Null
netsh advfirewall firewall add rule name="lumibake-baker" dir=in action=allow protocol=TCP localport=$Port | Out-Null

schtasks /Run /TN $task | Out-Null
Write-Output "lumibake baker installed on port $Port"
