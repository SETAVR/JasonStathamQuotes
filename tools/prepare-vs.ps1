param([string]$QtDir = $env:QTDIR)
$ErrorActionPreference = 'Stop'
$sourceDir = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $sourceDir 'out/vs'
if (-not $QtDir) {
    $QtDir = [IO.Path]::GetFullPath((Join-Path $sourceDir '../2/.tools/Qt/6.8.3/msvc2022_64'))
}
if (-not (Test-Path -LiteralPath (Join-Path $QtDir 'lib/cmake/Qt6/Qt6Config.cmake'))) {
    throw 'Set QTDIR to your Qt MSVC x64 directory or pass -QtDir C:/Qt/6.8.3/msvc2022_64.'
}
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$installations = & $vswhere -all -prerelease -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json | ConvertFrom-Json
$installation = $installations | Sort-Object installationVersion -Descending | Select-Object -First 1
if (-not $installation) { throw 'Install Visual Studio with Desktop development with C++ and CMake tools.' }
$vsPath = $installation.installationPath
$major = ([version]$installation.installationVersion).Major
if ($major -lt 17) { throw 'Visual Studio 2022 or newer is required.' }
$generator = if ($major -ge 18) { 'Visual Studio 18 2026' } else { 'Visual Studio 17 2022' }
$cmake = Join-Path $vsPath 'Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
if (-not (Test-Path -LiteralPath $cmake)) { throw 'Visual Studio CMake tools are missing.' }
$redistRoot = Join-Path $vsPath 'VC/Redist/MSVC'
$redist = Get-ChildItem -LiteralPath $redistRoot -Directory | Where-Object Name -Match '^\d+\.\d+\.\d+$' | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
if ($redist) { $env:VCToolsRedistDir = $redist.FullName }
& $cmake -S $sourceDir -B $buildDir -G $generator -A x64 "-DCMAKE_GENERATOR_INSTANCE=$vsPath,version=$($installation.installationVersion)" "-DCMAKE_PREFIX_PATH=$QtDir"
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
& $cmake --build $buildDir --config Release --target JasonStathamQuotes
if ($LASTEXITCODE -ne 0) { throw 'MSBuild failed.' }
Get-ChildItem -LiteralPath $buildDir -File | Where-Object Extension -In '.sln', '.slnx' | ForEach-Object { Write-Output "Open in Visual Studio: $($_.FullName)" }
Write-Output "Executable: $(Join-Path $buildDir 'Release/JasonStathamQuotes.exe')"
