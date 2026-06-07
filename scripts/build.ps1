# CTSimulation Build Script (Windows)
param(
    [string]$BuildType = "Release",
    [string]$Generator = "Visual Studio 17 2022"
)

$RootDir = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $RootDir "build"

Write-Host "=== CTSimulation Build ===" -ForegroundColor Cyan
Write-Host "Build type: $BuildType"
Write-Host "Generator : $Generator"
Write-Host "Build dir : $BuildDir"
Write-Host ""

# Create build directory
if (-not (Test-Path $BuildDir)) {
    New-Item -ItemType Directory -Path $BuildDir -Force | Out-Null
}

# Configure
Write-Host "[1/2] Configuring..." -ForegroundColor Yellow
cmake -S $RootDir -B $BuildDir -G $Generator -DCMAKE_BUILD_TYPE=$BuildType
if (-not $?) {
    Write-Host "CMake configuration failed!" -ForegroundColor Red
    exit 1
}

# Build
Write-Host "[2/2] Building..." -ForegroundColor Yellow
cmake --build $BuildDir --config $BuildType
if (-not $?) {
    Write-Host "Build failed!" -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "=== Build complete ===" -ForegroundColor Green
Write-Host "Binary: $BuildDir\bin\Release\ctsim_backend.exe"
Write-Host "Frontend: $RootDir\frontend\"
