param([int]$TimeoutSeconds=30,
      [ValidateSet('univibe','optics','tremolo','bias','harmonic')][string]$Deck='univibe')
$ErrorActionPreference='Stop'
$exe=@("$env:ProgramFiles\ADI\LTspice\LTspice.exe","$env:LOCALAPPDATA\Programs\ADI\LTspice\LTspice.exe") |
    Where-Object {Test-Path -LiteralPath $_} | Select-Object -First 1
if (!$exe) {throw 'LTspice executable missing'}
$root=(Resolve-Path "$PSScriptRoot\..\..\..").Path
$dir=New-Item -ItemType Directory -Path (Join-Path $root ("build-release\halo-spice-"+[guid]::NewGuid().ToString('N'))) -Force
Write-Output "Run folder $($dir.FullName)"
Copy-Item -LiteralPath "$PSScriptRoot\$Deck.cir" -Destination $dir.FullName
$proc=Start-Process -FilePath $exe -ArgumentList "-b $Deck.cir" -WorkingDirectory $dir.FullName -WindowStyle Hidden -PassThru
if (!$proc.WaitForExit($TimeoutSeconds*1000)) {
    if (!$proc.HasExited) {$proc.Kill()}
    throw 'LTspice timed out. This run is not validated.'
}
if ($proc.ExitCode -ne 0) {throw "LTspice exit code $($proc.ExitCode)"}
foreach ($file in "$Deck.log","$Deck.raw") {
    if (!(Get-Item -LiteralPath (Join-Path $dir.FullName $file)).Length) {throw "Empty $file"}
}
if (Select-String -Path "$dir/$Deck.log" -Pattern '^\s*(fatal )?error[: ]' -Quiet) {
    throw "LTspice reported errors. Inspect $dir/$Deck.log"
}
Write-Output 'Simulation files ready. Keep the run folder for comparison.'
