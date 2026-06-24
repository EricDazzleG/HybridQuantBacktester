# PowerShell build script for Windows MSVC environment

$CMakePath = "C:\Users\ericd\AppData\Roaming\Python\Python312\Scripts\cmake.exe"
if (-not (Test-Path $CMakePath)) {
    $CMakePath = "cmake"
}

# Check if LibTorch exists
if (-not (Test-Path "third_party\libtorch")) {
    Write-Host "LibTorch not found in third_party\libtorch." -ForegroundColor Yellow
    Write-Host "Running download_libtorch.py..." -ForegroundColor Cyan
    python download_libtorch.py
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Failed to download LibTorch. Build aborted."
        exit 1
    }
}

# Create build directory
if (-not (Test-Path "build")) {
    New-Item -ItemType Directory -Path "build" | Out-Null
}

Write-Host "Configuring build files using CMake..." -ForegroundColor Cyan
& $CMakePath -G "Visual Studio 16 2019" -A x64 -B build

if ($LASTEXITCODE -ne 0) {
    Write-Error "CMake configuration failed."
    exit 1
}

Write-Host "Compiling executable and tests (Release mode)..." -ForegroundColor Cyan
& $CMakePath --build build --config Release -j 4

if ($LASTEXITCODE -ne 0) {
    Write-Error "Compilation failed."
    exit 1
}

Write-Host "`nBuild succeeded! Output binary is at build/Release/backtester.exe" -ForegroundColor Green
Write-Host "Tests binary is at build/tests/Release/run_tests.exe" -ForegroundColor Green
