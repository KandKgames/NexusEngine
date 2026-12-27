param(
    [ValidateSet('All','NexusScripts','NexusShaders','NexusEditor','NexusPlayer')]
    [string]$Target='All'
)
$ErrorActionPreference = 'Stop'
$originalPath = $env:PATH
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    $llvm = (Resolve-Path '.tools/llvm-mingw-20261215-ucrt-x86_64').Path
    $env:PATH = "$llvm\bin;$PWD\.tools\packages\cmake\data\bin;$PWD\.tools\packages\bin;$originalPath"
    cmake -S . -B build-release -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXE_LINKER_FLAGS=-static -DBUILD_TESTING=OFF
    if ($LASTEXITCODE) { throw 'Configuration failed' }
    $targets = if ($Target -eq 'All') { @('NexusShaders','NexusEditor','NexusPlayer') } else { @($Target) }
    cmake --build build-release --parallel 3 --target $targets
    if ($LASTEXITCODE) { throw 'Release build failed' }
    if ($Target -eq 'All') {
        cmake --install build-release --prefix package/NexusPlayer
        if ($LASTEXITCODE) { throw 'Package failed' }
        Copy-Item -LiteralPath "$llvm/LICENSE.TXT" -Destination package/NexusPlayer/licenses/LLVM.txt
        Compress-Archive -LiteralPath package/NexusPlayer -DestinationPath package/NexusPlayer-Windows-x64.zip -Force
    }
} finally {
    $env:PATH = $originalPath
    Pop-Location
}
