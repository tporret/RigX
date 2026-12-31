param(
    [ValidateSet('default','norm','alt')] [string]$Solver='default',
    [int]$TimeoutSeconds=60
)
$ErrorActionPreference='Stop'
$exe=@("$env:ProgramFiles\ADI\LTspice\LTspice.exe","$env:LOCALAPPDATA\Programs\ADI\LTspice\LTspice.exe") |
    Where-Object {Test-Path -LiteralPath $_} | Select-Object -First 1
if (!$exe) {throw 'LTspice executable missing'}
$dir=New-Item -ItemType Directory -Path (Join-Path $env:TEMP ("RigX-LT-"+[guid]::NewGuid().ToString('N')))
$deck=Join-Path $dir.FullName 'divider.cir'
Copy-Item -LiteralPath "$PSScriptRoot\divider.cir" -Destination $deck
$options=@('-b')
if ($Solver -ne 'default') {$options+="-$Solver"}
$options+='"'+$deck+'"'
Write-Output "Testing $deck"
$p=Start-Process -FilePath $exe -ArgumentList $options -WorkingDirectory $dir.FullName -WindowStyle Hidden -PassThru
if (!$p.WaitForExit($TimeoutSeconds*1000)) {
    if (!$p.HasExited) {$p.Kill()}
    throw "LTspice exceeded $TimeoutSeconds seconds"
}
if ($p.ExitCode -ne 0) {throw "LTspice exit code $($p.ExitCode)"}
foreach ($ext in 'raw','log') {
    if (!(Test-Path "$dir\divider.$ext") -or !(Get-Item "$dir\divider.$ext").Length) {throw "Missing or empty .$ext"}
}
$log=Get-Content "$dir\divider.log" -Raw
if ($log -notmatch '(?im)^\s*divider\s*:[^=\r\n]*=\s*([-+0-9.eE]+)') {throw 'Missing divider measurement'}
$v=[double]::Parse($Matches[1],[cultureinfo]::InvariantCulture)
if (!([math]::Abs($v-5) -lt 0.00001)) {throw "Expected 5 V, measured $v V"}
Write-Output "Verified $v V in $dir"
