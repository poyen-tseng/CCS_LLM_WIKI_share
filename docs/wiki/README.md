# CCS LLM Wiki

給之後的 LLM 用的操作手冊。寫 C2000 程式、編譯、除錯時先看這裡，不要反組譯 CCS。

目前目標與專案開發狀態以 [倉庫 README](../../README.md) 與 [Agent 指引](../../AGENTS.md) 為準。2026-10-13 已終止 GPIO qualification、Serial_Plotter、Feedback_test 與 LED_test 的開發；相關 Wiki 知識保留供參考。後續工作聚焦既有操作流程加速，同時維持正確性與驗證證據。

本機環境（2026-09-22 以官方 MCP 讀到）：

- CCS 21.0.1，安裝在 `C:\ti\ccs2101`
- 工作區專案 [`GPIO_EX1`](../../../CCS_private_archive/projects/GPIO_EX1)
- 裝置 TMS320F280049C（C28xx_CPU1）
- 除錯器 Texas Instruments XDS110 USB Debug Probe
- 編譯器 TI v25.11.1.LTS，作用中組態 Debug
- 這個專案沒有 `.syscfg`

## 頁面

| 頁 | 何時讀 |
| --- | --- |
| [jev.md](jev.md) | 操作示波器、建置、燒錄、halt、讀 PC 之前 |
| [entry-points.md](entry-points.md) | 要找執行檔、CLI、腳本、編譯器路徑 |
| [mcp.md](mcp.md) | 人在 Cursor 裡、CCS 已開著，要用 MCP 建置或除錯 |
| [codex-artifact-runtime.md](codex-artifact-runtime.md) | Codex 簡報技能存在但缺少 runtime loader；查安裝／會話工具差異與本機 PowerPoint 替代方式 |
| [cli-and-scripting.md](cli-and-scripting.md) | 不開 GUI、或要寫重複的下載／燒錄腳本 |
| [course-notes.md](course-notes.md) | 課程講義裡跟安裝、板子、GPIO、時脈有關的操作 |
| [device-f280049c.md](device-f280049c.md) | 記憶體位址、周邊數量、時脈、TRM 章節 |
| [references.md](references.md) | 官網文件、本機 C2000Ware 路徑、DCL、勘誤、有沒有現成 skill |
| [board-pins.md](board-pins.md) | LaunchPad 電路網路、LED、開機、UART、CAN；報告簡報版型與必備的量測設備與設定頁 |
| [rigol-scope.md](rigol-scope.md) | 要用 LAN 控制 RIGOL 示波器、截出置中放大且有量測線的波形圖 |
| [scope-network-setup.md](scope-network-setup.md) | 人要接示波器網路線、設定電腦與兩台示波器的 IP／DNS、驗證連線或換機 |
| [timer-flow-performance.md](timer-flow-performance.md) | 用 Timer0 與 RIGOL 驗證完整流程、重現加速比較、查 PDUT 單位與重連影響 |
| [keysight-scope.md](keysight-scope.md) | 要用 LAN 控制 Keysight DSO-X 4034A：SCPI 差異、Demo 自我測試、游標、等觸發時不能讀資料 |
| [tek-scope.md](tek-scope.md) | 要用 USB 控制 Tektronix TDS2014B：WinUSB 驅動、SCPI 差異、可用量測、脈寬觸發、速度；`jev-scope`（`SCOPE_MODEL=tek`）的換算規則、實機驗證與 Timer 流程加速 |
| [mso2000-scope.md](mso2000-scope.md) | 要用 USB 控制 Tektronix MSO2014：USB 卡住的原因與避免、SCPI 差異、量測項目、改設定後的觸發判斷、USB 截圖要寫全字 `HARDC START` |
| [i2c-mcp45xx.md](i2c-mcp45xx.md) | 要用 F280049C 的 I2CA、讀寫 MCP4551／MCP4561，或遇到 I²C NACK、分壓點電壓不對 |
| [sci-pl2303.md](sci-pl2303.md) | 要用 F280049C 的 SCIB 與電腦收發、接 PL2303GC 傳輸線、算鮑率，或判讀 SCI 波形 |
| [boundaries.md](boundaries.md) | 想拆 CCS 執行檔或 DLL 之前 |
| [cloud-read-log.md](cloud-read-log.md) | 要讀雲端課程資料夾之前 |

## 雲端課程資料夾

路徑：`G:\我的雲端硬碟\@研究所\數位控制設計-楊`

這個資料夾會繼續新增檔案。下次要讀它時：

1. 先讀 [cloud-read-log.md](cloud-read-log.md)，不要把已登記的檔再送進上下文。
2. 列出資料夾（含子目錄）。相對路徑不在紀錄裡，或檔案 sha256 與紀錄不同，才處理。
3. 講義、簡報、短篇說明：摘要進 [course-notes.md](course-notes.md)，紀錄改為 `summarized`。
4. 大型手冊（datasheet、TRM、電路圖、接腳卡）：不要把全文貼進 wiki。只抽開發用得到的章節、數量與腳位，寫進對應頁，status 用 `summarized`，備註寫明沒貼全文。與已讀檔重複的壓縮檔標 `skipped-duplicate`，不要解壓。安裝檔標 `catalogued`。
5. 名單、成績、個資：`skipped-privacy`，不抄內容。
6. 與工作區 `GPIO_EX1` 相同的專案樹：`skipped-duplicate`，改工作區那份即可。
7. 處理完立刻更新紀錄的位元組數、mtime、sha256、status、寫進哪一頁、日期。

比對用 sha256，不要只看檔名。Google 雲端硬碟的 mtime 可能因同步改變，mtime 只作參考。
