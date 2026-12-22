# SciCore.ps1  電腦端收發功能（視窗版與命令版共用）
# 只用 Windows 內建 .NET 序列埠，9600 8N1、無流量控制。

function Get-SciPort {
    # 依裝置名稱找傳輸線，不寫死 COM 編號；找不到或超過一條就停止
    $found = @(Get-CimInstance Win32_PnPEntity -Filter "Name LIKE '%PL2303GC%'" |
        Where-Object { $_.Name -match '\((COM\d+)\)' } |
        ForEach-Object { [pscustomobject]@{ Port = [regex]::Match($_.Name, '\((COM\d+)\)').Groups[1].Value; Name = $_.Name } })
    if ($found.Count -eq 0) { throw '找不到 PL2303GC 傳輸線' }
    if ($found.Count -gt 1) { throw "找到 $($found.Count) 條 PL2303GC 傳輸線，請只留一條" }
    $found[0]
}

function ConvertFrom-HexText([string]$Text) {
    $parts = @($Text.Trim() -split '[\s,]+' | Where-Object { $_ -ne '' })
    if ($parts.Count -eq 0) { throw '沒有輸入資料' }
    foreach ($p in $parts) { if ($p -notmatch '^(0x)?[0-9A-Fa-f]{1,2}$') { throw "不是有效的十六進位位元組：$p" } }
    , [byte[]]@($parts | ForEach-Object { [Convert]::ToByte(($_ -replace '^0x', ''), 16) })
}

function ConvertTo-SciHex([byte[]]$Bytes)  { (@($Bytes | ForEach-Object { $_.ToString('X2') })) -join ' ' }
function ConvertTo-SciDec([byte[]]$Bytes)  { (@($Bytes | ForEach-Object { [string]$_ })) -join ' ' }
function ConvertTo-SciChar([byte[]]$Bytes) { -join @($Bytes | ForEach-Object { if ($_ -ge 32 -and $_ -le 126) { [char]$_ } else { '.' } }) }

function Open-SciPort([string]$PortName) {
    $sp = New-Object System.IO.Ports.SerialPort $PortName, 9600, ([System.IO.Ports.Parity]::None), 8, ([System.IO.Ports.StopBits]::One)
    $sp.Handshake = [System.IO.Ports.Handshake]::None
    $sp.WriteTimeout = 1000
    $sp.Open()
    $sp
}

function Invoke-SciTransaction($Port, [byte[]]$Send, [int]$TimeoutMs = 2000) {
    # 一次寫出整組資料，最多等 $TimeoutMs；不重送、不沿用舊資料
    $stale = [int]$Port.BytesToRead
    $Port.DiscardInBuffer()
    $time = Get-Date
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $Port.Write($Send, 0, $Send.Length)
    $rx = New-Object 'System.Collections.Generic.List[byte]'
    $done = -1
    while ($sw.ElapsedMilliseconds -lt $TimeoutMs) {
        $n = [int]$Port.BytesToRead
        if ($n -gt 0) {
            $buf = New-Object byte[] $n
            $got = $Port.Read($buf, 0, $n)
            for ($i = 0; $i -lt $got; $i++) { $rx.Add($buf[$i]) }
        }
        # 收到 5 筆後再聽 50 ms，確認沒有多出來的資料
        if ($rx.Count -ge 5) {
            if ($done -lt 0) { $done = $sw.ElapsedMilliseconds }
            elseif ($sw.ElapsedMilliseconds - $done -ge 50) { break }
        }
        Start-Sleep -Milliseconds 2
    }
    $received = $rx.ToArray()
    # 判定依講義第 31 頁程式：前 3 筆固定 0x30，第 4、5 筆照收到的內容
    $match = 'N/A'
    if ($Send.Length -eq 5) {
        $want = [byte[]](0x30, 0x30, 0x30, $Send[3], $Send[4])
        $match = if ((ConvertTo-SciHex $received) -ceq (ConvertTo-SciHex $want)) { 'YES' } else { 'NO' }
    }
    [pscustomobject]@{
        Time = $time; Sent = $Send; Received = $received; Count = $received.Length
        Match = $match; StaleBytes = $stale; ElapsedMs = $(if ($done -ge 0) { $done } else { $sw.ElapsedMilliseconds })
    }
}

function Add-SciLog([string]$Csv, [string]$PortName, [string]$Label, $Result) {
    [pscustomobject][ordered]@{
        time           = $Result.Time.ToString('yyyy-MM-dd HH:mm:ss.fff')
        label          = $Label
        com            = $PortName
        sent_hex       = ConvertTo-SciHex $Result.Sent
        sent_dec       = ConvertTo-SciDec $Result.Sent
        received_hex   = ConvertTo-SciHex $Result.Received
        received_dec   = ConvertTo-SciDec $Result.Received
        received_char  = ConvertTo-SciChar $Result.Received
        received_count = $Result.Count
        match          = $Result.Match
        stale_bytes    = $Result.StaleBytes
        elapsed_ms     = $Result.ElapsedMs
    } | Export-Csv -Path $Csv -Append -NoTypeInformation -Encoding UTF8
}
