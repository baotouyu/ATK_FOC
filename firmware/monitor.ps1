# Read USART1 text from the board's USB_TTL connector. Ctrl+C releases the port.
[CmdletBinding()]
param(
    [ValidatePattern('^COM[1-9][0-9]*$')]
    [string]$Port,
    [ValidateRange(0, 2147483647)]
    [int]$Seconds = 0
)

$ErrorActionPreference = 'Stop'
if (-not $Port) {
    $available = [IO.Ports.SerialPort]::GetPortNames()
    $matchesCH340 = @(Get-CimInstance Win32_PnPEntity -Filter "PNPClass='Ports'" |
        Where-Object { $_.DeviceID -like 'USB\VID_1A86&PID_7523*' -and $_.Name -match '\((COM\d+)\)$' } |
        ForEach-Object { [regex]::Match($_.Name, '\((COM\d+)\)$').Groups[1].Value } |
        Where-Object { $available -contains $_ })
    if ($matchesCH340.Count -ne 1) {
        throw "Expected one CH340 on USB_TTL, found $($matchesCH340.Count). Available ports: $($available -join ', '). Select one with -Port COMx."
    }
    $Port = $matchesCH340[0]
}

$serial = [IO.Ports.SerialPort]::new($Port, 115200, [IO.Ports.Parity]::None, 8, [IO.Ports.StopBits]::One)
$serial.Handshake = [IO.Ports.Handshake]::None
$serial.ReadTimeout = 250
try {
    $serial.Open()
    Write-Host "Listening on $Port (115200 8N1). Press Ctrl+C to stop."
    $timer = [Diagnostics.Stopwatch]::StartNew()
    while ($Seconds -eq 0 -or $timer.Elapsed.TotalSeconds -lt $Seconds) {
        try {
            $line = $serial.ReadLine().TrimEnd([char]13)
            '[{0:yyyy-MM-dd HH:mm:ss.fff}] {1}' -f (Get-Date), $line
        } catch [TimeoutException] {
            continue
        }
    }
} finally {
    $serial.Dispose()
}
