# 一次性预置 Qt 6.8.3 MinGW 64 位与 CMake/Ninja（幂等，可重复执行）
# 用法：powershell -ExecutionPolicy Bypass -File tools/fetch_qt.ps1
param(
    [string]$QtVersion = "6.8.3",
    [string]$OutDir    = "build/qt-sdk",
    [string]$Mirror    = "https://mirrors.ustc.edu.cn/qtproject/"
)
$ErrorActionPreference = "Stop"
Push-Location (Split-Path $PSScriptRoot -Parent)
try {
    python -m aqt version | Out-Null
    if ($LASTEXITCODE -ne 0) { throw "缺少 aqtinstall：先执行 python -m pip install aqtinstall" }

    $archives = "qtbase", "qtdeclarative", "qtsvg", "qtshadertools", "qttools"
    $mirrors  = @($Mirror,
                  "https://mirrors.tuna.tsinghua.edu.cn/qt/",
                  "https://mirror.nju.edu.cn/qt/",
                  "https://download.qt.io/")
    $ok = $false
    foreach ($m in $mirrors) {
        Write-Host "尝试镜像 $m ..."
        if (Test-Path $OutDir) { Remove-Item $OutDir -Recurse -Force }
        New-Item -ItemType Directory $OutDir -Force | Out-Null
        python -m aqt install-qt windows desktop $QtVersion win64_mingw -O $OutDir -b $m --archives @archives
        if ($LASTEXITCODE -eq 0 -and (Test-Path "$OutDir/$QtVersion/mingw_64/bin/qmake.exe")) { $ok = $true; break }
        Write-Warning "镜像 $m 失败，换下一个。"
    }
    if (-not $ok) { throw "所有镜像均失败，请手动安装 Qt $QtVersion MinGW 64 位到 $OutDir" }

    # CMake 与 Ninja 走 pip，避免 aqt 的 tools_* 包名在不同版本间变动
    python -m pip install --disable-pip-version-check -q cmake ninja
    if ($LASTEXITCODE -ne 0) { throw "cmake/ninja 安装失败" }

    Write-Host "Qt 就绪：$OutDir/$QtVersion/mingw_64"
} finally { Pop-Location }
