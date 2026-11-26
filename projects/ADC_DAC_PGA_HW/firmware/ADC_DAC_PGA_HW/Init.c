
/* Init.c */
// 9_ADC_DAC_PGA_lecture_HW.pdf 作業（spec v1.1）。由 TIMER_HW 骨架改寫，原專案未修改。
// HW_PART 5：R5 溫度感測器；3：R3 ADCA 控制 PWM；10／11：R1/R2 內部／外部參考。

#include "F28x_Project.h"
#include "Init.h"

// ---- CCS 觀測變數 ----
volatile Uint16 hwPart = HW_PART;
volatile Uint32 isrCount = 0;
volatile Uint16 adcVal = 0;
volatile Uint16 cmpaVal = 0;
volatile Uint16 tempRaw = 0;
volatile Uint16 tempRawAvg = 0;
volatile Uint32 tempRawSum = 0;
volatile Uint16 tempAvgCount = 0;
volatile Uint32 tempAvgWindows = 0;
volatile int16  otpIntSlope = 0;
volatile int16  otpIntOffset = 0;
volatile int16  otpExtSlope = 0;
volatile int16  otpExtOffset = 0;
volatile int16  tempC_ext = 0;
volatile int16  tempC_int = 0;

#if R12_ENABLED
// R1/R2：COFF rom_model 不自動清零 .ebss，main() 在 EINT 前呼叫 Init_R12Stats() 顯式初始化全部變數
volatile Uint16 chMode;
volatile Uint16 activeChMode;
volatile Uint16 adcValA3;
volatile Uint16 adcValA4;
volatile Uint32 adcOvfCount;
volatile Uint16 statReset;
volatile Uint16 statReady;
volatile Uint32 statWindowN;
volatile Uint32 winSeq;
volatile Uint16 curMinA3, curMaxA3, curMinA4, curMaxA4;
volatile Uint32 curSumA3, curSumA4, curCountA3, curCountA4;
volatile Uint16 snapMinA3, snapMaxA3, snapSpanA3;
volatile Uint16 snapMinA4, snapMaxA4, snapSpanA4;
volatile Uint32 snapSumA3, snapSumA4, snapCountA3, snapCountA4;
volatile float  snapMeanA3, snapMeanA4;
volatile Uint16 snapChMode;

// 清除執行中累積與 statReady（呼叫端須已 DINT 或中斷尚未啟用）
void R12_StatClear(void)
{
    curMinA3   = 0xFFFFU;
    curMaxA3   = 0U;
    curSumA3   = 0UL;
    curCountA3 = 0UL;
    curMinA4   = 0xFFFFU;
    curMaxA4   = 0U;
    curSumA4   = 0UL;
    curCountA4 = 0UL;
    statReady  = 0U;
}

// 顯式初始化 R1/R2 全部全域變數（main() 在 Init_ADCSOC 與 EINT 之前呼叫）
void Init_R12Stats(void)
{
    hwPart       = HW_PART;
    isrCount     = 0UL;
    chMode       = 0U;
    activeChMode = 0U;
    adcValA3     = 0U;
    adcValA4     = 0U;
    adcOvfCount  = 0UL;
    statReset    = 0U;
    statWindowN  = R12_WINDOW_N;
    winSeq       = 0UL;
    snapMinA3 = 0U; snapMaxA3 = 0U; snapSpanA3 = 0U;
    snapMinA4 = 0U; snapMaxA4 = 0U; snapSpanA4 = 0U;
    snapSumA3 = 0UL; snapSumA4 = 0UL; snapCountA3 = 0UL; snapCountA4 = 0UL;
    snapMeanA3 = 0.0f; snapMeanA4 = 0.0f;
    snapChMode = 0U;
    R12_StatClear();
}

