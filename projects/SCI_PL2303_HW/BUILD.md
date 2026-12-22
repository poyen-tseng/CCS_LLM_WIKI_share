# 匯入、建置與操作

使用 CCS 21.0.1、C2000 編譯器 25.11.1.LTS、C2000Ware 5.00.00.00。目標是 TMS320F280049C 的 C28xx_CPU1，Debug 組態、COFF ABI、RAM 連結。TI 支援檔保留原授權聲明。

## 建置

在 CCS 工作區定義路徑變數 `C2000WARE_ROOT`，指向 C2000Ware 5.00.00.00 根目錄，再匯入 [firmware/SCI_EX1](firmware/SCI_EX1)。

或從本目錄用 PowerShell 在暫存工作區匯入並建置，先替換前兩個路徑：

```powershell
$ccs = 'PATH_TO_CCS_INSTALLATION\ccs'
$ware = 'PATH_TO_C2000WARE_5_00_00_00'
$workspace = Join-Path $env:TEMP ('report6-ccs-' + [Guid]::NewGuid().ToString('N'))
$project = (Resolve-Path 'firmware\SCI_EX1').Path
& "$ccs\eclipse\ccs-server-cli.bat" '-workspace' $workspace '-application' 'projectImport' `
    '-ccs.location' $project '-ccs.copyIntoWorkspace' `
    '-ccs.definePathVariable' 'C2000WARE_ROOT' $ware '@global' '-ccs.autoBuild'
```

公開副本已用這個方法建置成功，`RX_BUF` 在 `0xA9EE`，與實驗時相同。這個新建的 `.out` 沒有上板。硬體證據來自實驗當時的版本，兩者的原始碼逐位元組相同，只有專案檔的 SDK 路徑寫法不同。

通訊程式在 `main.c`、`Init.c`、`Init.h`，依課程講義的 SCI 範例整理。`f28004x_defaultisr.c` 留有舊實驗的中斷程式，本專案沒有開啟任何中斷，不會執行到。

## 上板操作

1. 依 [README](README.md#設備與接線) 接線。兩條線閒置時都應約 3.3 V。
2. 把建置出的 `SCI_EX1.out` 載入 RAM 並執行。斷電後程式會消失，要重新載入。
3. 雙擊 [SCI_Tool.cmd](tools/pc_tool/SCI_Tool.cmd)，它會自動找到 PL2303GC。輸入 `30 31 32 33 41`，按 Transmit，應收到 `0003A`。
4. 要核對開發板收到的值，先暫停程式，從資料記憶體 `0xA9EE` 讀 5 個字組，再繼續執行。重新建置後先查 `.map` 確認位址。
5. 示波器設下降緣約 1.65 V、NORMAL、單次觸發，按一次 Transmit 抓一張波形。各張的設定見 [evidence/README.md](evidence/README.md#波形)。

## 電腦端小工具

只用 Windows 內建的 PowerShell 與 .NET 序列埠，不必安裝其他東西。`SCI_Tool.cmd` 只對這一次執行放寬 PowerShell 指令碼限制，不改系統設定。連續傳送用命令版，從本目錄執行：

```powershell
powershell -ExecutionPolicy Bypass -File tools\pc_tool\SciTool.ps1 -Cli -Hex "30 31 32 33 41" -Repeat 10
```

每次收發會記在小工具資料夾的 `sci_log.csv`。`相符 YES` 表示符合本程式的回傳規則，不是與送出內容相同。

不接硬體也能測收發邏輯，應顯示「失敗 0 項」：

```powershell
powershell -ExecutionPolicy Bypass -File tools\pc_tool\test_core.ps1
```
