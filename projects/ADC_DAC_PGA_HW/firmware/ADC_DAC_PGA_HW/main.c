
// Included Files

#include "F28x_Project.h"
#include "Init.h"


// 9_ADC_DAC_PGA_lecture_HW.pdf 作業（spec v1.1 §6）。工作由 Init.h 的 HW_PART 選擇。
// 中斷在 f28004x_defaultisr.c：HW_PART 3、4、10、11 => ADCA1_ISR；HW_PART 5 => ADCB1_ISR。
void main(void)
{
    InitSysCtrl();          // SYSCLK = 100 MHz
    Init_GPIO();
    Init_PIE();
#if R12_ENABLED
    Init_R12Stats();        // 顯式初始化 R1/R2 全域變數（.ebss 不會自動清零），須在 EINT 前
#elif HW_PART == 4
    Init_R4Stats();
#endif
    Init_TempSensor();      // HW_PART 5 才有動作
    Init_ADC();
#if HW_PART == 4
    Init_R4Analog();
#endif
    Init_ADCSOC();
    Init_ePWM();            // 最後啟動 EPWM1，開始 100 kHz SOCA
    EINT;
    ERTM;
    while(1)
    {
#if R12_ENABLED
        // chMode 交叉檢查：CCS 改寫 chMode 後切換 SOC 設定（spec §5.3，P11）
        const Uint16 m = chMode;
        if (m != activeChMode)
        {
            if (m <= 2U)
            {
                DINT;
                // 等舊通道的轉換全部結束，避免把舊結果放進新窗。
                EPwm1Regs.ETSEL.bit.SOCAEN = 0;
                while (AdcaRegs.ADCSOCFLG1.all != 0U ||
                       AdcaRegs.ADCCTL1.bit.ADCBSY != 0U)
                {
                }
                R12_ApplyChMode(m);
                PieCtrlRegs.PIEIFR1.bit.INTx1 = 0;
                IFR &= ~M_INT1;
                PieCtrlRegs.PIEACK.all = PIEACK_GROUP1;
                R12_StatClear();
                activeChMode = m;
                EPwm1Regs.ETSEL.bit.SOCAEN = 1;
                EINT;
            }
            else
            {
                chMode = activeChMode;  // 無效值：恢復原設定
            }
        }
        // statReset：清除執行中累積、statReady、adcOvfCount 後回 0，開始新的一窗
        if (statReset == 1U)
        {
            DINT;
            R12_StatClear();
            adcOvfCount = 0UL;
            statReset   = 0U;
            EINT;
        }
#elif HW_PART == 4
        if (statReset == 1U)
        {
            DINT;
            R4_StatClear();
            adcOvfCount = 0UL;
            statReset = 0U;
            EINT;
        }
#endif
    }
}
