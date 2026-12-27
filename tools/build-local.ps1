# Reuse the portable LLVM-MinGW and CMake installation in this workspace.
$ErrorActionPreference = 'Stop'
$originalPath = $env:PATH
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    $llvm = (Resolve-Path '.tools/llvm-mingw-20261215-ucrt-x86_64').Path
    $env:PATH = "$llvm\bin;$PWD\.tools\packages\cmake\data\bin;$PWD\.tools\packages\bin;$originalPath"
    cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXE_LINKER_FLAGS=-static
    if ($LASTEXITCODE) { throw 'Configuration failed' }
    cmake --build build --parallel 3
    if ($LASTEXITCODE) { throw 'Build failed' }
    ctest --test-dir build --output-on-failure --timeout 30
    if ($LASTEXITCODE) { throw 'Tests failed' }
} finally {
    $env:PATH = $originalPath
    Pop-Location
}
