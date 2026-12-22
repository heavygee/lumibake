# Install lumibake as a LAN baker Windows service.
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

$State = Join-Path $env:ProgramData "lumibake-baker"
New-Item -ItemType Directory -Force -Path $State | Out-Null
$EnvFile = Join-Path $State "baker.env"
$LegacyEnv = Join-Path $env:LOCALAPPDATA "lumibake-baker\baker.env"
$Log = Join-Path $State "baker.log"
$ErrLog = Join-Path $State "baker.err.log"
$Nssm = Join-Path $State "nssm.exe"
$Service = "LumibakeBaker"

function Read-EnvMap([string]$Path) {
    $map = @{}
    if (-not (Test-Path $Path)) { return $map }
    Get-Content $Path | ForEach-Object {
        if ($_ -match "^([^=]+)=(.*)$") { $map[$Matches[1]] = $Matches[2] }
    }
    return $map
}

$existing = Read-EnvMap $EnvFile
if ($existing.Count -eq 0) { $existing = Read-EnvMap $LegacyEnv }

if (-not $Token) { $Token = $env:LUMIBAKE_BAKE_TOKEN }
if (-not $Token -and $existing["LUMIBAKE_BAKE_TOKEN"]) { $Token = $existing["LUMIBAKE_BAKE_TOKEN"] }
if (-not $Token) { throw "LUMIBAKE_BAKE_TOKEN is required" }
if (-not $Bin -and $existing["LUMIBAKE_BIN"]) { $Bin = $existing["LUMIBAKE_BIN"] }
if (-not $Bin) {
    $candidates = @(
        (Join-Path $RepoRoot "build\Release\lumibake.exe"),
        (Join-Path $RepoRoot "bin\lumibake.exe")
    )
    $Bin = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $Bin -or -not (Test-Path $Bin)) { throw "lumibake.exe not found" }
if (-not $Python -and $existing["PYTHON"]) { $Python = $existing["PYTHON"] }
if (-not $FfmpegDir -and $existing["LUMIBAKE_FFMPEG"]) {
    $FfmpegDir = Split-Path -Parent $existing["LUMIBAKE_FFMPEG"]
}
if (-not $PresetDir -and $existing["LUMIBAKE_PRESET_DIR"]) { $PresetDir = $existing["LUMIBAKE_PRESET_DIR"] }

$ffmpeg = $FfmpegDir
if (-not $ffmpeg) {
    $guess = "C:\Users\heavygee\Documents\lumibake-win\ffmpeg-7.1.1\ffmpeg-7.1.1-essentials_build\bin"
    if (Test-Path (Join-Path $guess "ffmpeg.exe")) { $ffmpeg = $guess }
}
if (-not $ffmpeg) { throw "ffmpeg directory is required" }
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
    "LUMIBAKE_BAKER_ENV=$EnvFile"
) | Set-Content -Encoding ascii $EnvFile

function Get-Nssm {
    if (Test-Path $Nssm) { return $Nssm }
    $bundled = @(
        "C:\ProgramData\dffmpeg\nssm.exe",
        (Join-Path $RepoRoot "bin\nssm.exe")
    ) | Where-Object { Test-Path $_ } | Select-Object -First 1
    if ($bundled) {
        Copy-Item $bundled $Nssm -Force
        return $Nssm
    }
    $zip = Join-Path $env:TEMP "nssm-2.24-101-g897c7ad.zip"
    $url = "https://nssm.cc/ci/nssm-2.24-101-g897c7ad.zip"
    $want = "99F5045FFFBFFB745D67FE3A065A953C4A3D9C253B868892D9B685B0EE7D07B8"
    Invoke-WebRequest -Uri $url -OutFile $zip -UseBasicParsing
    $got = (Get-FileHash $zip -Algorithm SHA256).Hash
    if ($got -ne $want) { throw "nssm zip hash mismatch" }
    $extract = Join-Path $env:TEMP "nssm-2.24-101-g897c7ad"
    if (Test-Path $extract) { Remove-Item $extract -Recurse -Force }
    Expand-Archive -Path $zip -DestinationPath $extract -Force
    $found = Get-ChildItem $extract -Recurse -Filter nssm.exe | Where-Object { $_.DirectoryName -match "win64" } | Select-Object -First 1
    if (-not $found) { throw "win64 nssm.exe missing from zip" }
    Copy-Item $found.FullName $Nssm -Force
    return $Nssm
}

