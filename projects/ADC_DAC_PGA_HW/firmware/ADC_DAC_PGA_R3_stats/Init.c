
/* Init.c */
// 9_ADC_DAC_PGA_lecture_HW.pdf 作業（spec v1.1）。由 TIMER_HW 骨架改寫，原專案未修改。
// 本版只實作 HW_PART 5（R5 TempSensor）與 3（R3 ADC -> EPWM1A Duty）。

#include "F28x_Project.h"
#include "Init.h"

// ---- CCS 觀測變數 ----
volatile Uint16 hwPart = HW_PART;
volatile Uint32 isrCount = 0;
volatile Uint16 adcVal = 0;
volatile Uint16 cmpaVal = 0;
volatile Uint32 adcStatCount = 0;
volatile Uint16 adcStatMin = 0xFFFFU;
volatile Uint16 adcStatMax = 0U;
volatile Uint32 adcHistLo[ADC_HIST_N];
volatile Uint32 adcHistHi[ADC_HIST_N];
volatile Uint32 adcOvfCount = 0;
volatile Uint16 statReset = 1;   // 開機先清零一次（COFF rom_model 不自動清 .ebss）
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
#if HW_PART == 3
    // R3：GPAGMUX1:GPAMUX1 = 00:01 => GPIO0 = EPWM1A（spec §5.1，P9）
    GpioCtrlRegs.GPAMUX1.bit.GPIO0 = 1;
#else
    // R5：GPAGMUX1:GPAMUX1 = 00:00 => GPIO0 為 GPIO 輸出，ISR 內翻轉（spec §5.1，P9）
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
#if HW_PART == 3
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

#if HW_PART == 3
    // ---- R3：EPWM1A 輸出（spec §5.1）----
    EPwm1Regs.CMPCTL.bit.SHDWAMODE = 0;     // CMPA 影子模式
    EPwm1Regs.CMPCTL.bit.LOADAMODE = 0;     // CTR = 0 時載入
    EPwm1Regs.CMPA.bit.CMPA        = 0;     // 開機 0 %
    EPwm1Regs.AQCTLA.all           = 0;
    EPwm1Regs.AQCTLA.bit.ZRO       = 2;     // CTR = 0：Set（High）
    EPwm1Regs.AQCTLA.bit.CAU       = 1;     // CTR = CMPA（上數）：Clear（Low）
#else
    // ---- R5：EPWM1 只在背景計數產生 SOCA，不輸出 ----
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
    // 內部 3.3 V 參考（spec §5.2；HW_PART 3、5 皆為內部參考）。
    // ADCA/B/C 共用 VREFHI 腳位（J15），三組設成相同模式避免衝突；J15 在配置 A 必須空著。
    SetVREF(ADC_ADCA, ADC_INTERNAL, ADC_VREF3P3);
    SetVREF(ADC_ADCB, ADC_INTERNAL, ADC_VREF3P3);
    SetVREF(ADC_ADCC, ADC_INTERNAL, ADC_VREF3P3);

    EALLOW;
#if HW_PART == 3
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
