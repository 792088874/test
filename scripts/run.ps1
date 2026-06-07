# CTSimulation Run Script (Windows)
param(
    [string]$BuildType = "Release"
)

$RootDir = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $RootDir "build"

$Binary = Join-Path $BuildDir "bin\$BuildType\ctsim_backend.exe"

if (-not (Test-Path $Binary)) {
    Write-Host "Binary not found. Run build.ps1 first." -ForegroundColor Red
    Write-Host "Expected: $Binary"
    exit 1
}

Write-Host "=== Starting CTSimulation ===" -ForegroundColor Cyan
Write-Host "Binary  : $Binary"
Write-Host "Frontend: $RootDir\frontend\"
Write-Host ""
Write-Host "UDP listen : 0.0.0.0:9500"
Write-Host "WS         : 0.0.0.0:9000"
Write-Host "HTTP       : 0.0.0.0:9001"
Write-Host ""
Write-Host "Open browser at http://localhost:9001/"
Write-Host "Press Ctrl+C to stop"
Write-Host ""

$env:CTSIM_FRONTEND_ROOT = "$RootDir\frontend"
& $Binary
