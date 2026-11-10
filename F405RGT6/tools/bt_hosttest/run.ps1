param(
    [string]$QtBin = 'C:\Qt\6.11.2\mingw_64\bin',
    [string]$MingwBin = 'C:\Qt\Tools\mingw1310_64\bin'
)
$ErrorActionPreference = 'Stop'
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$testBuild = Join-Path $projectRoot '.build-bt\test'
$env:Path = "$MingwBin;$QtBin;$env:Path"
python (Join-Path $PSScriptRoot 'prepare.py') $testBuild
if ($LASTEXITCODE -ne 0) { throw 'Preparing test failed' }
Push-Location $testBuild
try {
    & (Join-Path $QtBin 'qmake.exe') (Join-Path $PSScriptRoot 'bt_hosttest.pro')
    if ($LASTEXITCODE -ne 0) { throw 'qmake failed' }
    & (Join-Path $MingwBin 'mingw32-make.exe') -j4
    if ($LASTEXITCODE -ne 0) { throw 'Building test failed' }
    & (Join-Path $testBuild 'release\bt_hosttest.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Protocol test failed' }
} finally {
    Pop-Location
}
