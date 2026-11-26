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
 *   10 / 11 / 4：本次尚未實作（總控派工只限配置 A），選到會編譯失敗。
 */

#ifndef INIT_H_
#define INIT_H_

#define HW_PART 3

#if (HW_PART != 5) && (HW_PART != 3)
#error "本版只實作 HW_PART 5（R5）與 3（R3）；10 / 11 / 4 尚未實作"
#endif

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
// R3
extern volatile Uint16 adcVal;          // ADCA ADCRESULT0（A3）
extern volatile Uint16 cmpaVal;         // 寫入 EPWM1 CMPA 的值（0..1000）
// R3 ADC 雜訊統計（只觀察、不改 §5.4 映射與 P2 鉗位；2026-11-25 總控派工「先量 ADC 雜訊再定門檻」）
#define ADC_HIST_N       64U             // 兩端直方圖格數：0..63、4032..4095
extern volatile Uint32 adcStatCount;    // 累計樣本數
extern volatile Uint16 adcStatMin;
extern volatile Uint16 adcStatMax;
extern volatile Uint32 adcHistLo[ADC_HIST_N];   // adcHistLo[k] = adcVal == k 的次數
extern volatile Uint32 adcHistHi[ADC_HIST_N];   // adcHistHi[k] = adcVal == 4032 + k 的次數
extern volatile Uint32 adcOvfCount;     // ISR 進入時 ADCINTOVF 已置位的次數（漏中斷指標）
extern volatile Uint16 statReset;       // CCS 寫 1：主迴圈清零後自動回 0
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

extern void Init_GPIO(void);
extern void Init_PIE(void);
extern void Init_ePWM(void);
extern void Init_ADC(void);
extern void Init_ADCSOC(void);
extern void Init_TempSensor(void);

#endif /* INIT_H_ */
