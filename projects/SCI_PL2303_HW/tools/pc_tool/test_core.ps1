# test_core.ps1  離線測試：用假的序列埠測收發邏輯，不開任何 COM，不產生實驗證據
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'SciCore.ps1')
$script:fail = 0
function Check([string]$Name, $Got, $Want) {
    $ok = "$Got" -ceq "$Want"; if (-not $ok) { $script:fail++ }
    Write-Output ("{0}  {1}  got=[{2}] want=[{3}]" -f $(if ($ok) { 'PASS' } else { 'FAIL' }), $Name, $Got, $Want)
}
Add-Type -TypeDefinition @"
using System; using System.Collections.Generic;
public class FakePort {
    public List<byte> Rx = new List<byte>(); public List<byte> Tx = new List<byte>();
    public byte[] Reply; public int Writes;
    public int BytesToRead { get { return Rx.Count; } }
    public void DiscardInBuffer() { Rx.Clear(); }
    public void Write(byte[] b, int o, int n) { Writes++; for (int i = 0; i < n; i++) Tx.Add(b[o + i]); if (Reply != null) Rx.AddRange(Reply); }
    public int Read(byte[] b, int o, int n) { int k = Math.Min(n, Rx.Count); for (int i = 0; i < k; i++) b[o + i] = Rx[i]; Rx.RemoveRange(0, k); return k; }
}
"@
function New-Fake($Reply) { $p = New-Object FakePort; if ($Reply) { $p.Reply = [byte[]]$Reply }; $p }

$a = ConvertFrom-HexText '30 31 32 33 41'
Check 'hex parse' (ConvertTo-SciDec $a) '48 49 50 51 65'
Check 'hex single' (ConvertFrom-HexText '41').Length 1
foreach ($bad in '', 'ZZ', '123') { $m = 'accepted'; try { [void](ConvertFrom-HexText $bad) } catch { $m = 'rejected' }; Check "bad hex [$bad]" $m 'rejected' }

$p = New-Fake (0x30, 0x30, 0x30, 0x33, 0x41); $r = Invoke-SciTransaction $p $a
Check 'good reply' "$($r.Match) $($r.Count) $(ConvertTo-SciChar $r.Received)" 'YES 5 0003A'
Check 'one write' "$($p.Writes) $($p.Tx.Count)" '1 5'
$p = New-Fake (0x30, 0x31, 0x32, 0x33, 0x41); $r = Invoke-SciTransaction $p $a
Check 'plain echo is not a match' $r.Match 'NO'
$p = New-Fake (0x30, 0x30, 0x30, 0x33, 0x41, 0x30); $r = Invoke-SciTransaction $p $a
Check 'extra byte' "$($r.Match) $($r.Count)" 'NO 6'
$p = New-Fake $null; $p.Rx.AddRange([byte[]](0x30, 0x30, 0x30, 0x33, 0x41)); $r = Invoke-SciTransaction $p $a
Check 'no reply, old data ignored' "$($r.Match) $($r.Count) stale=$($r.StaleBytes) writes=$($p.Writes)" 'NO 0 stale=5 writes=1'
Check 'timeout about 2 s' ($r.ElapsedMs -ge 2000 -and $r.ElapsedMs -lt 2300) 'True'
$p = New-Fake (0x30, 0x30); $r = Invoke-SciTransaction $p $a 300
Check 'partial reply' "$($r.Match) $($r.Count)" 'NO 2'
$csv = Join-Path $env:TEMP "sci_test_$PID.csv"
Add-SciLog $csv 'FAKE' 'offline' $r; Add-SciLog $csv 'FAKE' 'offline' $r
$rows = @(Import-Csv $csv -Encoding UTF8); Remove-Item $csv
Check 'csv' "$($rows.Count) $($rows[0].received_hex) $($rows[0].match)" '2 30 30 NO'
Write-Output "失敗 $script:fail 項"; exit $script:fail
