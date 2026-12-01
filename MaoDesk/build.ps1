#requires -Version 7.0
$ErrorActionPreference = 'Stop'
$locator = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$msbuild = & $locator -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\Current\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'Install Visual Studio C++ Desktop tools and a Windows 10 or 11 SDK.' }
& $msbuild (Join-Path $PSScriptRoot 'MaoDesk.vcxproj') /nologo /verbosity:minimal /p:Configuration=Release /p:Platform=x64
exit $LASTEXITCODE
