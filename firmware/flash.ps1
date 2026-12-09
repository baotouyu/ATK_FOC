# Build and flash this project's Intel HEX using pyOCD and SWD.
[CmdletBinding(SupportsShouldProcess)]
param(
    [ValidateRange(1, 50000000)]
    [int]$Frequency = 1000000,
    [string]$ProbeId,
    [ValidateSet('EMF_PLL','SMO','FLUX','EKF','HFI')]
    [string]$Observer
)

$ErrorActionPreference = 'Stop'
$pyocd = Join-Path $env:LOCALAPPDATA 'ATK-FirmwareTools\pyocd\Scripts\pyocd.exe'
if (-not (Test-Path -LiteralPath $pyocd -PathType Leaf)) {
    $pyocd = (Get-Command pyocd.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
}

$buildArgs = @()
$imagePath = 'build\atk_foc.hex'
if ($Observer) {
    $buildArgs += $Observer.ToUpperInvariant()
    $imagePath = "build\$Observer\atk_foc.hex"
}
& (Join-Path $PSScriptRoot 'build.cmd') @buildArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$image = (Get-Item -LiteralPath (Join-Path $PSScriptRoot $imagePath)).FullName
$loadArgs = @('load', '--no-wait', '-t', 'stm32f407igtx', '-f', $Frequency,
              '-O', 'dap_protocol=swd', '-O', 'auto_unlock=false', '--erase', 'sector')
if ($ProbeId) { $loadArgs += @('--uid', $ProbeId) }
if ($PSCmdlet.ShouldProcess('STM32F407IGT6', "Flash $image over SWD at $Frequency Hz")) {
    & $pyocd @loadArgs $image
    exit $LASTEXITCODE
}