// 依 chMode 設定 ADCA SOC 與 ADCINT1 來源（spec §5.3，P11；呼叫端須已 DINT 或中斷尚未啟用）
//   0：SOC0 = A3、SOC1 = A4，皆 TRIGSEL = 5，INT1SEL = 1（EOC1）
//   1：SOC0 = A3、TRIGSEL = 5；SOC1.TRIGSEL = 0（不觸發）；INT1SEL = 0
//   2：SOC0 = A4、TRIGSEL = 5；SOC1.TRIGSEL = 0（不觸發）；INT1SEL = 0（SOC0 時序與單測 A3 相同）
void R12_ApplyChMode(Uint16 mode)
{
    EALLOW;
    AdcaRegs.ADCSOC0CTL.bit.ACQPS   = R12_ACQPS;
    AdcaRegs.ADCSOC1CTL.bit.ACQPS   = R12_ACQPS;
    AdcaRegs.ADCSOC1CTL.bit.CHSEL   = 4;     // ADCINA4（J5.46，330 pF）
    if (mode == 0U)
    {
        AdcaRegs.ADCSOC0CTL.bit.CHSEL   = 3; // ADCINA3（J7.69，無電容）
        AdcaRegs.ADCSOC0CTL.bit.TRIGSEL = 5; // ADCTRIG5 = EPWM1 SOCA
        AdcaRegs.ADCSOC1CTL.bit.TRIGSEL = 5;
        AdcaRegs.ADCINTSEL1N2.bit.INT1SEL = 1;   // EOC1 觸發 ADCINT1
    }
    else if (mode == 1U)
    {
        AdcaRegs.ADCSOC0CTL.bit.CHSEL   = 3;
        AdcaRegs.ADCSOC0CTL.bit.TRIGSEL = 5;
        AdcaRegs.ADCSOC1CTL.bit.TRIGSEL = 0; // 只剩軟體觸發（不使用）
        AdcaRegs.ADCINTSEL1N2.bit.INT1SEL = 0;   // EOC0 觸發 ADCINT1
    }
    else
    {
        AdcaRegs.ADCSOC0CTL.bit.CHSEL   = 4;
        AdcaRegs.ADCSOC0CTL.bit.TRIGSEL = 5;
        AdcaRegs.ADCSOC1CTL.bit.TRIGSEL = 0;
        AdcaRegs.ADCINTSEL1N2.bit.INT1SEL = 0;
    }
    AdcaRegs.ADCINTSEL1N2.bit.INT1CONT = 0;
    AdcaRegs.ADCINTSEL1N2.bit.INT1E    = 1;
    EDIS;
    AdcaRegs.ADCINTFLGCLR.bit.ADCINT1  = 1;
    AdcaRegs.ADCINTOVFCLR.bit.ADCINT1  = 1;
}
#endif

#if HW_PART == 4
volatile Uint16 dacbVal;
volatile Uint32 adcOvfCount;
volatile Uint16 statReset, statReady;
volatile Uint32 statWindowN, winSeq;

volatile Uint16 curMin, curMax, curCmpaMin, curCmpaMax;
volatile Uint32 curSum, curCmpaSum, curCount;
volatile Uint16 snapMin, snapMax, snapSpan;
volatile Uint16 snapCmpaMin, snapCmpaMax, snapCmpaSpan;
volatile Uint32 snapSum, snapCmpaSum, snapCount;
volatile float snapMean, snapCmpaMean;

// 呼叫端須先關閉中斷。準備下一窗，但保留上一窗值直到新窗鎖存。
void R4_StatClear(void)
{
    curMin = 0xFFFFU;
    curMax = 0U;
    curCmpaMin = 0xFFFFU;
    curCmpaMax = 0U;
    curSum = 0UL;
    curCmpaSum = 0UL;
    curCount = 0UL;
    statReady = 0U;
}

// COFF rom_model 的 .ebss 由程式顯式初始化。
void Init_R4Stats(void)
{
    hwPart = HW_PART;
    isrCount = 0UL;
    adcVal = 0U;
    cmpaVal = 0U;
    dacbVal = 0U;
    adcOvfCount = 0UL;
    statReset = 0U;
    statWindowN = R4_WINDOW_N;
    winSeq = 0UL;
    snapMin = 0U;
    snapMax = 0U;
    snapSpan = 0U;
    snapCmpaMin = 0U;
    snapCmpaMax = 0U;
    snapCmpaSpan = 0U;
    snapSum = 0UL;
    snapCmpaSum = 0UL;
    snapCount = 0UL;
    snapMean = 0.0f;
    snapCmpaMean = 0.0f;
    R4_StatClear();
}

