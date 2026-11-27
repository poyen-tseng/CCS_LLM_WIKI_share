# F280049C 的 ADC、DAC、PGA 與 PWM 實驗（Report 4）

以 LAUNCHXL-F280049C 的 ePWM1 每 10 µs 觸發一次 ADC，完成參考電壓比較、板載濾波、ADC 調整 PWM 責任週期、雙極性輸入重建及晶片內部溫度量測。截圖來自 2026 年 11 月的 RIGOL MSO5104 實測。每張示波器 PNG 保留來源檔位元組，並附同名波形 CSV。圖中的游標與示波器自動量測值會因取點及量測方法而略有差異。

[CCS 匯入與建置](BUILD.md) · [量測資料與公開範圍](evidence/README.md) · [檔案 SHA-256](PUBLICATION_MANIFEST.json)

## 設備與接線

- LAUNCHXL-F280049C，USB 供電，透過板載 XDS110 將程式載入 RAM。[TI 開發板資料與接腳圖](https://www.ti.com/tool/LAUNCHXL-F280049C)
- RIGOL MSO5104，示波器與探棒設定為 10×、DC 耦合，實際時基、取樣率和量測游標見各圖。函數產生器用 MSO5104 的 GI 輸出、負載設定 High-Z。直流供電與外部參考使用 Keithley 2281S-20-6。
- 把訊號源地線與探棒地線接到開發板 GND。CH1 藍色探測外部輸入點 S，CH2 紅色探測 DACB，CH3 綠色探測 GPIO0 或 PWM，CH4 橘色探測 RC_OUT。各任務可只顯示需要的通道。
- 下文 `J7-69`、`J5-46` 之類的寫法是排針與板上絲印號。接線時請依 TI 接腳圖與板上絲印定位。

| 組態與順序 | `HW_PART` | S 的來源 | S → 10 kΩ → J5-46 | J15 VREFHI | CH3 的用途 |
| --- | ---: | --- | --- | --- | --- |
| A，項目 5 | 5 | 電源輸出關閉 | 拔開 | 拔開 | GPIO0 中斷標記 |
| A，項目 3 | 3 | Keithley 直流階梯 | 拔開 | 拔開 | EPWM1A |
| B，項目 1–2 | 10 | GI 直流 2.00 V | 接上 | 拔開 | GPIO0 中斷標記 |
| C，項目 1–2 | 11 | GI 直流 2.00 V | 接上 | Keithley 外部參考 | GPIO0 中斷標記 |
| D，項目 4 | 4 | GI 直流三點及 1 kHz 正弦 | 拔開 | 拔開 | EPWM1A |

固定接線包含 S 經 10 kΩ 到 J7-69、J7-70 經 20 kΩ 到 J7-69、以及 J8-80 到兩級 RC 濾波器。進入項目 4 時，DACA 才在 J7-70 提供 1.65 V 偏壓。

下方的 SVG 接線圖沿用原 HTML 的 A～D 配置，兩級 RC 標示依實際配置修訂為每級 9 kΩ、2.5 nF。每組接線圖後的 Mermaid 說明取樣、觸發與訊號流向。

**切換 J15 的順序很重要。** 改線前先關閉兩台訊號源。進入外部參考組態時，先在 J15 拔開的狀態載入並執行 `HW_PART=11`，再用電表量 TP3 的 VDDA。把外部參考設為 3.30 V 與 VDDA 實測值中較低的一個，本次用 3.280 V。電源限流設為 50 mA，輸出關閉時才接 J15-1 與 J15-2，之後先開參考電源，再開 GI。切回內部參考前先關閉並物理拔掉 J15 的兩條線。內部參考模式會在 J15-1 輸出約 1.65 V。

## 項目 1、2｜內外部參考與 330 pF 濾波

`HW_PART=10` 使用內部 3.3 V 滿刻度，`11` 使用 J15 外部參考。兩支 ADC 輸入共用同一個 DC 2.00 V 訊號源，但各自串 10 kΩ。A3 的 C27 未裝，A4 的 C32 已裝 330 pF 對地。取樣時 ePWM1 在計數器歸零送出 SOCA，依序觸發 ADCA SOC0／SOC1。EOC1 後的中斷記錄兩通道的最小、最大與平均值，每個窗 10,000 筆。

![配置 B，項目 1、2 的內部參考接線。GI 接 S，Rb 接 ADCINA4，J15 保持拔開。](diagrams/configuration-b.svg)

![配置 C，項目 1、2 的外部參考接線。在配置 B 的基礎上，將 Keithley 接到 J15。](diagrams/configuration-c.svg)

```mermaid
flowchart LR
    SRC["GI 直流 2.00 V，節點 S"] --> CH1["CH1"]
    SRC -->|10 kΩ| A3["J7-69 · ADCINA3"]
    SRC -->|10 kΩ| A4["J5-46 · ADCINA4"]
    A4 -->|板載 330 pF| GND["共地"]
    REF["外部參考電源，只在 HW_PART 11 接入"] --> VREF["J15-1 · VREFHI"]
    PWM["ePWM1 SOCA，100 kHz"] -.-> ADC["ADCA SOC0／SOC1"]
    A3 --> ADC
    A4 --> ADC
    ADC --> ISR["ADCA1 中斷 · 10,000 筆一窗"]
    ISR --> GPIO["J8-80 · GPIO0 翻轉"]
    GPIO --> CH3["CH3"]
```

在 CCS Expressions 將 `chMode` 留在 0，等 `statReady=1` 後讀取 `snapMinA3/A4`、`snapMaxA3/A4`、`snapSpanA3/A4`、`snapMeanA3/A4`。寫 `statReset=1` 後再取下一窗。本次每組合併三窗，跨度為三窗中的最大值減最小值。

| 參考模式 | 通道 | 最小 | 最大 | 跨度 | 平均 |
| --- | --- | ---: | ---: | ---: | ---: |
| 內部 3.3 V | A3，無電容 | 2395 | 2430 | 35 | 2413.0 |
| 內部 3.3 V | A4，330 pF | 2444 | 2455 | 11 | 2448.9 |
| 外部 3.280 V | A3，無電容 | 2369 | 2391 | 22 | 2381.9 |
| 外部 3.280 V | A4，330 pF | 2438 | 2448 | 10 | 2443.7 |

這次有電容的通道在兩種參考下跨度都較小，最窄為 10 個 ADC 碼。各組平均比依 S 點示波器平均電壓估算的理論碼低約 3.5–6.5%。A3 與 A4 是不同腳位，這次比較未獨立拆分通道差異與電容的影響。S 點未以電表交叉量測。兩圖 CH3 游標跨一個完整方波週期（20 µs），GPIO 每個中斷翻轉一次，所以取樣間隔為 10 µs。圖為 ISR 時序證據，ADC 碼來自 CCS 讀回。

| 內部參考 | 外部參考 |
| --- | --- |
| ![內部參考的輸入與 ISR 標記，游標跨 20 µs](evidence/r1-r2/R12_int_isr_input.png) | ![外部參考的輸入與 ISR 標記，游標跨 20 µs](evidence/r1-r2/R12_ext_isr_input.png) |

[內部參考三窗數據](evidence/r1-r2/R12_int_ccs.csv) · [外部參考三窗數據](evidence/r1-r2/R12_ext_ccs.csv)

## 項目 3｜ADC 控制 PWM 責任週期

用 `HW_PART=3`，J15 拔開。Keithley 經 Ra 10 kΩ 驅動 A3，設定 10 mA 限流，依序給 0、0.825、1.650、2.475、3.300 V。從 CCS 讀 `adcVal` 與 `cmpaVal`，用 CH3 量高脈寬及週期，CH4 看濾波後的平均值。ePWM1 以 100 MHz、`TBPRD=999` 向上計數。ADC 碼四捨五入轉為 `CMPA` 0–1000，ADC 碼 ≤12 強制 0%，≥4083 強制 100%。

![配置 A，項目 3 的接線。Keithley 接 S，CH3 量 PWM，CH4 量兩級 RC 輸出。](diagrams/configuration-a.svg)

```mermaid
flowchart LR
    DC["Keithley · S"] --> CH1["CH1"]
    DC -->|Ra 10 kΩ| A3["J7-69 · ADCINA3"]
    A3 --> ADC["ADCA SOC0"]
    ADC --> ISR["ADCA1 中斷 · 換算 CMPA"]
    ISR --> PWM["ePWM1，100 kHz"]
    PWM -.->|SOCA| ADC
    PWM --> PIN["J8-80 · EPWM1A"]
    PIN --> CH3["CH3"]
    PIN --> RC["兩級 RC 低通"]
    RC --> CH4["CH4 · RC_OUT"]
```

| Keithley 設定 | CH3 責任週期或端點觀察 | 游標 |
| ---: | --- | ---: |
| 0 V | 多數時間為低，偶發窄脈波 | 29.8 ns 高脈寬 |
| 0.825 V | 24.80% | 2.475 µs 高脈寬 |
| 1.650 V | 49.25% | 4.925 µs 高脈寬 |
| 2.475 V | 73.70% | 7.350 µs 高脈寬 |
| 3.300 V | 97.91%，每週期有低電位缺口 | 210 ns 低脈寬 |

三個中間點與理想值差約 −0.19、−0.75、−1.30 個百分點。端點均未達純低／純高。另用統計版韌體記錄，在 0 V 的約 603 萬筆 ADC 樣本中，有 735 筆高於門檻 12（約 0.0122%）。3.3 V 時連讀的 500 筆 ADC 碼平均為 4011.63，低於門檻 4083。若要重現端點，0 V 用 CH3 上升緣約 1.65 V 觸發、20 ns/div。3.3 V 缺口用下降緣、100 ns/div。兩者用 Normal 或 Single 等待事件。

| 0.825 V | 1.650 V | 2.475 V |
| --- | --- | --- |
| ![25% 點的 PWM 高脈寬](evidence/r3/R3_duty_25pct.png) | ![50% 點的 PWM 高脈寬](evidence/r3/R3_duty_50pct.png) | ![75% 點的 PWM 高脈寬](evidence/r3/R3_duty_75pct.png) |

| 0 V 概觀 | 0 V 窄脈波 | 3.3 V 概觀 | 3.3 V 缺口 |
| --- | --- | --- | --- |
| ![0 V 時 PWM 多數時間為低](evidence/r3/R3_duty_0pct.png) | ![0 V 的 29.8 ns 窄脈波](evidence/r3/R3_duty_0pct_spike.png) | ![3.3 V 時 PWM 約 97.91%](evidence/r3/R3_duty_100pct.png) | ![3.3 V 的 210 ns 低電位缺口](evidence/r3/R3_duty_100pct_notch.png) |

[示波器彙總](evidence/r3/R3_scope_summary.csv) · [0 V ADC 直方圖](evidence/r3/R3_adc_noise_0V.csv) · [3.3 V ADC 連讀 500 筆](evidence/r3/R3_adc_noise_3V3_live500.csv)

## 項目 4｜DAC、PGA、ADC 與 PWM 重建雙極性訊號

用 `HW_PART=4`，拔掉 J15 與連到 J5-46 的 Rb。GI 經 10 kΩ、DACA 的 1.65 V 經 20 kΩ 合到 J7-69。PGA2 的內部增益為 ×3，其輸出由 ADCA SOC0 讀 ADCINA12。理想 PGA 輸出是 1.65 V 加上兩倍的 S 點輸入，所以 ±0.5 V 的訊號會落在約 0.65–2.65 V。中斷把同一筆 ADC 碼直接送 DACB，並換算為 ePWM1A 的 `CMPA`。比較 CH2 的 DACB 與 CH4 的 PWM 低通輸出。

![配置 D，項目 4 的接線。拔除 J15 與 Rb，CH2 量 DACB，CH4 量 RC_OUT。](diagrams/configuration-d.svg)

```mermaid
flowchart LR
    GEN["GI · S"] --> CH1["CH1"]
    GEN -->|10 kΩ| SUM["J7-69 · PGA2_IN"]
    DACA["J7-70 · DACA 1.65 V"] -->|20 kΩ| SUM
    SUM --> PGA["PGA2 ×3"]
    PGA -->|內部 ADCINA12| ADC["ADCA SOC0"]
    ADC --> ISR["ADCA1 中斷"]
    ISR -->|ADC 碼| DACB["J3-30 · DACB"]
    DACB --> CH2["CH2"]
    ISR -->|CMPA| PWM["ePWM1"]
    PWM -.->|SOCA| ADC
    PWM --> PIN["J8-80 · EPWM1A"]
    PIN --> CH3["CH3"]
    PIN -->|9 kΩ| RC1["第一級 RC 節點"]
    RC1 -->|9 kΩ| RC2["RC_OUT"]
    RC1 -->|2.5 nF| GND["共地"]
    RC2 -->|2.5 nF| GND
    RC2 --> CH4["CH4"]
```

PGA 接地 J5-42 由板載 R27（0 Ω）連到地。兩級 RC 均為 9 kΩ 串聯、2.5 nF 對地，此處使用元件標示值。兩級之間沒有緩衝。以這組值計算，1 kHz 的振幅比約 0.936，RC 相位落後約 23.4°（65 µs）。本次將 DACB 和 RC 放在相同垂直刻度比較。

### 直流三點

定好 0 V 確認 DACB、RC 輸出都接近 1.65 V，再改給 −0.5 V 和 +0.5 V。負電壓只送到 GI 的 S 點，由 DACA 的偏壓網路抬高 PGA2_IN，勿直接把負電壓接到 ADC 腳。用 CCS 的 `statReady`／`statReset` 取三個 10,000 筆窗，讀 `snapMean` 和 `snapCmpaMean`。

| GI 設定 | ADC 碼平均 | CH3 責任週期 | CH2 DACB 平均 | CH4 RC 平均 |
| ---: | ---: | ---: | ---: | ---: |
| −0.5 V | 779.5 | 19.02% | 0.556 V | 0.583 V |
| 0 V | 2024.2 | 49.45% | 1.581 V | 1.579 V |
| +0.5 V | 3268.3 | 79.80% | 2.573 V | 2.579 V |

| −0.5 V | 0 V | +0.5 V |
| --- | --- | --- |
| ![負 0.5 V 時約 1.9 µs 高脈寬](evidence/r4/R4_dc_neg0p5V.png) | ![0 V 時約 4.925 µs 高脈寬](evidence/r4/R4_dc_0V.png) | ![正 0.5 V 時約 7.975 µs 高脈寬](evidence/r4/R4_dc_pos0p5V.png) |

−0.5 V 的輸出與理論 0.65 V 差距最大，DACB 低約 14.5%，RC 低約 10.4%。[CCS 直流讀回](evidence/r4/R4_dc_ccs.csv)

### 1 kHz、1.00 Vpp 正弦

GI 設為 High-Z、1 kHz、1.00 Vpp、偏移 0 V。總覽用 250 µs/div 比較 CH2 跟 CH4 的相位，振幅圖對 CH2／CH4 開 20 MHz 限頻。用 10 µs/div 觀察 DACB 更新，用 5 µs/div 在 RC 波峰附近觀察漣波。

| 觀察項目 | 實測 | 理論或設定值 |
| --- | ---: | ---: |
| DACB 峰對峰 | 2.071 V | 2.000 V |
| RC 峰對峰，20 MHz 限頻後以游標讀取 | 1.941 V | 1.872 V |
| RC 相對 DACB 的落後時間，游標 | 55 µs（19.8°） | 約 65 µs（23.4°） |
| DACB 階梯更新間隔 | 10 µs | 10 µs |
| RC 波峰附近的單週期漣波，游標 | 35.83 mV | 約 13 mV |
| ADC 碼範圍，三窗 | 768–3280 | 807–3289 |

| 總覽與時間差 | 20 MHz 限頻後的振幅 |
| --- | --- |
| ![四通道總覽，DACB 至 RC 的游標時間差 55 µs](evidence/r4/R4_ac_1kHz_overview.png) | ![限頻後 CH4 的游標峰對峰 1.941 V](evidence/r4/R4_ac_1kHz_amp.png) |

| DACB 階梯 | RC 漣波 |
| --- | --- |
| ![DACB 以 10 µs 階梯更新](evidence/r4/R4_ac_1kHz_zoom.png) | ![RC 波峰附近一個 PWM 週期的游標漣波 35.83 mV](evidence/r4/R4_ac_1kHz_ripple.png) |

全頻寬總覽的自動峰對峰約為 2.28 V／2.09 V，讀值也包含短尖峰。漣波使用游標選定的峰谷。ADC 碼未達 0 或 4095。[CCS 正弦波讀回](evidence/r4/R4_ac_ccs.csv)

## 項目 5（選做）｜PWM 觸發晶片內部溫度感測器

用 `HW_PART=5`，J15 拔開且 S 點不加訊號。ePWM1 SOCA 每 10 µs 觸發 ADCB SOC0 的內部溫感通道 B14，取樣窗 700 ns。中斷翻轉 GPIO0 並將 4096 筆 ADC 碼平均，以晶片出廠校正值換算攝氏溫度。用 CH3 看 ISR 時序，溫度則在 CCS 讀 `tempRawAvg`、`tempC_ext`，外部校正公式的整數輸出變數名稱為 `tempC_ext`，本實驗的 ADC 硬體仍用內部參考。

![配置 A，項目 5 沿用相同接線並關閉 Keithley 輸出，CH3 量 GPIO0 中斷標記。](diagrams/configuration-a.svg)

```mermaid
flowchart LR
    PWM["ePWM1 SOCA，100 kHz"] -.-> ADC["ADCB SOC0 · 內部 B14"]
    SENSOR["晶片內溫度感測器"] --> ADC
    ADC --> ISR["ADCB1 中斷"]
    ISR --> GPIO["J8-80 · GPIO0"]
    GPIO --> CH3["CH3"]
    ISR --> CCS["4096 筆平均與出廠校正 → CCS 讀值"]
```

CH3 週期約 20 µs，相當於每 10 µs 一次中斷。CCS 記錄的室溫約 28.5–30.6 °C，第一次加熱約在 18 秒內由 28.5 °C 升至 40.8 °C，第二次峰值約 61.2 °C。溫度是由晶片讀值換算，沒有溫度計交叉比對。兩次加熱的熱源種類未記錄，因此可比較波形與溫升趨勢，無法依現有資料重建相同的加熱條件。

| 中斷時序，原始示波器截圖 | 溫升，依 CCS 數據繪製 |
| --- | --- |
| ![CH3 的 GPIO0 標記，游標跨 20 µs](evidence/r5/R5_tempsensor_isr_CH3.png) | ![CCS 溫度曲線與兩次加熱事件](evidence/r5/R5_tempsensor_heat_ccs.png) |

[室溫讀回](evidence/r5/R5_tempsensor_ccs.csv) · [加熱數據](evidence/r5/R5_tempsensor_heat_ccs.csv)
