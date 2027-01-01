param([string]$InputWav='RigX-DI-1.wav',[switch]$Optical,[switch]$Bias,[switch]$Harmonic,[switch]$Pan)
$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot/../../..").Path
if(-not $PSBoundParameters.ContainsKey('InputWav')){
    $localDI=Join-Path $root 'local-work/recordings/RigX-DI-1.wav'
    if(Test-Path -LiteralPath $localDI -PathType Leaf){ $InputWav=$localDI }
}
$wav=(Resolve-Path -LiteralPath $InputWav).Path
Push-Location $root
try {
    $format=& ffprobe -v error -select_streams a:0 -show_entries stream=sample_rate,channels -of csv=p=0 $wav
    if($format -ne '48000,1'){throw 'Expected 48 kHz mono DI'}
    $vs=& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $dev="$vs\Common7\Tools\VsDevCmd.bat"
    $out='build-release/halo-di'
    $flags=@()
    if($Pan -and ($Bias -or $Harmonic -or $Optical)){throw 'Choose one mode'}
    if($Pan){$out+='-pan'}
    if(($Bias -and $Optical) -or ($Harmonic -and ($Bias -or $Optical))){throw 'Choose one mode'}
    if($Harmonic){$out+='-harmonic'; $flags=@('harmonic')}
    if($Bias){$out+='-bias'; $flags=@('bias')}
    if($Optical){$out+='-optical'; $flags=@('optical')}
    New-Item -ItemType Directory -Force $out | Out-Null
    git show 6bc3fbf:source/dsp/Halo.h | Set-Content "$out/Halo.h" -Encoding ascii
    if($LASTEXITCODE){throw 'Missing 0.9.81 source revision'}
    & ffmpeg -v error -y -i $wav -f f32le "$out/input.f32"
    if($LASTEXITCODE){throw 'DI decode failed'}
    if($Pan){
        & cmd.exe /d /c "call `"$dev`" -arch=x64 -no_logo && cl.exe /nologo /O2 /EHsc /std:c++20 /Isource/dsp tools/dsp/halo/RenderDI.cpp /Fo$out/pan.obj /Fe$out/pan.exe"
        if($LASTEXITCODE){throw 'Compile failed'}
        foreach($law in 'mono-safe','power'){
            & "$out/pan.exe" "$out/input.f32" "$out/$law.f32" $law
            if($LASTEXITCODE -or (Get-Item "$out/$law.f32").Length -ne 2*(Get-Item "$out/input.f32").Length){throw 'Stereo render failed'}
        }
        return
    }
    foreach($name in 'old','new'){
        $inc=if($name -eq 'old'){$out}else{'source/dsp'}
        & cmd.exe /d /c "call `"$dev`" -arch=x64 -no_logo && cl.exe /nologo /O2 /EHsc /std:c++20 /I$inc tools/dsp/halo/RenderDI.cpp /Fo$out/$name.obj /Fe$out/$name.exe"
        if($LASTEXITCODE){throw 'Compile failed'}
        & "$out/$name.exe" "$out/input.f32" "$out/$name.f32" @flags
        if($LASTEXITCODE -or (Get-Item "$out/$name.f32").Length -ne (Get-Item "$out/input.f32").Length){throw 'Render failed'}
    }
} finally {Pop-Location}
