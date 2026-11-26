/*
 * Init.h
 *
 * 9_ADC_DAC_PGA_lecture_HW.pdf 作業（spec v1.1，SHA-256 5B7CF1FD...EE17，2026-11-25 核准）
 * 由 TIMER_HW 骨架複製（spec §6.1），原 TIMER_HW 專案未修改。
 *
 * HW_PART 選擇（spec §6.2，提案 P3）。改完重新建置、下載。
 *   5 ：R5 TempSensor（配置 A）。ADCB SOC0 = B14（溫度感測器），ACQPS = 69；
 *        ADCB1_ISR 翻轉 GPIO0（J8.80，50 kHz 方波 = 100 kHz 中斷率）並換算溫度。
 *   3 ：R3 ADC 控制 EPWM1A Duty（配置 A）。ADCA SOC0 = A3（J7.69），內部 3.3 V 參考；
 *        ADCA1_ISR 依 §5.4 映射（含 P2 端點鉗位）更新 CMPA；GPIO0 = EPWM1A。
 *   10：R1/R2 內部 3.3 V 參考（配置 B，2026-11-25 總控派工）。ADCA SOC0 = A3（J7.69，無電容）、
 *        SOC1 = A4（J5.46，330 pF），兩者 EPWM1 SOCA 觸發、ACQPS = 35；EOC1 觸發 ADCA1_ISR，
 *        ISR 翻轉 GPIO0（50 kHz 方波 = 100 kHz 中斷率）並以 10000 筆固定窗統計 A3 / A4；
 *        CCS 可寫 chMode（0 = 雙通道、1 = 僅 A3、2 = 僅 A4）作交叉檢查（spec §5.3，P11）。
 *   11：R1/R2 外部參考（配置 C）。除 ADCA/B/C 改為外部參考，行為與 10 相同。
 *   4 ：R4 雙極性應用（配置 D，核准 spec v1.2）。DACA 產生偏壓，PGA2 ×3 → A12；
 *        ADCA1_ISR 更新 DACB 與 EPWM1A，並鎖存 10000 筆統計。
 */

#ifndef INIT_H_
#define INIT_H_

#define HW_PART 4

#if (HW_PART != 5) && (HW_PART != 3) && (HW_PART != 10) && (HW_PART != 11) && (HW_PART != 4)
#error "本版只實作 HW_PART 5、3、10、11、4"
#endif

#define R12_ENABLED ((HW_PART == 10) || (HW_PART == 11))

// ---- 共用常數（spec §5.1 / §5.2 / §5.4）----
#define EPWM1_TBPRD      999U    // 100 MHz / (999 + 1) = 100.000 kHz（Up-Count）
#define R3_CLAMP_LO      12U     // P2：ADCRESULT <= 12   -> CMPA = 0    (0.0 %)
#define R3_CLAMP_HI      4083U   // P2：ADCRESULT >= 4083 -> CMPA = 1000 (100.0 %)
#define R3_ACQPS         35U     // (35 + 1) * 10 ns = 360 ns（與 R1/R2、R4 相同）
#define R5_ACQPS         69U     // (69 + 1) * 10 ns = 700 ns（溫度感測器）
#define TEMP_AVG_SHIFT   12U     // 室溫平均：4096 筆（約 41 ms）

