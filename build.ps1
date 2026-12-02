param([Parameter(Mandatory=$true)][string]$QtRoot)
$ErrorActionPreference="Stop"
Push-Location $PSScriptRoot
try {
    $compiler=(Get-Command g++.exe).Source
    $bin=Split-Path $compiler
    $machine=(& $compiler -dumpmachine).Trim()
    $version=(& $compiler -dumpfullversion).Trim()
    $compilerRoot=Split-Path $bin
    $flags=@("-B$compilerRoot/lib/gcc/$machine/$version/","-B$compilerRoot/$machine/lib/","-B$bin/","-std=c++17","-O2","-I$QtRoot/include")
    foreach($m in "QtCore","QtGui","QtWidgets","QtSvg","QtNetwork","QtPrintSupport"){$flags+="-I$QtRoot/include/$m"}
    New-Item -ItemType Directory release -Force | Out-Null
    & $compiler @flags main.cpp "-L$QtRoot/lib" -lQt6Widgets -lQt6Svg -lQt6Network -lQt6Gui -lQt6Core -mwindows -o release/SciSketch.exe
    if($LASTEXITCODE){throw "Compilation failed"}
    foreach($m in "Core","Widgets","Svg","Gui","Network"){Copy-Item "$QtRoot/bin/Qt6$m.dll" release -Force}
    foreach($m in "libstdc++-6.dll","libwinpthread-1.dll","libgcc_s_seh-1.dll"){Copy-Item "$bin/$m" release -Force}
    Copy-Item "$QtRoot/plugins/platforms","$QtRoot/plugins/imageformats" release -Recurse -Force
    Copy-Item components/Schemdraw-LICENSE.txt release -Force
    Copy-Item examples release -Recurse -Force
    Copy-Item 开发文档.md,formula.cjs,cli.cjs,scisketch.cmd,scisketch_cli.py release -Force
    Copy-Item (Get-Command node.exe).Source release/node.exe -Force
    if(!(Test-Path node_modules/mathjax-full)){npm ci --ignore-scripts; if($LASTEXITCODE){throw "npm ci failed"}}
    Copy-Item node_modules release -Recurse -Force
} finally {Pop-Location}

