param([switch]$SkipData,[switch]$SkipInstaller)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $projectRoot
try {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    $env:IDM_VS_PATH = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $env:IDM_VS_PATH) { throw '需要 Visual Studio C++ Build Tools（x64/x86）和 Windows SDK。' }
    foreach ($directory in @('build\x64','build\x86','release','记录')) { New-Item -ItemType Directory -Path $directory -Force | Out-Null }
    & node --test 'tests\lexicon-tests.mjs'
    if ($LASTEXITCODE) { throw '词库构建边界测试失败' }
    if (-not $SkipData) { & node 'scripts\build-data.mjs'; if ($LASTEXITCODE) { throw '词库构建失败' } }
    & (Join-Path $PSScriptRoot 'build-icon.ps1')
    foreach ($architecture in @('x64','x86')) {
        & cmd /d /c scripts\compile.cmd $architecture 2>&1 | Tee-Object -FilePath "build\$architecture\compile.log"
        if ($LASTEXITCODE) { throw "$architecture 原生构建失败" }
        & "build\$architecture\engine-tests.exe" 'tests\eval-input.txt' "记录\engine-$architecture.json"
        if ($LASTEXITCODE) { throw "$architecture 核心测试失败" }
        & "build\$architecture\tsf-tests.exe" "build\$architecture\IDMInput.dll" "记录\tsf-$architecture.json"
        if ($LASTEXITCODE) { throw "$architecture TSF 测试失败" }
    }
    if (-not $SkipInstaller) {
        $nsis = Join-Path $env:LOCALAPPDATA 'tauri\NSIS\makensis.exe'
        if (-not (Test-Path -LiteralPath $nsis)) { $nsis = (Get-Command makensis.exe -ErrorAction Stop).Source }
        & $nsis '/INPUTCHARSET' 'UTF8' '/V3' 'installer\IDMInput.nsi'
        if ($LASTEXITCODE) { throw '安装器构建失败' }
        & node 'scripts\package.mjs'
        if ($LASTEXITCODE) { throw '交付归档失败' }
    }
} finally { Pop-Location }
