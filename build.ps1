# 构建迹线 Trace：CMake + Ninja + windeployqt
param(
    [string]$QtRoot = "build/qt-sdk/6.8.3/mingw_64",
    [string]$BuildDir = "build/ninja",
    [string]$Config = "Release"
)
$ErrorActionPreference = "Stop"
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    $QtRoot = (Resolve-Path $QtRoot).Path
    $MingwBin = Join-Path (Split-Path $QtRoot -Parent) "..\Tools\mingw1310_64\bin"
    if (-not (Test-Path $MingwBin)) { $MingwBin = Split-Path (Get-Command g++.exe -ErrorAction Stop).Source }
    $env:Path = @($MingwBin, (Join-Path $QtRoot "bin"), $env:Path) -join ";"

    cmake -S . -B $BuildDir -G Ninja `
        "-DCMAKE_PREFIX_PATH=$QtRoot" `
        "-DCMAKE_BUILD_TYPE=$Config" `
        "-DCMAKE_CXX_COMPILER=$($MingwBin -replace '/', '\')/g++.exe"
    if ($LASTEXITCODE) { throw "cmake 配置失败" }

    cmake --build $BuildDir
    if ($LASTEXITCODE) { throw "编译失败" }

    New-Item -ItemType Directory release -Force | Out-Null
    Copy-Item "$BuildDir/Trace.exe" release -Force
    & (Join-Path $QtRoot "bin/windeployqt.exe") --release --qmldir qml --no-translations "release/Trace.exe"
    if ($LASTEXITCODE) { throw "windeployqt 失败" }

    foreach ($item in "assets", "examples") {
        if (Test-Path $item) { Copy-Item $item release -Recurse -Force }
    }
    foreach ($file in "formula.cjs", "cli.cjs", "trace.cjs", "trace.cmd") {
        if (Test-Path $file) { Copy-Item $file release -Force }
    }
    $node = (Get-Command node.exe -ErrorAction SilentlyContinue).Source
    if ($node) { Copy-Item $node release/node.exe -Force }

    foreach ($dll in "libstdc++-6.dll", "libwinpthread-1.dll", "libgcc_s_seh-1.dll") {
        if (Test-Path "$MingwBin/$dll") { Copy-Item "$MingwBin/$dll" release -Force }
    }
    Write-Host "构建完成：release/Trace.exe"
} finally { Pop-Location }
