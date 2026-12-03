$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$sdkRoot=Join-Path $projectRoot 'build/rime-m0'
$lock=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'sdk-lock.json') -Raw | ConvertFrom-Json
New-Item -ItemType Directory -Path $sdkRoot -Force | Out-Null
Push-Location -LiteralPath $sdkRoot
try {
    foreach ($asset in $lock.assets) {
        if (-not (Test-Path -LiteralPath $asset.name)) {
            Invoke-WebRequest -Uri ('https://github.com/rime/librime/releases/download/' + $lock.version + '/' + $asset.name) -OutFile $asset.name -TimeoutSec 60
        }
        if ((Get-FileHash -LiteralPath $asset.name -Algorithm SHA256).Hash.ToLowerInvariant() -ne $asset.sha256) { throw 'Rime SDK 哈希不匹配' }
        $target='sdk-' + $asset.architecture
        New-Item -ItemType Directory -Path $target -Force | Out-Null
        & tar.exe -xf $asset.name -C $target
        if ($LASTEXITCODE) { throw 'Rime SDK 解包失败' }
    }
} finally { Pop-Location }
