$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $projectRoot
try {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $previewVsPath = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $previewVsPath) { throw '需要 Visual Studio C++ Build Tools。' }
    New-Item -ItemType Directory -Path 'build\preview','记录' -Force | Out-Null
    $previewBuild = Join-Path $projectRoot 'build\preview\compile-preview.cmd'
    @"
@echo off
call "$previewVsPath\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
if errorlevel 1 exit /b 1
pushd "%~dp0"
cl /nologo /std:c++17 /utf-8 /O2 /MT /EHsc /W4 /DUNICODE /D_UNICODE "..\..\native\engine\engine.cpp" "..\..\scripts\preview-candidate.cpp" /link /OUT:candidate-preview.exe user32.lib gdi32.lib
exit /b %errorlevel%
"@ | Set-Content -LiteralPath $previewBuild -Encoding ascii
    & cmd /d /c $previewBuild
    if ($LASTEXITCODE) { throw '候选预览编译失败' }
    & 'build\preview\candidate-preview.exe' 'build\dictionary.bin' 'build\preview\candidate-layout.bmp'
    if ($LASTEXITCODE) { throw '候选预览生成失败' }
    Add-Type -AssemblyName System.Drawing
    $previewBitmap = [System.Drawing.Bitmap]::FromFile((Join-Path $projectRoot 'build\preview\candidate-layout.bmp'))
    try { $previewBitmap.Save((Join-Path $projectRoot '记录\候选同行预览-0.1.1.png'),[System.Drawing.Imaging.ImageFormat]::Png) }
    finally { $previewBitmap.Dispose() }
    Write-Output '记录\候选同行预览-0.1.1.png'
} finally { Pop-Location }
