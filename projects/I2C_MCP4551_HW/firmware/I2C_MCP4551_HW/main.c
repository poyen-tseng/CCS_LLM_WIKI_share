//
// main.c
// Report 5: F280049C I2CA and MCP4551-103E/MS (approved spec v1.3)
//
// After start-up the program only waits. The debugger (or the oscilloscope
// stage) writes one command to g_ctl.cmd. See ccs\OPERATION_v1.3.md.
//
#include "F28x_Project.h"
#include "i2c_hw.h"
#include "wiper_flow.h"

void main(void)
{
    InitSysCtrl();                      // 20 MHz crystal, SYSCLK = 100 MHz

    DINT;
    InitGpio();
    InitPieCtrl();
    IER = 0x0000;
    IFR = 0x0000;
    InitPieVectTable();

    Flow_init();
    I2cHw_init();

    for(;;)
    {
        Flow_poll();
    }
}
