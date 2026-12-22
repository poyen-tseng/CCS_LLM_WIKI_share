# 匯入、建置與操作

使用 CCS 21.0.1、C2000 編譯器 25.11.1.LTS、C2000Ware 5.00.00.00。目標是 TMS320F280049C 的 C28xx_CPU1，Debug 組態、COFF ABI、RAM 連結。TI 支援檔保留原授權聲明。

## 建置

在 CCS 工作區定義路徑變數 `C2000WARE_ROOT`，指向 C2000Ware 5.00.00.00 根目錄，再匯入 [firmware/I2C_MCP4551_HW](firmware/I2C_MCP4551_HW)。

或從本目錄用 PowerShell 在暫存工作區匯入並建置，先替換前兩個路徑：

```powershell
$ccs = 'PATH_TO_CCS_INSTALLATION\ccs'
$ware = 'PATH_TO_C2000WARE_5_00_00_00'
$workspace = Join-Path $env:TEMP ('report5-ccs-' + [Guid]::NewGuid().ToString('N'))
$project = (Resolve-Path 'firmware\I2C_MCP4551_HW').Path
& "$ccs\eclipse\ccs-server-cli.bat" '-workspace' $workspace '-application' 'projectImport' `
    '-ccs.location' $project '-ccs.copyIntoWorkspace' `
    '-ccs.definePathVariable' 'C2000WARE_ROOT' $ware '@global' '-ccs.autoBuild'
```

公開副本已用這個方法建置成功，`g_ctl` 在 `0xA9C0`、`g_st` 在 `0xA9C9`，與實驗時相同。這個新建的 `.out` 沒有上板；硬體證據來自實驗當時的版本，兩者的 `.c`／`.h` 逐位元組相同，只有專案檔的 SDK 路徑寫法不同。

## 不需硬體的測試

[host_test/test_flow.c](host_test/test_flow.c) 用模擬的 MCP4551 測試 `wiper_flow.c` 的寫入條件。在 Visual Studio 的 x64 命令列中，從本目錄執行：

```bat
cl /nologo /W4 /Ifirmware\I2C_MCP4551_HW host_test\test_flow.c firmware\I2C_MCP4551_HW\wiper_flow.c /Fe:test_flow.exe
.\test_flow.exe
```

預期輸出 `checks=3163 fails=0`。這只證明流程邏輯，不代表 I²C 硬體正常。

## 上板操作

程式開機後不送任何 I²C，等待除錯器寫 `g_ctl.cmd`。重新建置後先查 `.map` 確認下列位址，載入後先確認 `0xA9C9` 為 `0x4551`。

| 位址 | 名稱 | 內容 |
| --- | --- | --- |
| 0xA9C0 | cmd | 命令，最後才寫 |
| 0xA9C1、0xA9C2 | key1、key2 | `0xA55A`、`0x5AA5` |
| 0xA9C3 | orig | 已存檔的原值，必須是 `0x0080` |
| 0xA9C4 | e5Pass | `0xE5A5`，時序量測通過才填 |
| 0xA9C5 | saved | `0x5AFE`，原值與寫入次數已存檔才填 |
| 0xA9C6、0xA9C7 | priorTest、priorRestore | 這次載入之前已做過的測試、復原次數 |
| 0xA9C8 | hwClear | `0xE0A5`，接線核對通過才填 |
| 0xA9C9 起 30 字 | g_st | 狀態，欄位見 [wiper_flow.h](firmware/I2C_MCP4551_HW/wiper_flow.h) |

| cmd | 動作 | 會寫晶片 |
| --- | --- | --- |
| 1 | 讀 00h 兩次，再讀 04h | 否 |
| 2 | 讀 00h 一次 | 否 |
| 3 | 讀 04h 一次 | 否 |
| 9 | 鎖定寫入 | 否 |
| 0x0A01 | 00h 寫 `0040` | 是，限一次 |
| 0x0A02 | 00h 復原 `0080` | 是，限一次 |

`result`（0xA9CC）：0 正常、1 匯流排非閒置、2 NACK、3 仲裁遺失、4 逾時、5 超範圍、6 兩次讀值不同、7 非預期值、8 TCON 不符、10 寫入條件不足、11 未知命令。

1. `cmd=1`。須 `result=0`、兩次都是 `00 80`、`wrCount`（0xA9D4）為 0。存下讀值。
2. 示波器設 CH2 下降緣約 1.65 V、NORMAL、單次觸發。每次 `cmd=2` 量一段時序。超出限值就停止。
3. 填好 key1 到 hwClear，最後寫 `cmd=0x0A01`。接著 `cmd=2`，須讀到 `0040`。
4. 重新填各欄，最後寫 `cmd=0x0A02`。接著 `cmd=2`，須讀到 `0080` 且 `finalOk`（0xA9E4）為 1。
5. `cmd=9`，再釋放 XDS110。

授權欄位每次使用後都會清除。寫入不會自動重送。遇到 NACK、逾時、仲裁遺失或斷電就停下來保存狀態，不盲目復原。

原始碼註解提到的 `spec v1.3`、`OPERATION_v1.3.md`、E0、E5 是實驗內部文件的名稱，未公開。E0 是接線核對，E5 是時序量測，操作所需內容已寫在本頁。
