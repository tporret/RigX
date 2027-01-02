param([int]$TimeoutSeconds=30, [ValidateSet("B1","C1","C2","C3","D1","D2","E1","F1","G1")]$Model="B1")
$ErrorActionPreference='Stop'
$exe=@("$env:ProgramFiles\ADI\LTspice\LTspice.exe","$env:LOCALAPPDATA\Programs\ADI\LTspice\LTspice.exe") |
    Where-Object {Test-Path -LiteralPath $_} | Select-Object -First 1
if (!$exe) {throw 'LTspice executable missing'}
$root=(Resolve-Path "$PSScriptRoot\..\..\..").Path
$dir=New-Item -ItemType Directory -Path (Join-Path $root ("build-release\forge-spice-"+[guid]::NewGuid().ToString('N'))) -Force
Write-Output "Run folder $($dir.FullName)"
$decks = @("calibration_2u","calibration_1u","holdout6600_2u","holdout6600_1u","holdout3800_2u","holdout3800_1u")
if ($Model -eq "C3") { $decks += @("pair250_2u","pair250_1u","pair270_2u","pair270_1u") }
if ($Model -eq "D1") { $decks = @("loaded_4u","loaded_2u","control_2u") }
if ($Model -eq "D2") { $decks = @("loaded_2u","loaded_1u","control_1u") }
if ($Model -eq "E1") {
    $decks = foreach ($case in "speaker","resistor","stress","linear") {
        "${case}_20u"
        "${case}_10u"
    }
}
if ($Model -eq "F1") { $decks = @("dynamic_10u","dynamic_5u","fixed_5u","stiff_5u") }
if ($Model -eq "G1") { $decks = @("open_4u","flat_4u","presence_4u","depth_4u","both_4u","edge_4u","edge_2u") }
foreach ($Deck in $decks) {
if ($Model -ne "B1") { $Deck = "${Model}_$Deck" }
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
}
Write-Output 'Simulation files ready. Keep the run folder for comparison.'
