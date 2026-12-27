$ErrorActionPreference = 'Stop'
$originalPath = $env:PATH
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    $llvm = (Resolve-Path '.tools/llvm-mingw-20261215-ucrt-x86_64').Path
    $env:PATH = "$llvm\bin;$PWD\.tools\packages\cmake\data\bin;$PWD\.tools\packages\bin;$originalPath"
    cmake -S . -B build-release -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXE_LINKER_FLAGS=-static -DBUILD_TESTING=OFF
    if ($LASTEXITCODE) { throw 'Configuration failed' }
    cmake --build build-release --target Shift13 ShiftTests -j 3
    if ($LASTEXITCODE) { throw 'Game build failed' }
    & .\build-release\games\Shift13\ShiftTests.exe
    if ($LASTEXITCODE) { throw 'Game test failed' }
    $game = 'build-release/Shift13'
    New-Item -ItemType Directory -Force package | Out-Null
    Copy-Item -LiteralPath 'games/Shift13/README.md','LICENSE' -Destination $game
    if (!(Test-Path "$game/licenses")) {
        Copy-Item -LiteralPath 'package/NexusPlayer/licenses' -Destination "$game/licenses" -Recurse
    }
    Compress-Archive -LiteralPath $game -DestinationPath package/Shift13-Windows-x64.zip -Force
} finally {
    $env:PATH = $originalPath
    Pop-Location
}