static void Init_R4Dac(volatile struct DAC_REGS *dac)
{
    dac->DACOUTEN.bit.DACOUTEN = 0;
    dac->DACCTL.bit.DACREFSEL = 1;   // VREFHI
    dac->DACCTL.bit.MODE = 1;        // ×2
    dac->DACCTL.bit.LOADMODE = 0;    // SYSCLK
    dac->DACVALS.all = R4_DAC_MID_CODE;
    dac->DACOUTEN.bit.DACOUTEN = 1;
}

void Init_R4Analog(void)
{
    EALLOW;
    CpuSysRegs.PCLKCR16.bit.DAC_A = 1;
    CpuSysRegs.PCLKCR16.bit.DAC_B = 1;
    CpuSysRegs.PCLKCR15.bit.PGA2 = 1;
    EDIS;

    EALLOW;
    Init_R4Dac(&DacaRegs);            // 1.65 V 偏壓
    Init_R4Dac(&DacbRegs);            // 首次 ADC 更新前先輸出中間值
    EDIS;
    DELAY_US(1000);

    EALLOW;
    Pga2Regs.PGACTL.bit.PGAEN = 0;
    Pga2Regs.PGACTL.bit.GAIN = 0;     // ×3
    Pga2Regs.PGACTL.bit.FILTRESSEL = 1; // 200 Ω
    Pga2Regs.PGACTL.bit.PGAEN = 1;
    EDIS;
    DELAY_US(1000);
}
#endif

void Init_GPIO(void)
{
    // 初始化GPIO
    InitGpio();
    EALLOW;
    // 關閉所有GPIO內部上拉，減少功率損耗
    GpioCtrlRegs.GPAPUD.all = 0xFFFFFFFF;
    // GPIO0（J8.80）：交由CPU控制
    GpioCtrlRegs.GPACSEL1.bit.GPIO0 = 0;
    GpioCtrlRegs.GPAGMUX1.bit.GPIO0 = 0;
#if (HW_PART == 3) || (HW_PART == 4)
    // R3 / R4：GPAGMUX1:GPAMUX1 = 00:01 => GPIO0 = EPWM1A（spec §5.1，P9）
    GpioCtrlRegs.GPAMUX1.bit.GPIO0 = 1;
#else
    // R5 / R1R2（HW_PART 5、10、11）：GPAGMUX1:GPAMUX1 = 00:00 => GPIO0 為 GPIO 輸出，ISR 內翻轉（spec §5.1，P9）
    GpioDataRegs.GPACLEAR.bit.GPIO0 = 1;
    GpioCtrlRegs.GPAMUX1.bit.GPIO0 = 0;
    GpioCtrlRegs.GPADIR.bit.GPIO0 = 1;
#endif
    EDIS;
}


void Init_PIE(void)
{
    // 屏蔽所有中斷
    DINT;
    // 清空PIE暫存器
    InitPieCtrl();
    // 清空CPU IER、IFR
    IER = 0x0000;
    IFR = 0x0000;
    // 初始化中斷向量表（INT1.1 = ADCA1_ISR、INT1.2 = ADCB1_ISR，均在 f28004x_defaultisr.c）
    InitPieVectTable();
    // 啟用PIE模組
    PieCtrlRegs.PIECTRL.bit.ENPIE = 1;
#if (HW_PART == 3) || (HW_PART == 4) || R12_ENABLED
    PieCtrlRegs.PIEIER1.bit.INTx1 = 1; // INT1.1 => ADCA1
#else
    PieCtrlRegs.PIEIER1.bit.INTx2 = 1; // INT1.2 => ADCB1
#endif
    IER |= M_INT1;
}


