# SciTool.ps1  SCI 測試工具（替代 LabVIEW SCI_TEST_2）
# 視窗：SCI_Tool.cmd
# 命令：powershell -ExecutionPolicy Bypass -File SciTool.ps1 -Cli -Hex "30 31 32 33 41" -Repeat 1 -Label E2 -Csv log.csv
param(
    [switch]$Cli,
    [string]$Hex = '30 31 32 33 41',
    [int]$Repeat = 1,
    [string]$Label = '',
    [string]$Csv = (Join-Path $PSScriptRoot 'sci_log.csv'),
    [switch]$AutoSend,      # 視窗開啟後按一次 Transmit
    [string]$SaveShot = ''  # 配合 -AutoSend：把視窗存成 PNG 後關閉
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'SciCore.ps1')

if ($Cli) {
    $bytes = ConvertFrom-HexText $Hex
    $dev = Get-SciPort
    Write-Output "使用 $($dev.Name)"
    $sp = Open-SciPort $dev.Port
    $bad = 0
    try {
        for ($i = 1; $i -le $Repeat; $i++) {
            $r = Invoke-SciTransaction $sp $bytes
            Add-SciLog $Csv $dev.Port $Label $r
            $text = if ($r.Count -eq 0) { '未收到' } else { "$(ConvertTo-SciHex $r.Received)  ""$(ConvertTo-SciChar $r.Received)""" }
            Write-Output ("{0,3}/{1}  送出 {2}  收到 {3}  筆數 {4}  相符 {5}" -f $i, $Repeat, (ConvertTo-SciHex $r.Sent), $text, $r.Count, $r.Match)
            if ($r.Match -ne 'YES') { $bad++ }
        }
    } finally { $sp.Close(); $sp.Dispose() }
    Write-Output "完成 $Repeat 次，不相符 $bad 次；紀錄：$Csv"
    exit $(if ($bad) { 1 } else { 0 })
}

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()
$form = New-Object System.Windows.Forms.Form
$form.Text = 'SCI 測試工具（替代 LabVIEW SCI_TEST_2）'
$form.ClientSize = New-Object System.Drawing.Size 720, 430
$form.FormBorderStyle = 'FixedSingle'; $form.MaximizeBox = $false
$form.BackColor = [System.Drawing.Color]::White
$form.Font = New-Object System.Drawing.Font 'Microsoft JhengHei UI', 11

function Add-Box($Parent, [string]$Caption, [int]$X, [int]$Y, [int]$W, [bool]$ReadOnly = $true, [string]$Text = '') {
    $l = New-Object System.Windows.Forms.Label
    $l.Text = $Caption; $l.AutoSize = $true; $l.Location = New-Object System.Drawing.Point $X, $Y
    $b = New-Object System.Windows.Forms.TextBox
    $b.Location = New-Object System.Drawing.Point $X, ($Y + 24); $b.Width = $W; $b.ReadOnly = $ReadOnly; $b.Text = $Text
    $b.AccessibleName = $Caption
    $Parent.Controls.Add($l); $Parent.Controls.Add($b)
    $b
}
function Add-Group([string]$Caption, [int]$X, [int]$Y, [int]$W, [int]$H) {
    $g = New-Object System.Windows.Forms.GroupBox
    $g.Text = $Caption; $g.Location = New-Object System.Drawing.Point $X, $Y; $g.Size = New-Object System.Drawing.Size $W, $H
    $form.Controls.Add($g); $g
}

$gSet = Add-Group 'Port settings' 12 8 200 370
$lp = New-Object System.Windows.Forms.Label
$lp.Text = 'PORT Selection'; $lp.AutoSize = $true; $lp.Location = New-Object System.Drawing.Point 12, 26
$cbPort = New-Object System.Windows.Forms.ComboBox
$cbPort.DropDownStyle = 'DropDownList'; $cbPort.Width = 170; $cbPort.Location = New-Object System.Drawing.Point 12, 50
$cbPort.AccessibleName = 'PORT Selection'
$gSet.Controls.Add($lp); $gSet.Controls.Add($cbPort)
[void](Add-Box $gSet 'baud rate' 12 82 170 $true '9600')
[void](Add-Box $gSet 'data bits' 12 138 170 $true '8')
[void](Add-Box $gSet 'parity' 12 194 170 $true 'None')
[void](Add-Box $gSet 'stop bits' 12 250 170 $true '1.0')
[void](Add-Box $gSet 'flow control' 12 306 170 $true 'None')