// ---- CCS 觀測變數（read_var 用）----
extern volatile Uint16 hwPart;          // 目前建置的 HW_PART
extern volatile Uint32 isrCount;        // ADC ISR 進入次數
// R3 / R4
extern volatile Uint16 adcVal;          // ADCA ADCRESULT0（R3: A3，R4: A12）
extern volatile Uint16 cmpaVal;         // 寫入 EPWM1 CMPA 的值（0..1000）
// R5
extern volatile Uint16 tempRaw;         // ADCB ADCRESULT0（B14 溫度感測器）
extern volatile Uint16 tempRawAvg;      // 4096 筆平均
extern volatile Uint32 tempRawSum;
extern volatile Uint16 tempAvgCount;
extern volatile Uint32 tempAvgWindows;  // 已完成的平均窗數
extern volatile int16  otpIntSlope;     // *(int16*)0x705BD  INT_REF_TSSLOPE
extern volatile int16  otpIntOffset;    // *(int16*)0x705BE  INT_REF_TSOFFSET
extern volatile int16  otpExtSlope;     // *(int16*)0x705BF  EXT_REF_TSSLOPE
extern volatile int16  otpExtOffset;    // *(int16*)0x705C0  EXT_REF_TSOFFSET
extern volatile int16  tempC_ext;       // 以 EXT_REF OTP 換算（TI ADC_getTemperatureC 公式），用 tempRawAvg
extern volatile int16  tempC_int;       // 以 INT_REF OTP 換算（同一公式，只換常數），用 tempRawAvg

#if R12_ENABLED
// ---- R1/R2（HW_PART 10 或 11，spec §5.3，P11）----
#define R12_ACQPS        35U     // (35 + 1) * 10 ns = 360 ns，A3 / A4 相同
#define R12_WINDOW_N     10000UL // 固定樣本窗：每通道 10000 筆 = 100 ms
extern volatile Uint16 chMode;          // CCS 可寫：0 = A3 + A4、1 = 僅 A3、2 = 僅 A4
extern volatile Uint16 activeChMode;    // 目前實際生效的 chMode（主迴圈切換後更新）
extern volatile Uint16 adcValA3;        // 最新 A3 讀值
extern volatile Uint16 adcValA4;        // 最新 A4 讀值
extern volatile Uint32 adcOvfCount;     // ISR 進入時 ADCINTOVF.ADCINT1 已置位的次數（漏中斷指標）
extern volatile Uint16 statReset;       // CCS 寫 1：主迴圈清除執行中累積與 statReady 後自動回 0
extern volatile Uint16 statReady;       // 1 = 快照已鎖存（凍結到下次 statReset）
extern volatile Uint32 statWindowN;     // 唯讀顯示：固定窗筆數（ISR 用 R12_WINDOW_N）
extern volatile Uint32 winSeq;          // 已鎖存的快照序號
// 執行中累積
extern volatile Uint16 curMinA3, curMaxA3, curMinA4, curMaxA4;
extern volatile Uint32 curSumA3, curSumA4, curCountA3, curCountA4;
// 凍結快照（statReady = 1 時有效）
extern volatile Uint16 snapMinA3, snapMaxA3, snapSpanA3;
extern volatile Uint16 snapMinA4, snapMaxA4, snapSpanA4;
extern volatile Uint32 snapSumA3, snapSumA4, snapCountA3, snapCountA4;
extern volatile float  snapMeanA3, snapMeanA4;
extern volatile Uint16 snapChMode;      // 鎖存當下的 activeChMode
extern void Init_R12Stats(void);
extern void R12_ApplyChMode(Uint16 mode);
extern void R12_StatClear(void);
#endif

#if HW_PART == 4
#define R4_WINDOW_N      10000UL
#define R4_DAC_MID_CODE  2048U

extern volatile Uint16 dacbVal;
extern volatile Uint32 adcOvfCount;
extern volatile Uint16 statReset, statReady;
extern volatile Uint32 statWindowN, winSeq;

extern volatile Uint16 curMin, curMax, curCmpaMin, curCmpaMax;
extern volatile Uint32 curSum, curCmpaSum, curCount;
extern volatile Uint16 snapMin, snapMax, snapSpan;
extern volatile Uint16 snapCmpaMin, snapCmpaMax, snapCmpaSpan;
extern volatile Uint32 snapSum, snapCmpaSum, snapCount;
extern volatile float snapMean, snapCmpaMean;
extern void Init_R4Stats(void);
extern void R4_StatClear(void);
extern void Init_R4Analog(void);
#endif

extern void Init_GPIO(void);
extern void Init_PIE(void);
extern void Init_ePWM(void);
extern void Init_ADC(void);
extern void Init_ADCSOC(void);
extern void Init_TempSensor(void);

#endif /* INIT_H_ */
