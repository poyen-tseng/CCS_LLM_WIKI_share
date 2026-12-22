
// Included Files

#include "F28x_Project.h"
#include "Init.h"


// 10_SCI_lecture.pdf 第 31 頁。
// 電腦以 9600 bps 送 5 個位元組給 SCIB，收滿後回傳 5 個位元組。
// 前 3 筆固定是字元 '0'，只有第 4、5 筆是收到的內容，所以送 0123A 會得到 0003A。
#define TX_BUF_size 5
#define RX_BUF_size 5

uint16_t RX_BUF[RX_BUF_size], TX_BUF[TX_BUF_size];
uint16_t rx_ptr = 0, tx_ptr = 0;

void TX_RX_CHECK(void);

void main(void)
{
    InitSysCtrl();
    Init_GPIO();
    Init_PIE();
    Init_SCIB();

    // 清除收發緩衝區
    for(rx_ptr = 0; rx_ptr < RX_BUF_size; rx_ptr++)
    {
        RX_BUF[rx_ptr] = 0;
        TX_BUF[rx_ptr] = 0;
    }
    rx_ptr = 0;
    tx_ptr = 0;

    while(1)
    {
        TX_RX_CHECK();
    }
}


void TX_RX_CHECK(void)
{
    // 接收 FIFO 內有資料才讀，一次讀一筆
    if(ScibRegs.SCIFFRX.bit.RXFFST != 0)
    {
        RX_BUF[rx_ptr] = ScibRegs.SCIRXBUF.bit.SAR;
        rx_ptr++;
        // 收滿 5 筆後，把 5 筆資料寫入發送 FIFO
        if(rx_ptr == RX_BUF_size)
        {
            ScibRegs.SCITXBUF.all = 0x30;       // 字元 '0' 的十六進位
            ScibRegs.SCITXBUF.all = 48;         // 字元 '0' 的十進位
            ScibRegs.SCITXBUF.all = '0';        // 字元 '0'
            ScibRegs.SCITXBUF.all = RX_BUF[3];  // 收到的第 4 筆
            ScibRegs.SCITXBUF.all = RX_BUF[4];  // 收到的第 5 筆
            rx_ptr = 0;
            tx_ptr = 0;
        }
    }
}
