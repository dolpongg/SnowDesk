# Builds, tests and zips the files people download into dist\.
$ErrorActionPreference = 'Stop'
$version = '1.1.1'
powershell -NoProfile -ExecutionPolicy Bypass -File "$PSScriptRoot\build.ps1" -Test
if ($LASTEXITCODE -ne 0) { exit 1 }

powershell -NoProfile -ExecutionPolicy Bypass -File "$PSScriptRoot\manual\build.ps1"
if ($LASTEXITCODE -ne 0) { exit 1 }

$dist = "$PSScriptRoot\dist"
New-Item -ItemType Directory -Force $dist | Out-Null
$zip = "$dist\SnowDesk-$version.zip"
$files = "$PSScriptRoot\build\Release\SnowDesk.exe", "$dist\manual.html"
Compress-Archive -Path $files -DestinationPath $zip -Force
"$zip"
"SHA256 $((Get-FileHash $zip -Algorithm SHA256).Hash)"