function Stop-LegacyBaker {
    foreach ($name in @("LumibakeBaker")) {
        cmd /c "schtasks /Query /TN $name >nul 2>&1" | Out-Null
        if ($LASTEXITCODE -eq 0) {
            cmd /c "schtasks /End /TN $name >nul 2>&1" | Out-Null
            cmd /c "schtasks /Delete /TN $name /F >nul 2>&1" | Out-Null
        }
    }
    Get-CimInstance Win32_Process | Where-Object {
        $_.CommandLine -and (
            $_.CommandLine -match "lumibake-baker\\run-baker\.ps1" -or
            $_.CommandLine -match "scripts\\bake-server\.py" -or
            $_.CommandLine -match "scripts\\run-bake-server\.py"
        )
    } | ForEach-Object {
        Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue
    }
}

$nssmExe = Get-Nssm
Stop-LegacyBaker

$existingService = Get-Service -Name $Service -ErrorAction SilentlyContinue
if ($existingService) {
    & $nssmExe stop $Service | Out-Null
    & $nssmExe remove $Service confirm | Out-Null
}

$runner = Join-Path $RepoRoot "scripts\run-bake-server.py"
if (-not (Test-Path $runner)) { throw "run-bake-server.py missing" }

& $nssmExe install $Service $Python $runner
if ($LASTEXITCODE -ne 0) { throw "nssm install failed" }
& $nssmExe set $Service AppDirectory $RepoRoot | Out-Null
& $nssmExe set $Service AppNoConsole 1 | Out-Null
& $nssmExe set $Service AppExit Default Restart | Out-Null
& $nssmExe set $Service AppRestartDelay 5000 | Out-Null
& $nssmExe set $Service AppStdout $Log | Out-Null
& $nssmExe set $Service AppStderr $ErrLog | Out-Null
& $nssmExe set $Service AppRotateFiles 1 | Out-Null
& $nssmExe set $Service AppRotateBytes 10485760 | Out-Null
& $nssmExe set $Service DisplayName "lumibake baker" | Out-Null
& $nssmExe set $Service Description "LAN MilkDrop baker for Listen. HTTP on the bake port, no console." | Out-Null
& $nssmExe set $Service Start SERVICE_AUTO_START | Out-Null
& $nssmExe set $Service ObjectName LocalSystem | Out-Null
& $nssmExe set $Service AppEnvironmentExtra "LUMIBAKE_BAKER_ENV=$EnvFile" | Out-Null

$update = "LumibakeBakerUpdate"
$updateScript = Join-Path $RepoRoot "scripts\update-baker-from-github.ps1"
cmd /c "schtasks /Query /TN $update >nul 2>&1" | Out-Null
if ($LASTEXITCODE -eq 0) { cmd /c "schtasks /Delete /TN $update /F >nul 2>&1" | Out-Null }
schtasks /Create /TN $update /SC MINUTE /MO 15 /RL HIGHEST /F /TR "powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$updateScript`" -RepoRoot `"$RepoRoot`""
if ($LASTEXITCODE -ne 0) { throw "failed to create $update" }

cmd /c "netsh advfirewall firewall delete rule name=lumibake-baker >nul 2>&1" | Out-Null
netsh advfirewall firewall add rule name="lumibake-baker" dir=in action=allow protocol=TCP localport=$Port | Out-Null

& $nssmExe start $Service
if ($LASTEXITCODE -ne 0) { throw "failed to start $Service" }
Write-Output "lumibake baker service installed on port $Port"
