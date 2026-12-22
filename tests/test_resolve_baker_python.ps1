# Resolver contract for the Windows baker Python path. No GPU required.
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Resolver = Join-Path $Root "scripts\resolve-baker-python.ps1"
if (-not (Test-Path $Resolver)) { throw "missing $Resolver" }
. $Resolver

$failed = 0
function Assert-Equal($got, $want, $name) {
    if ($got -ne $want) {
        Write-Output "FAIL $name got=$got want=$want"
        $script:failed++
    } else {
        Write-Output "ok $name"
    }
}

$tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("lumibake-py-" + [guid]::NewGuid().ToString("n"))
New-Item -ItemType Directory -Force -Path $tmp | Out-Null
try {
    $real = Join-Path $tmp "Python312\python.exe"
    New-Item -ItemType Directory -Force -Path (Split-Path $real) | Out-Null
    Set-Content -Path $real -Value "real" -Encoding ascii

    $stubDir = Join-Path $tmp "WindowsApps"
    New-Item -ItemType Directory -Force -Path $stubDir | Out-Null
    $stub = Join-Path $stubDir "python.exe"
    Set-Content -Path $stub -Value "stub" -Encoding ascii

    $savedLocal = $env:LOCALAPPDATA
    $env:LOCALAPPDATA = $tmp
    $userPy = Join-Path $tmp "Programs\Python\Python312\python.exe"
    New-Item -ItemType Directory -Force -Path (Split-Path $userPy) | Out-Null
    Set-Content -Path $userPy -Value "user" -Encoding ascii

    Assert-Equal (Test-UsableBakerPython $stub) $false "store alias is unusable"
    Assert-Equal (Test-UsableBakerPython $real) $true "real python.exe is usable"
    Assert-Equal (Resolve-BakerPython -Requested $real -Existing $stub) $real "explicit path wins"
    Assert-Equal (Resolve-BakerPython -Requested "" -Existing $real) $real "saved PYTHON is reused"
    Assert-Equal (Resolve-BakerPython -Requested $stub -Existing $real) $real "store alias request falls back to saved PYTHON"
    Assert-Equal (Resolve-BakerPython -Requested "" -Existing $stub) $userPy "store alias in env falls back to Python312"
}
finally {
    $env:LOCALAPPDATA = $savedLocal
    Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
}

if ($failed -ne 0) { throw "$failed resolver assertions failed" }
Write-Output "resolver tests passed"
