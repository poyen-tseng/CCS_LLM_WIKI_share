# 匯入與建置

使用 TI Code Composer Studio 21.0.1、C2000 編譯器 25.11.1.LTS 及 C2000Ware 5.00.00.00。目標是 TMS320F280049C 的 C28xx_CPU1，使用 Debug 組態、COFF ABI 與 RAM linker。TI 支援檔保留原授權聲明。C2000Ware 標頭從使用者安裝的 SDK 取得。[C2000Ware](https://www.ti.com/tool/C2000WARE)

1. 在 CCS 的工作區定義 `C2000WARE_ROOT` 路徑變數，指向 C2000Ware 5.00.00.00 根目錄。Debug 的 include 路徑從它解析 `device_support/f28004x/common/include` 和 `device_support/f28004x/headers/include`。
2. 匯入 [firmware/ADC_DAC_PGA_HW](firmware/ADC_DAC_PGA_HW)。在 [Init.h](firmware/ADC_DAC_PGA_HW/Init.h) 選 `HW_PART=10`（項目 1、2 內參考）、`11`（項目 1、2 外參考）、`3`（項目 3）、`4`（項目 4，預設）或 `5`（項目 5）。
3. 切換數值後執行 Clean 再 Build，確認產生新的 `Debug/ADC_DAC_PGA_HW.out`。用專案的 [XDS110 目標設定](firmware/ADC_DAC_PGA_HW/targetConfigs/TMS320F280049C.ccxml) 載入 RAM，依 [接線與量測說明](README.md#設備與接線) 切換組態，並從 CCS Expressions 核對板上 `hwPart`。

也可從 Windows PowerShell 用 CCS 21 的 headless CLI 在暫存工作區匯入並建置目前選定的版本。從本目錄執行並替換前兩個安裝路徑。

```powershell
$ccs = 'PATH_TO_CCS_INSTALLATION\ccs'
$ware = 'PATH_TO_C2000WARE_5_00_00_00'
$workspace = Join-Path $env:TEMP ('report4-ccs-' + [Guid]::NewGuid().ToString('N'))
$project = (Resolve-Path 'firmware\ADC_DAC_PGA_HW').Path
& "$ccs\eclipse\ccs-server-cli.bat" '-workspace' $workspace '-application' 'projectImport' `
    '-ccs.location' $project '-ccs.copyIntoWorkspace' `
    '-ccs.definePathVariable' 'C2000WARE_ROOT' $ware '@global' '-ccs.autoBuild'
```

## 項目 3 的端點統計

歷史端點統計使用獨立的 [firmware/ADC_DAC_PGA_R3_stats](firmware/ADC_DAC_PGA_R3_stats)，它保留當時的四份實驗原始碼。匯入後用 Debug 建置，`HW_PART` 已設為 3。待電壓穩定後在 CCS 令 `statReset=1`，約 60 秒後讀 `adcStatCount`、`adcStatMin`、`adcStatMax`、`adcHistLo`、`adcHistHi` 及 `adcOvfCount`。低端直方圖涵蓋 0–63，高端涵蓋 4032–4095。原 3.3 V 實測碼落在高端直方圖下界之外，另以 CCS 不暫停目標的方式讀了 500 筆 `adcVal`。[端點資料](evidence/README.md#項目-3)

公開副本的韌體原始碼保留來源內容。兩個 CCS 專案的身分與 SDK include 路徑已整理成可攜設定。發布前在獨立工作區成功匯入並建置主專案的五種 `HW_PART` 和項目 3 統計版。硬體證據來自原實驗。[示波器和 CCS 歷史讀回](README.md)
