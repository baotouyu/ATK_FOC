# USB_TTL 串口日志与交互终端。
[CmdletBinding(DefaultParameterSetName='Monitor')]
param(
    [ValidatePattern('^COM[1-9][0-9]*$')]
    [string]$Port,
    [Parameter(ParameterSetName='Monitor')]
    [ValidateRange(0, 2147483647)]
    [int]$Seconds = 0,
    [Parameter(ParameterSetName='Monitor')]
    [ValidatePattern('\A(?:STATUS|STOP|CLEAR|(?:JOG|TIMING) [+-]?[0-9]+ [0-9]+ [0-9]+ [0-9]+ [+-]?[0-9]+)\z')]
    [string]$Command,
    [Parameter(Mandatory, ParameterSetName='Terminal')]
    [switch]$Terminal
)

$ErrorActionPreference = 'Stop'
function Show-TerminalPrompt([string]$Line) {
    # 保留一列，避免编辑行在窗口右端自动换行。
    $visible = [Math]::Max(1, [Console]::WindowWidth - 7)
    if ($Line.Length -gt $visible) { $Line = $Line.Substring($Line.Length - $visible) }
    [Console]::Write(("`rfoc> " + $Line + " `b"))
}

function Start-SerialTerminal($Serial) {
    if ([Console]::IsInputRedirected -or [Console]::IsOutputRedirected) {
        throw '请从终端窗口运行，或双击 terminal.cmd。'
    }
    $helpText = @'
status  查状态    stop  关断输出    clear  确认故障    exit  退出
limits 母线下限mV 母线上限mV 相电流上限mA 板温上限°C   设置本窗口的保护参数
jog 转速rpm   使用上述参数点动 500 ms，也可输入完整的五参数 JOG 命令
timing 转速rpm   在输出关闭时按相同参数测量 500 ms 控制时序
'@
    $limits = ''
    $line = ''
    $incoming = ''
    [Console]::WriteLine("已连接 $($Serial.PortName)，115200 8N1。输入 help 查看命令。")
    Show-TerminalPrompt $line
    while ($true) {
        $incoming += $Serial.ReadExisting()
        $end = $incoming.IndexOf("`n")
        if ($end -ge 0) {
            [Console]::Write(("`r" + (' ' * [Math]::Min(5 + $line.Length, [Math]::Max(1, [Console]::WindowWidth - 1))) + "`r"))
            while ($end -ge 0) {
                [Console]::WriteLine($incoming.Substring(0, $end).TrimEnd([char]13))
                $incoming = $incoming.Substring($end + 1)
                $end = $incoming.IndexOf("`n")
            }
            Show-TerminalPrompt $line
        }
        while ([Console]::KeyAvailable) {
            $key = [Console]::ReadKey($true)
            if ($key.Key -eq 'Enter') {
                [Console]::WriteLine()
                $commandLine = ($line.Trim() -replace '\s+', ' ').ToUpperInvariant()
                $line = ''
                switch -Regex ($commandLine) {
                    '^$' { break }
                    '^EXIT$' { return }
                    '^HELP$' { [Console]::WriteLine($helpText); break }
                    '^LIMITS (\d+ \d+ \d+ [+-]?\d+)$' {
                        $limits = $Matches[1]
                        [Console]::WriteLine("本次点动保护参数：$limits")
                        break
                    }
                    '^LIMITS(?: |$)' {
                        $limits = ''
                        [Console]::WriteLine('请重新输入四个整数参数，格式见 help。')
                        break
                    }
                    '^(JOG|TIMING) ([+-]?[0-9]+)$' {
                        if ($limits) { $Serial.WriteLine("$commandLine $limits") }
                        else { [Console]::WriteLine('请先输入 limits 和四个保护参数，格式见 help。') }
                        break
                    }
                    '^(STATUS|STOP|CLEAR|(?:JOG|TIMING) [+-]?[0-9]+ [0-9]+ [0-9]+ [0-9]+ [+-]?[0-9]+)$' {
                        $Serial.WriteLine($commandLine)
                        break
                    }
                    default { [Console]::WriteLine('命令或参数格式有误，输入 help 查看用法。') }
                }
            } elseif ($key.Key -eq 'Backspace') {
                if ($line.Length) { $line = $line.Substring(0, $line.Length - 1) }
            } elseif ($key.KeyChar -ge [char]32 -and $key.KeyChar -le [char]126) {
                $line += $key.KeyChar
            } else { continue }
            Show-TerminalPrompt $line
        }
        Start-Sleep -Milliseconds 20
    }
}

if (-not $Port) {
    $available = [IO.Ports.SerialPort]::GetPortNames()
    $matchesCH340 = @(Get-CimInstance Win32_PnPEntity -Filter "PNPClass='Ports'" |
        Where-Object { $_.DeviceID -like 'USB\VID_1A86&PID_7523*' -and $_.Name -match '\((COM\d+)\)$' } |
        ForEach-Object { [regex]::Match($_.Name, '\((COM\d+)\)$').Groups[1].Value } |
        Where-Object { $available -contains $_ })
    if ($matchesCH340.Count -ne 1) {
        throw "检测到 $($matchesCH340.Count) 个 CH340。可用端口为 $($available -join ', ')。请用 -Port COMx 指定。"
    }
    $Port = $matchesCH340[0]
}

$serial = [IO.Ports.SerialPort]::new($Port, 115200, [IO.Ports.Parity]::None, 8, [IO.Ports.StopBits]::One)
$serial.Handshake = [IO.Ports.Handshake]::None
$serial.ReadTimeout = 250
try {
    try { $serial.Open() }
    catch [System.UnauthorizedAccessException] { throw "无法打开 $Port，请先关闭占用它的串口窗口。" }
    if ($Terminal) {
        Start-SerialTerminal $serial
        return
    }
    if ($Command) {
        $serial.WriteLine($Command.ToUpperInvariant())
    }
    Write-Host "正在读取 $Port 的日志（115200 8N1），按 Ctrl+C 退出。"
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
