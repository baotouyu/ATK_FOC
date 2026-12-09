# USB_TTL 串口日志与交互终端。
[CmdletBinding(DefaultParameterSetName='Monitor')]
param(
    [ValidatePattern('^COM[1-9][0-9]*$')]
    [string]$Port,
    [ValidateRange(1, 4000000)]
    [int]$BaudRate = 1000000,
    [Parameter(ParameterSetName='Monitor')]
    [ValidateRange(0, 2147483647)]
    [int]$Seconds = 0,
    [Parameter(ParameterSetName='Monitor')]
    [ValidatePattern('\A(?:OBS (?:CONFIG|LIVE|DATA|TEST [1-5]|RUN [1-4]|JOG -?600?)|START(?: TEST)?|UP|DOWN|STATUS|STOP|CLEAR|TRACE|(?:JOG|TIMING) [+-]?[0-9]+ [0-9]+ [0-9]+ [0-9]+ [+-]?[0-9]+)\z')]
    [string]$Command,
    [Parameter(Mandatory, ParameterSetName='Terminal')]
    [switch]$Terminal
)

$ErrorActionPreference = 'Stop'
function Save-Trace($Serial) {
    $lines = [Collections.Generic.List[string]]::new()
    $metadata = ''
    $timing = ''
    $count = 0
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $Serial.WriteLine('TRACE')
    while ($timer.Elapsed.TotalSeconds -lt 45) {
        try { $row = $Serial.ReadLine().TrimEnd([char]13) }
        catch [TimeoutException] { continue }
        if ($row -match '^ERR (?:TRACE|COMMAND)') { throw $row }
        if ($row -match '^TRACE rows=(\d+) rpm=(-?\d+) faults=\d+$') {
            $metadata = $row
            $count = [int]$Matches[1]
            $rpm = $Matches[2]
        } elseif ($metadata -and $row.StartsWith('TIMING ')) {
            $timing = $row
        } elseif ($metadata -and $row.StartsWith('time_us,')) {
            $lines.Add($row)
        } elseif ($lines.Count -and $row -eq 'END TRACE') {
            if (!$timing -or $lines.Count -ne $count + 1) { throw '采样行数或计时记录不完整。' }
            $dir = [IO.Directory]::CreateDirectory((Join-Path $PSScriptRoot '..\实板记录'))
            $name = 'jog_{0}_{1:yyyyMMdd_HHmmss_fff}' -f $rpm,(Get-Date)
            $path = Join-Path $dir.FullName $name
            [IO.File]::WriteAllLines("$path.csv", $lines)
            [IO.File]::WriteAllLines("$path.txt", [string[]]@($metadata,$timing))
            Write-Host "已保存 $count 行：$path.csv"
            return
        } elseif ($lines.Count) {
            if ($row -notmatch '^-?\d+(,-?\d+){14}$') { throw "采样行格式错误：$row" }
            $lines.Add($row)
        }
    }
    throw '等待采样导出超时。'
}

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
obs config  查编译方案    obs live  查估算与实际角度来源    obs test 1..5  停机自测    obs jog ±60 或 ±600  点动采集，obs data 导出原始帧    obs run 1..4  停机回放
start  从 60 rpm 启动    up  加一档    down  减一档    start test  限时 60 秒启动
limits 母线下限mV 母线上限mV 相电流上限mA 板温上限°C   设置本窗口的保护参数
jog 转速rpm   使用上述参数点动 500 ms，也可输入完整的五参数 JOG 命令
timing 转速rpm   在输出关闭时按相同参数测量 500 ms 控制时序
trace   停机后将本次点动的波形和计时记录保存到项目的实板记录目录
'@
    $limits = ''
    $line = ''
    $incoming = ''
    [Console]::WriteLine("已连接 $($Serial.PortName)，$($Serial.BaudRate) 8N1。输入 help 查看命令。")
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
                    '^TRACE$' {
                        try { Save-Trace $Serial } catch { [Console]::WriteLine($_.Exception.Message) }
                        break
                    }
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
                    '^(OBS (?:CONFIG|LIVE|DATA|TEST [1-5]|RUN [1-4]|JOG -?600?)|START(?: TEST)?|UP|DOWN|STATUS|STOP|CLEAR|(?:JOG|TIMING) [+-]?[0-9]+ [0-9]+ [0-9]+ [0-9]+ [+-]?[0-9]+)$' {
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

$serial = [IO.Ports.SerialPort]::new($Port, $BaudRate, [IO.Ports.Parity]::None, 8, [IO.Ports.StopBits]::One)
$serial.Handshake = [IO.Ports.Handshake]::None
$serial.ReadBufferSize = 65536
$serial.ReadTimeout = 250
try {
    try { $serial.Open() }
    catch [System.UnauthorizedAccessException] { throw "无法打开 $Port，请先关闭占用它的串口窗口。" }
    if ($BaudRate -eq 1000000) { $serial.WriteLine('SCOPE OFF') }
    if ($Terminal) {
        Start-SerialTerminal $serial
        return
    }
    if ($Command -eq 'TRACE') {
        Save-Trace $serial
        return
    }
    if ($Command) {
        $serial.WriteLine($Command.ToUpperInvariant())
    }
    Write-Host "正在读取 $Port 的日志（$BaudRate 8N1），按 Ctrl+C 退出。"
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
