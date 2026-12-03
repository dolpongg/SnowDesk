param([switch]$Test)
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw 'Visual Studio Build Tools not found.' }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'MSVC C++ tools not found.' }
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path $cmake)) { $cmake = (Get-Command cmake).Source }

& $cmake -S $PSScriptRoot -B "$PSScriptRoot\build" -A x64
if ($LASTEXITCODE -ne 0) { exit 1 }
& $cmake --build "$PSScriptRoot\build" --config Release -- /nologo /verbosity:minimal
if ($LASTEXITCODE -ne 0) { exit 1 }
if ($Test) {
    & "$PSScriptRoot\build\Release\tests.exe"
    exit $LASTEXITCODE
}