$gTx = Add-Group 'Transmission' 224 8 484 172
$txHex = Add-Box $gTx 'Transmission data (Hex)' 12 26 290 $false $Hex
$txDec = Add-Box $gTx 'Transmission data (Dec)' 12 88 290
$txCnt = Add-Box $gTx 'Transmit count' 318 26 150
$btn = New-Object System.Windows.Forms.Button
$btn.Text = 'Transmit'; $btn.Location = New-Object System.Drawing.Point 318, 100; $btn.Size = New-Object System.Drawing.Size 150, 42
$gTx.Controls.Add($btn)

$gRx = Add-Group 'Receive' 224 186 484 192
$rxChar = Add-Box $gRx 'Receive data (Char)' 12 26 290
$rxDec = Add-Box $gRx 'Receive data (Dec)' 12 80 290
$rxHex = Add-Box $gRx 'Receive data (Hex)' 12 134 290
$rxCnt = Add-Box $gRx 'Receive count' 318 26 150
$fin = New-Object System.Windows.Forms.Button
$fin.Text = 'FINISH'; $fin.Location = New-Object System.Drawing.Point 318, 130; $fin.Size = New-Object System.Drawing.Size 150, 42
$gRx.Controls.Add($fin)

$status = New-Object System.Windows.Forms.Label
$status.Location = New-Object System.Drawing.Point 14, 390; $status.Size = New-Object System.Drawing.Size 694, 28
$status.AccessibleName = '狀態'
$form.Controls.Add($status)

$script:sp = $null
$showTx = {
    try { $b = ConvertFrom-HexText $txHex.Text; $txDec.Text = ConvertTo-SciDec $b; $txCnt.Text = [string]$b.Length }
    catch { $txDec.Text = ''; $txCnt.Text = '' }
}
$txHex.Add_TextChanged($showTx)
$btn.Add_Click({
    foreach ($b in $rxChar, $rxDec, $rxHex, $rxCnt) { $b.Text = '' }   # 先清掉上一次的結果
    $status.ForeColor = [System.Drawing.Color]::Black
    try {
        $bytes = ConvertFrom-HexText $txHex.Text
        if (-not $script:sp) { $script:sp = Open-SciPort ([string]$cbPort.SelectedItem) }
        $status.Text = '已送出，等待回傳…'; $form.Refresh()
        $r = Invoke-SciTransaction $script:sp $bytes
        Add-SciLog $Csv ([string]$cbPort.SelectedItem) $Label $r
        $rxCnt.Text = [string]$r.Count
        if ($r.Count -eq 0) {
            $status.ForeColor = [System.Drawing.Color]::Firebrick
            $status.Text = "$($r.Time.ToString('HH:mm:ss')) 未收到（等待 2 秒）"
        } else {
            $rxChar.Text = ConvertTo-SciChar $r.Received; $rxDec.Text = ConvertTo-SciDec $r.Received; $rxHex.Text = ConvertTo-SciHex $r.Received
            $status.Text = "$($r.Time.ToString('yyyy-MM-dd HH:mm:ss')) 收到 $($r.Count) 筆，與程式規則相符：$($r.Match)"
        }
    } catch {
        $status.ForeColor = [System.Drawing.Color]::Firebrick
        $status.Text = "錯誤：$($_.Exception.Message)"
    }
})
$fin.Add_Click({ $form.Close() })
$form.Add_FormClosed({ if ($script:sp) { $script:sp.Close(); $script:sp.Dispose() } })
$form.Add_Shown({
    & $showTx
    try {
        $dev = Get-SciPort
        [void]$cbPort.Items.Add($dev.Port); $cbPort.SelectedIndex = 0
        $status.Text = "已找到 $($dev.Name)"
    } catch {
        $btn.Enabled = $false
        $status.ForeColor = [System.Drawing.Color]::Firebrick
        $status.Text = $_.Exception.Message
    }
    if ($AutoSend -and $btn.Enabled) { $form.Refresh(); $btn.PerformClick() }
    if ($SaveShot) {
        $form.Refresh()
        $bmp = New-Object System.Drawing.Bitmap $form.Width, $form.Height
        $form.DrawToBitmap($bmp, (New-Object System.Drawing.Rectangle 0, 0, $form.Width, $form.Height))
        $bmp.Save($SaveShot, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
        $form.Close()
    }
})
[void]$form.ShowDialog()
