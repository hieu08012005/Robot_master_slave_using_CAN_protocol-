$ErrorActionPreference = 'Stop'
$exePath = Join-Path $PSScriptRoot 'dist\Robot6DOF.exe'
$pythonPath = Join-Path $PSScriptRoot '.venv\Scripts\pythonw.exe'
$mainPath = Join-Path $PSScriptRoot 'main.py'
$quotedMainPath = '"' + $mainPath + '"'
if (Test-Path -LiteralPath $exePath) {
    # These are interactive test windows that the user needs to see.
    Start-Process -FilePath $exePath -ArgumentList '--local-test master' -WorkingDirectory $PSScriptRoot
    Start-Process -FilePath $exePath -ArgumentList '--local-test slave' -WorkingDirectory $PSScriptRoot
} elseif (Test-Path -LiteralPath $pythonPath) {
    Start-Process -FilePath $pythonPath -ArgumentList @($quotedMainPath, '--local-test', 'master') -WorkingDirectory $PSScriptRoot
    Start-Process -FilePath $pythonPath -ArgumentList @($quotedMainPath, '--local-test', 'slave') -WorkingDirectory $PSScriptRoot
} else {
    throw 'Robot6DOF.exe and .venv are missing. Build/install first; see README.md.'
}
Write-Output 'Opened local Master + Slave. In Slave, click Cho phep chay lai after DAT is received.'
