# Pick a real python.exe for the Windows baker service.
# The Microsoft Store alias under WindowsApps is not a usable interpreter for LocalSystem.

function Test-UsableBakerPython {
    param([string]$Path)
    if (-not $Path) { return $false }
    $normalized = $Path.Replace("/", "\")
    if ($normalized -match '(?i)\\WindowsApps\\python(\.exe)?$') { return $false }
    return (Test-Path -LiteralPath $Path)
}

function Resolve-BakerPython {
    param(
        [string]$Requested = "",
        [string]$Existing = ""
    )
    if (Test-UsableBakerPython $Requested) { return $Requested }
    if (Test-UsableBakerPython $Existing) { return $Existing }

    $local = $env:LOCALAPPDATA
    if ($local) {
        foreach ($ver in @("Python312", "Python313", "Python311")) {
            $candidate = Join-Path $local "Programs\Python\$ver\python.exe"
            if (Test-UsableBakerPython $candidate) { return $candidate }
        }
    }

    foreach ($name in @("python", "python3")) {
        $cmd = Get-Command $name -ErrorAction SilentlyContinue
        if ($cmd -and (Test-UsableBakerPython $cmd.Source)) { return $cmd.Source }
    }

    throw "python is required for the baker service"
}
