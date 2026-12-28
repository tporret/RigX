param([switch]$Preview)
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -version '[17,18)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio 2022 C++ tools are required.' }
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (!(Test-Path $cmake)) { $cmake = (Get-Command cmake.exe).Source }
$out = Join-Path $PSScriptRoot 'build-release'
$juce = Join-Path $PSScriptRoot 'external/JUCE'
if (!(Test-Path "$juce/CMakeLists.txt")) { $juce = Join-Path $PSScriptRoot 'build/JUCE-src' }
$options = @("-DRIGX_JUCE_DIR=$juce", "-DRIGX_UI_PREVIEW:BOOL=$($Preview.IsPresent)")
foreach ($name in 'namcore','rtneural','clapsdk') {
    $src = Join-Path $PSScriptRoot "build/_deps/$name-src"
    if (Test-Path $src) { $options += "-DFETCHCONTENT_SOURCE_DIR_$($name.ToUpperInvariant())=$src" }
}
& $cmake -S $PSScriptRoot -B $out -G 'Visual Studio 17 2022' -A x64 @options
if ($LASTEXITCODE) { throw 'RigX configuration failed.' }
& $cmake --build $out --config Release --target RigX_Standalone RigX_VST3 --parallel 4
if ($LASTEXITCODE) { throw 'RigX compilation failed.' }
Write-Output "$out\RigX_artefacts\Release"
