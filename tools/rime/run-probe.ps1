$ErrorActionPreference='Stop'
$projectRoot=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$env:IDM_VS_PATH=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $env:IDM_VS_PATH) { throw '需要已有 Visual Studio C++ Build Tools' }
function Snapshot-Fixture($paths) {
    $entries=@()
    foreach ($fixturePath in $paths) {
        foreach ($file in Get-ChildItem -LiteralPath $fixturePath -File -Recurse) {
            $entries+=($file.FullName + ':' + (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash)
        }
    }
    return ($entries | Sort-Object) -join "`n"
}
Push-Location -LiteralPath $projectRoot
try {
    foreach ($arch in @('x64','x86')) {
        $sdkPath=Join-Path $projectRoot ('build/rime-m0/sdk-' + $arch)
        $dll=Join-Path $sdkPath 'dist/lib/rime.dll'
        if (-not (Test-Path -LiteralPath $dll)) { throw '先运行 tools/rime/fetch-sdk.ps1 下载锁定的开发 SDK' }
        & cmd /d /c tools\rime\compile-probe.cmd $arch
        if ($LASTEXITCODE) { throw 'Rime probe 编译失败' }
        $shared=Join-Path $sdkPath 'shared';$user=Join-Path $sdkPath 'user';$readOnlyUser=Join-Path $sdkPath 'readonly-user'
        foreach ($directory in @($shared,$user,$readOnlyUser)) { New-Item -ItemType Directory -Path $directory -Force | Out-Null }
        Copy-Item -Path 'tools/rime/fixture/*.yaml' -Destination $shared -Force
        & (Join-Path $sdkPath 'rime-probe.exe') deploy $dll $shared $user (Join-Path $sdkPath 'deploy.json')
        if ($LASTEXITCODE) { throw 'Rime fixture 部署失败' }
        New-Item -ItemType Directory -Path (Join-Path $shared 'build') -Force | Out-Null
        Copy-Item -Path (Join-Path $user 'build/*') -Destination (Join-Path $shared 'build') -Force
        $originalAcls=@{}; $fixturePaths=@($shared,$readOnlyUser)
        $before=Snapshot-Fixture $fixturePaths
        try {
            foreach ($fixturePath in $fixturePaths) {
                $resolved=(Resolve-Path -LiteralPath $fixturePath).Path
                if (-not $resolved.StartsWith($sdkPath + [IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) { throw 'ACL 目标超出独立原型目录' }
                $acl=Get-Acl -LiteralPath $resolved;$originalAcls[$resolved]=Get-Acl -LiteralPath $resolved
                $identity=[Security.Principal.WindowsIdentity]::GetCurrent().User
                $rule=[Security.AccessControl.FileSystemAccessRule]::new($identity,'Write,Delete,DeleteSubdirectoriesAndFiles','ContainerInherit,ObjectInherit','None','Deny')
                $acl.AddAccessRule($rule);Set-Acl -LiteralPath $resolved -AclObject $acl
            }
            $denyConfirmed=$false
            try { [IO.File]::WriteAllText((Join-Path $readOnlyUser 'write-probe.tmp'),'test') }
            catch [UnauthorizedAccessException] { $denyConfirmed=$true }
            if (-not $denyConfirmed) { throw '只读 ACL 没有实际阻止写入' }
            $runtimeReport=Join-Path $sdkPath 'readonly-query.json'
            $runtimeLog=Join-Path $sdkPath 'readonly-query.log'
            & (Join-Path $sdkPath 'rime-probe.exe') query $dll $shared $readOnlyUser $runtimeReport 2>&1 | Tee-Object -FilePath $runtimeLog
            $exitCode=$LASTEXITCODE;$after=Snapshot-Fixture $fixturePaths
            $report=Get-Content -LiteralPath $runtimeReport -Raw | ConvertFrom-Json
            $report | Add-Member -NotePropertyName architecture -NotePropertyValue $arch
            $report | Add-Member -NotePropertyName fixtureWriteDenyConfirmed -NotePropertyValue $denyConfirmed
            $report | Add-Member -NotePropertyName fixtureFilesUnchanged -NotePropertyValue ($before -ceq $after)
            $report | Add-Member -NotePropertyName globalFileAccessTraceVerified -NotePropertyValue $false
            $saveFailures=@(Select-String -LiteralPath $runtimeLog -SimpleMatch 'failed to save config').Count
            $report | Add-Member -NotePropertyName configurationSaveFailuresObserved -NotePropertyValue $saveFailures
            $report | Add-Member -NotePropertyName nonUtf8HostUnicodePathsVerified -NotePropertyValue $false
            $report | Add-Member -NotePropertyName scope -NotePropertyValue 'Synthetic fixture; UTF-8-manifest process; shared/user ACL denies writes; outside-directory write attempts not traced; no TSF host integration.'
            $report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $projectRoot ('记录/Rime-M0-' + $arch + '-2026-10-11.json')) -Encoding utf8
            if ($exitCode -or $before -cne $after) { throw 'Rime 只读 fixture 验证失败' }
        } finally {
            foreach ($fixturePath in $originalAcls.Keys) { Set-Acl -LiteralPath $fixturePath -AclObject $originalAcls[$fixturePath] }
        }
    }
} finally { Pop-Location }