void Init_ePWM(void)
{
    EALLOW;
    // 先停止所有 TBCLK，設定完成再同步啟動
    CpuSysRegs.PCLKCR0.bit.TBCLKSYNC = 0;
    CpuSysRegs.PCLKCR2.bit.EPWM1 = 1;
    EDIS;

    // ---- Time-Base（spec §5.1）：TBCLK = 100 MHz，Up-Count，TBPRD = 999 => 100.000 kHz ----
    EPwm1Regs.TBCTL.bit.CTRMODE   = 3;      // 先凍結，最後再改 Up-Count
    EPwm1Regs.TBCTL.bit.PHSEN     = 0;
    EPwm1Regs.TBCTL.bit.PRDLD     = 0;      // TBPRD 經影子暫存器載入
    EPwm1Regs.TBCTL.bit.HSPCLKDIV = 0;      // /1
    EPwm1Regs.TBCTL.bit.CLKDIV    = 0;      // /1
    EPwm1Regs.TBCTL.bit.FREE_SOFT = 2;      // 除錯暫停時繼續計數
    EPwm1Regs.TBPHS.bit.TBPHS     = 0;
    EPwm1Regs.TBCTR               = 0;
    EPwm1Regs.TBPRD               = EPWM1_TBPRD;

#if (HW_PART == 3) || (HW_PART == 4)
    // ---- R3 / R4：EPWM1A 輸出（spec §5.1）----
    EPwm1Regs.CMPCTL.bit.SHDWAMODE = 0;     // CMPA 影子模式
    EPwm1Regs.CMPCTL.bit.LOADAMODE = 0;     // CTR = 0 時載入
#if HW_PART == 4
    EPwm1Regs.CMPA.bit.CMPA        = 500;   // 首次 ADC 更新前為 50 %
#else
    EPwm1Regs.CMPA.bit.CMPA        = 0;     // 開機 0 %
#endif
    EPwm1Regs.AQCTLA.all           = 0;
    EPwm1Regs.AQCTLA.bit.ZRO       = 2;     // CTR = 0：Set（High）
    EPwm1Regs.AQCTLA.bit.CAU       = 1;     // CTR = CMPA（上數）：Clear（Low）
#else
    // ---- R5 / R1R2（HW_PART 5、10、11）：EPWM1 只在背景計數產生 SOCA，不輸出 ----
    EPwm1Regs.AQCTLA.all           = 0;
    EPwm1Regs.CMPA.bit.CMPA        = 0;
#endif

    // ---- SOCA：CTR = 0 觸發，每次事件都觸發 => 100.000 kHz（spec §5.1）----
    EPwm1Regs.ETSEL.bit.SOCAEN  = 0;
    EPwm1Regs.ETSEL.bit.SOCASEL = 1;        // TBCTR == 0
    EPwm1Regs.ETPS.bit.SOCAPRD  = 1;        // 每 1 次事件
    EPwm1Regs.ETSEL.bit.SOCAEN  = 1;

    EPwm1Regs.TBCTL.bit.CTRMODE = 0;        // Up-Count

    EALLOW;
    CpuSysRegs.PCLKCR0.bit.TBCLKSYNC = 1;
    EDIS;
}


void Init_ADC(void)
{
    // ADCA/B/C 共用 VREFHI（J15.1），三組設成相同模式。
#if HW_PART == 11
    // 配置 C 的滿刻度由 J15 外部電壓決定。ADC_VREF3P3 在外部模式不影響參考。
    SetVREF(ADC_ADCA, ADC_EXTERNAL, ADC_VREF3P3);
    SetVREF(ADC_ADCB, ADC_EXTERNAL, ADC_VREF3P3);
    SetVREF(ADC_ADCC, ADC_EXTERNAL, ADC_VREF3P3);
#else
    // 配置 A、B、D 為內部 3.3 V 參考，J15 保持空著。
    SetVREF(ADC_ADCA, ADC_INTERNAL, ADC_VREF3P3);
    SetVREF(ADC_ADCB, ADC_INTERNAL, ADC_VREF3P3);
    SetVREF(ADC_ADCC, ADC_INTERNAL, ADC_VREF3P3);
#endif

    EALLOW;
#if R12_ENABLED
    // InitSysCtrl 已開啟這三組時脈。先關閉類比輸出，再關閉時脈。
    Pga2Regs.PGACTL.bit.PGAEN = 0;
    DacaRegs.DACOUTEN.bit.DACOUTEN = 0;
    DacbRegs.DACOUTEN.bit.DACOUTEN = 0;
    CpuSysRegs.PCLKCR15.bit.PGA2 = 0;
    CpuSysRegs.PCLKCR16.bit.DAC_A = 0;
    CpuSysRegs.PCLKCR16.bit.DAC_B = 0;
    // SOC0、SOC1 固定依序執行，避免切回雙通道時 EOC1 先於 EOC0。
    AdcaRegs.ADCSOCPRICTL.bit.SOCPRIORITY = 2;
#endif
#if (HW_PART == 3) || (HW_PART == 4) || R12_ENABLED
    AdcaRegs.ADCCTL2.bit.PRESCALE    = 2;   // ADCCLK = SYSCLK / 2 = 50 MHz
    AdcaRegs.ADCCTL1.bit.INTPULSEPOS = 1;   // 轉換結束才發中斷
    AdcaRegs.ADCCTL1.bit.ADCPWDNZ    = 1;   // 上電
#else
    AdcbRegs.ADCCTL2.bit.PRESCALE    = 2;
    AdcbRegs.ADCCTL1.bit.INTPULSEPOS = 1;
    AdcbRegs.ADCCTL1.bit.ADCPWDNZ    = 1;
#endif
    EDIS;
    DELAY_US(1000);                          // 等 ADC 上電穩定
}


