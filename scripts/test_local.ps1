param([ValidateRange(1024,65534)][int]$Port = 15050)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$exePath = Join-Path $projectRoot 'dist\Robot6DOF.exe'
$pythonPath = Join-Path $projectRoot '.venv\Scripts\pythonw.exe'
$mainPath = Join-Path $projectRoot 'main.py'
$quotedMainPath = '"' + $mainPath + '"'
$selectedPort = $null
$candidatePorts = @($Port,15050,16050,17050,18050,23000,30000) | Select-Object -Unique
foreach ($candidatePort in $candidatePorts) {
    $probeSockets = @()
    try {
        # Check all four endpoints before launching either interactive window.
        foreach ($probeIp in @('127.0.0.1','127.0.0.2')) {
            foreach ($offset in @(0,1)) {
                $probeSocket = [System.Net.Sockets.Socket]::new([System.Net.Sockets.AddressFamily]::InterNetwork,[System.Net.Sockets.SocketType]::Dgram,[System.Net.Sockets.ProtocolType]::Udp)
                $probeSockets += $probeSocket
                $probeSocket.ExclusiveAddressUse = $true
                $probeSocket.Bind([System.Net.IPEndPoint]::new([System.Net.IPAddress]::Parse($probeIp),($candidatePort+$offset)))
            }
        }
        $selectedPort = $candidatePort
    } catch {
        Write-Output ('UDP pair unavailable: ' + $candidatePort + '/' + ($candidatePort+1))
    } finally {
        foreach ($probeSocket in $probeSockets) { $probeSocket.Dispose() }
    }
    if ($null -ne $selectedPort) { break }
}
if ($null -eq $selectedPort) {
    throw 'No free UDP pair found. Close previous test instances or choose another -Port.'
}
Write-Output ('Selected control UDP ' + $selectedPort + ', video UDP ' + ($selectedPort+1))
if (Test-Path -LiteralPath $exePath) {
    # These are interactive test windows that the user needs to see.
    Start-Process -FilePath $exePath -ArgumentList @('--local-test','master','--port',$selectedPort) -WorkingDirectory $projectRoot
    Start-Process -FilePath $exePath -ArgumentList @('--local-test','slave','--port',$selectedPort) -WorkingDirectory $projectRoot
} elseif (Test-Path -LiteralPath $pythonPath) {
    Start-Process -FilePath $pythonPath -ArgumentList @($quotedMainPath, '--local-test', 'master','--port',$selectedPort) -WorkingDirectory $projectRoot
    Start-Process -FilePath $pythonPath -ArgumentList @($quotedMainPath, '--local-test', 'slave','--port',$selectedPort) -WorkingDirectory $projectRoot
} else {
    throw 'Robot6DOF.exe and .venv are missing. Build/install first; see README.md.'
}
Write-Output 'Opened local Master + Slave. In Slave, click Cho phep chay lai after DAT is received.'
