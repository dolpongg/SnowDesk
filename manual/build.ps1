# Records the manual pictures and writes dist\manual.html and dist\github\. Needs the C++ tools and Python.
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$work = "$root\build\manual"

& $cmake -S $PSScriptRoot -B $work -A x64
if ($LASTEXITCODE -ne 0) { exit 1 }
& $cmake --build $work --config Release -- /nologo /verbosity:minimal
if ($LASTEXITCODE -ne 0) { exit 1 }
& "$work\Release\studio.exe" "$work\frames"
if ($LASTEXITCODE -ne 0) { exit 1 }
python -I "$PSScriptRoot\make_manual.py" "$work\frames" "$root\dist"
exit $LASTEXITCODE