void Init_ADCSOC(void)
{
    EALLOW;
#if HW_PART == 3
    // R3：ADCA SOC0 = ADCINA3（J7.69），EPWM1 SOCA 觸發（spec §5.4，P4）
    AdcaRegs.ADCSOC0CTL.bit.CHSEL   = 3;
    AdcaRegs.ADCSOC0CTL.bit.ACQPS   = R3_ACQPS;
    AdcaRegs.ADCSOC0CTL.bit.TRIGSEL = 5;    // ADCTRIG5 = EPWM1 SOCA
    AdcaRegs.ADCINTSEL1N2.bit.INT1SEL  = 0; // EOC0 觸發 ADCINT1
    AdcaRegs.ADCINTSEL1N2.bit.INT1CONT = 0;
    AdcaRegs.ADCINTSEL1N2.bit.INT1E    = 1;
    AdcaRegs.ADCINTFLGCLR.bit.ADCINT1  = 1;
    AdcaRegs.ADCINTOVFCLR.bit.ADCINT1  = 1;
#elif HW_PART == 4
    AdcaRegs.ADCSOC0CTL.bit.CHSEL   = 12;  // PGA2_OUT（ADCINA12）
    AdcaRegs.ADCSOC0CTL.bit.ACQPS   = 35;
    AdcaRegs.ADCSOC0CTL.bit.TRIGSEL = 5;   // EPWM1 SOCA
    AdcaRegs.ADCINTSEL1N2.bit.INT1SEL  = 0; // EOC0 觸發 ADCINT1
    AdcaRegs.ADCINTSEL1N2.bit.INT1CONT = 0;
    AdcaRegs.ADCINTSEL1N2.bit.INT1E    = 1;
    AdcaRegs.ADCINTFLGCLR.bit.ADCINT1  = 1;
    AdcaRegs.ADCINTOVFCLR.bit.ADCINT1  = 1;
#elif R12_ENABLED
    // R1/R2：預設 chMode = 0（SOC0 = A3、SOC1 = A4，EOC1 觸發 ADCINT1；spec §5.3，P11）
    EDIS;
    R12_ApplyChMode(0U);
    EALLOW;
#else
    // R5：ADCB SOC0 = B14（內部溫度感測器），ACQPS = 69（spec §5.6，P6）
    AdcbRegs.ADCSOC0CTL.bit.CHSEL   = 14;
    AdcbRegs.ADCSOC0CTL.bit.ACQPS   = R5_ACQPS;
    AdcbRegs.ADCSOC0CTL.bit.TRIGSEL = 5;
    AdcbRegs.ADCINTSEL1N2.bit.INT1SEL  = 0;
    AdcbRegs.ADCINTSEL1N2.bit.INT1CONT = 0;
    AdcbRegs.ADCINTSEL1N2.bit.INT1E    = 1;
    AdcbRegs.ADCINTFLGCLR.bit.ADCINT1  = 1;
    AdcbRegs.ADCINTOVFCLR.bit.ADCINT1  = 1;
#endif
    EDIS;
}


void Init_TempSensor(void)
{
#if HW_PART == 5
    // 讀 OTP 溫度感測器校正常數（spec §5.6；O4）
    otpIntSlope  = *(int16 *)0x705BDUL;
    otpIntOffset = *(int16 *)0x705BEUL;
    otpExtSlope  = *(int16 *)0x705BFUL;
    otpExtOffset = *(int16 *)0x705C0UL;
    // 啟用溫度感測器並等待穩定
    EALLOW;
    AnalogSubsysRegs.TSNSCTL.bit.ENABLE = 1;
    EDIS;
    DELAY_US(1000);
#endif
}
