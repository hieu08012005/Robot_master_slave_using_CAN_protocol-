param([string]$DistDirectory = 'dist')

$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
$pythonExe = Join-Path (Get-Location).Path '.venv\Scripts\python.exe'
if (-not (Test-Path -LiteralPath $pythonExe)) {
    throw 'Create .venv and install requirements.txt first; see README.md.'
}
& $pythonExe -m unittest discover -s tests -v
if ($LASTEXITCODE -ne 0) { throw 'Tests failed; build stopped.' }
& $pythonExe main.py --smoke-test
if ($LASTEXITCODE -ne 0) { throw 'GUI smoke test failed; build stopped.' }
& $pythonExe main.py --network-control --smoke-test
if ($LASTEXITCODE -ne 0) { throw 'Legacy network GUI smoke test failed.' }
& $pythonExe main.py --uart-move --smoke-test
if ($LASTEXITCODE -ne 0) { throw '3D/MOVE source smoke test failed; build stopped.' }
& $pythonExe -m PyInstaller --noconfirm --clean --onefile --noconsole --noupx --name Robot6DOF --distpath $DistDirectory --collect-all cv2 --hidden-import serial.tools.list_ports_windows --hidden-import serial.urlhandler.protocol_loop main.py
if ($LASTEXITCODE -ne 0) { throw 'PyInstaller failed.' }
$exePath = Join-Path ((Resolve-Path -LiteralPath $DistDirectory).Path) 'Robot6DOF.exe'
$check = Start-Process -FilePath $exePath -ArgumentList '--smoke-test' -WindowStyle Hidden -PassThru
if (-not $check.WaitForExit(30000)) { throw 'EXE smoke test timed out; inspect Robot6DOF logs.' }
if ($check.ExitCode -ne 0) { throw 'EXE smoke test failed.' }
$networkCheck = Start-Process -FilePath $exePath -ArgumentList @('--network-control','--smoke-test') -WindowStyle Hidden -PassThru
if (-not $networkCheck.WaitForExit(30000)) { throw 'Legacy network EXE smoke test timed out.' }
if ($networkCheck.ExitCode -ne 0) { throw 'Legacy network EXE smoke test failed.' }
$moveCheck = Start-Process -FilePath $exePath -ArgumentList @('--uart-move','--smoke-test') -WindowStyle Hidden -PassThru
if (-not $moveCheck.WaitForExit(30000)) { throw '3D/MOVE EXE smoke test timed out; inspect uart-move.log.' }
if ($moveCheck.ExitCode -ne 0) { throw '3D/MOVE EXE smoke test failed.' }
foreach ($localMode in @('master', 'slave')) {
    $localCheck = Start-Process -FilePath $exePath -ArgumentList @('--local-test', $localMode, '--smoke-test') -WindowStyle Hidden -PassThru
    if (-not $localCheck.WaitForExit(30000)) { throw ('Local EXE smoke test timed out: ' + $localMode) }
    if ($localCheck.ExitCode -ne 0) { throw ('Local EXE smoke test failed: ' + $localMode) }
}
# Negative check: an occupied UDP port must make the frozen smoke test fail.
$blocker = [System.Net.Sockets.Socket]::new([System.Net.Sockets.AddressFamily]::InterNetwork,[System.Net.Sockets.SocketType]::Dgram,[System.Net.Sockets.ProtocolType]::Udp)
try {
    $blocker.ExclusiveAddressUse = $true
    $blocker.Bind([System.Net.IPEndPoint]::new([System.Net.IPAddress]::Parse('127.0.0.1'),0))
    $blockedPort = $blocker.LocalEndPoint.Port
    $negativeCheck = Start-Process -FilePath $exePath -ArgumentList @('--local-test','master','--port',$blockedPort,'--smoke-test') -WindowStyle Hidden -PassThru
    if (-not $negativeCheck.WaitForExit(30000)) { throw 'Occupied-port EXE smoke test timed out.' }
    if ($negativeCheck.ExitCode -ne 1) { throw 'Occupied UDP port was not detected by frozen EXE smoke test.' }
} finally {
    $blocker.Dispose()
}
Get-Item -LiteralPath $exePath | Select-Object FullName, Length
Get-FileHash -LiteralPath $exePath -Algorithm SHA256 | Format-List Algorithm,Hash,Path
