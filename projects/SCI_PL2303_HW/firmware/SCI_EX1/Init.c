
/* Init.c */
// 10_SCI_lecture.pdf 第 29、30 頁。

#include "F28x_Project.h"
#include "Init.h"

// SCIB 腳位（第 29 頁）
#define SCIB_RX_PIN 13      // J1 第 3 腳，接傳輸線白色 TXD
#define SCIB_TX_PIN 40      // J1 第 4 腳，接傳輸線綠色 RXD

void Init_GPIO(void)
{
    // 初始化GPIO
    InitGpio();
    EALLOW;
    // GPIO13 = SCIB_RX（mux 6），輸入，開啟內部上拉
    GPIO_SetupPinMux(SCIB_RX_PIN, GPIO_MUX_CPU1, 6);
    GPIO_SetupPinOptions(SCIB_RX_PIN, GPIO_INPUT, GPIO_PUSHPULL);
    // GPIO40 = SCIB_TX（mux 9），輸出
    GPIO_SetupPinMux(SCIB_TX_PIN, GPIO_MUX_CPU1, 9);
    GPIO_SetupPinOptions(SCIB_TX_PIN, GPIO_OUTPUT, GPIO_ASYNC);
    EDIS;
}


void Init_PIE(void)
{
    //
    // 啟用屏蔽功能，屏蔽所有中斷需求，停止中斷功能。
    DINT;
    // 初始化，清空PIE內所有的暫存器。
    InitPieCtrl();
    // 初始化，清空CPU中IER暫存器與IFR暫存器。
    IER = 0x0000;
    IFR = 0x0000;
    // 啟用PIE模組
    PieCtrlRegs.PIECTRL.bit.ENPIE = 1;
    // 初始化中斷向量表
    InitPieVectTable();
    // 本題用輪詢，不開啟任何中斷來源（PIEIER 與 IER 都保持 0）
    // 關閉屏蔽功能
    EINT;
    ERTM;

}


void Init_SCIB(void)
{
    EALLOW;
    // LSPCLK = SYSCLK / 1 = 100 MHz
    ClkCfgRegs.LOSPCP.bit.LSPCLKDIV = 0x00;
    // BRR = 100 MHz / (9600 * 8) - 1 = 1301 = 0x0515，實際 9600.6 bps
    ScibRegs.SCIHBAUD.all = 0x0005;
    ScibRegs.SCILBAUD.all = 0x0015;
    // 8 個資料位元、無同位元、1 個停止位元
    ScibRegs.SCICCR.all = 0x0007;
    // 開啟 TX、RX，SCI 仍在重置狀態
    ScibRegs.SCICTL1.all = 0x0003;
    // 不使用收發中斷
    ScibRegs.SCICTL2.bit.TXINTENA = 0;
    ScibRegs.SCICTL2.bit.RXBKINTENA = 0;
    // 解除重置
    ScibRegs.SCICTL1.all = 0x0023;
    // 啟用發送 FIFO
    ScibRegs.SCIFFTX.all = 0xE040;
    // 啟用接收 FIFO，中斷關閉
    ScibRegs.SCIFFRX.all = 0x2050;
    // 關閉自動鮑率，位元組之間不加延遲
    ScibRegs.SCIFFCT.all = 0x0;
    EDIS;
}
