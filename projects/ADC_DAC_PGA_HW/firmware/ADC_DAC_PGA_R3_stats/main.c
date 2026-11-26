
// Included Files

#include "F28x_Project.h"
#include "Init.h"


// 9_ADC_DAC_PGA_lecture_HW.pdf 作業（spec v1.1 §6）。工作由 Init.h 的 HW_PART 選擇。
// 中斷在 f28004x_defaultisr.c：HW_PART 3 => ADCA1_ISR；HW_PART 5 => ADCB1_ISR。
void main(void)
{
    InitSysCtrl();          // SYSCLK = 100 MHz
    Init_GPIO();
    Init_PIE();
    Init_TempSensor();      // HW_PART 5 才有動作
    Init_ADC();
    Init_ADCSOC();
    Init_ePWM();            // 最後啟動 EPWM1，開始 100 kHz SOCA
    EINT;
    ERTM;
    while(1)
    {
#if HW_PART == 3
        // ADC 雜訊統計清零（CCS 寫 statReset = 1）。短暫關中斷避免 ISR 同時寫入；
        // 清零期間最多延後一次 ADCA1 中斷（只在清零當下，正常量測不受影響）。
        if (statReset != 0U)
        {
            Uint16 k;
            DINT;
            for (k = 0U; k < ADC_HIST_N; k++)
            {
                adcHistLo[k] = 0UL;
                adcHistHi[k] = 0UL;
            }
            adcStatCount = 0UL;
            adcStatMin   = 0xFFFFU;
            adcStatMax   = 0U;
            adcOvfCount  = 0UL;
            statReset    = 0U;
            EINT;
        }
#endif
    }
}
