//
// i2c_hw.c
// I2CA master, polling, non-repeat mode with FIFO. No interrupts are used.
// SDA = GPIO35 (J1.10), SCL = GPIO37 (J1.9). External 10 k pull-ups.
//
#include "i2c_hw.h"
#include "wiper_flow.h"

#define MDR_BASE    0x4020U             // FREE = 1, IRS = 1, 8 data bits
#define MDR_STT     0x2000U
#define MDR_STP     0x0800U
#define MDR_MST     0x0400U
#define MDR_TRX     0x0200U

#define STR_ARBL    0x0001U
#define STR_NACK    0x0002U
#define STR_ARDY    0x0004U
#define STR_SCD     0x0020U
#define STR_BB      0x1000U
#define STR_W1C     0x603FU             // write 1 to clear the latched flags

static Uint32 msTicks(Uint16 ms)
{
    return((Uint32)ms * SYSCLK_PER_MS);
}

//
// CPU Timer 0 runs freely downwards. It stops when the CPU is halted.
//
static Uint32 now(void)
{
    return(CpuTimer0Regs.TIM.all);
}

void Hw_delayMs(uint16_t ms)
{
    Uint32 start = now();

    while((start - now()) < msTicks(ms))
    {
    }
}

static void i2cReset(void)
{
    //
    // IRS = 0 releases SDA and SCL and clears the status flags.
    //
    I2caRegs.I2CMDR.all = 0x4000U;
    I2caRegs.I2CIER.all = 0x0000U;
    I2caRegs.I2CPSC.all = I2C_IPSC;
    I2caRegs.I2CCLKL = I2C_CLKL;
    I2caRegs.I2CCLKH = I2C_CLKH;
    I2caRegs.I2CSAR.all = MCP_ADDR;
    I2caRegs.I2CCNT = 0U;
    I2caRegs.I2CFFTX.all = 0x4000U;     // FIFO on, transmit FIFO in reset
    I2caRegs.I2CFFRX.all = 0x0000U;     // receive FIFO in reset
    I2caRegs.I2CMDR.all = MDR_BASE;
    I2caRegs.I2CFFTX.all = 0x6000U;
    I2caRegs.I2CFFRX.all = 0x2000U;
    I2caRegs.I2CSTR.all = STR_W1C;
}

void I2cHw_init(void)
{
    EALLOW;
    CpuSysRegs.PCLKCR9.bit.I2C_A = 1;

    GpioCtrlRegs.GPBPUD.bit.GPIO35 = 1;     // internal pull-up off
    GpioCtrlRegs.GPBPUD.bit.GPIO37 = 1;
    GpioCtrlRegs.GPBODR.bit.GPIO35 = 1;     // open drain
    GpioCtrlRegs.GPBODR.bit.GPIO37 = 1;
    GpioCtrlRegs.GPBDIR.bit.GPIO35 = 0;
    GpioCtrlRegs.GPBDIR.bit.GPIO37 = 0;
    GpioCtrlRegs.GPBINV.bit.GPIO35 = 0;
    GpioCtrlRegs.GPBINV.bit.GPIO37 = 0;
    GpioCtrlRegs.GPBQSEL1.bit.GPIO35 = 3;   // asynchronous input
    GpioCtrlRegs.GPBQSEL1.bit.GPIO37 = 3;
    GpioCtrlRegs.GPBMUX1.bit.GPIO35 = 0;
    GpioCtrlRegs.GPBMUX1.bit.GPIO37 = 0;
    GpioCtrlRegs.GPBGMUX1.bit.GPIO35 = 0;
    GpioCtrlRegs.GPBGMUX1.bit.GPIO37 = 0;
    EDIS;

    //
    // Set up the module first, so it already releases the bus when the
    // pins are connected to it.
    //
    i2cReset();

    EALLOW;
    GpioCtrlRegs.GPBMUX1.bit.GPIO35 = 3;    // function 3: I2CA_SDA
    GpioCtrlRegs.GPBMUX1.bit.GPIO37 = 3;    // function 3: I2CA_SCL
    EDIS;

    CpuTimer0Regs.TCR.bit.TSS = 1;
    CpuTimer0Regs.TCR.bit.TIE = 0;
    CpuTimer0Regs.TCR.bit.FREE = 0;
    CpuTimer0Regs.TCR.bit.SOFT = 0;
    CpuTimer0Regs.TPR.all = 0;
    CpuTimer0Regs.TPRH.all = 0;
    CpuTimer0Regs.PRD.all = 0xFFFFFFFFUL;
    CpuTimer0Regs.TCR.bit.TRB = 1;
    CpuTimer0Regs.TCR.bit.TSS = 0;

    Hw_delayMs(2U);
    I2caRegs.I2CSTR.all = STR_W1C;
}

static Uint16 readLines(void)
{
    return((Uint16)(GpioDataRegs.GPBDAT.bit.GPIO35 |
                    (GpioDataRegs.GPBDAT.bit.GPIO37 << 1)));
}

//
// Record the fault and release the bus. The transaction is not repeated.
//
static uint16_t fail(uint16_t code)
{
    Uint32 start;

    g_st.i2cstr = I2caRegs.I2CSTR.all;
    if(code == R_NACK)
    {
        // Finish the refused transaction with one STOP.
        I2caRegs.I2CMDR.all = MDR_BASE | MDR_MST | MDR_TRX | MDR_STP;
        start = now();
        while((I2caRegs.I2CMDR.bit.STP != 0U) && ((start - now()) < msTicks(1U)))
        {
        }
    }
    i2cReset();
    return(code);
}

static uint16_t begin(void)
{
    Uint32 start;

    g_st.phase = PH_IDLE_CHECK;
    //
    // BB stays set when the lines were low at start-up, so reset the module
    // first. This sends nothing. Then both lines must stay high for 1 ms.
    //
    i2cReset();
    start = now();
    do
    {
        g_st.lines = readLines();
        if((g_st.lines != 3U) || (I2caRegs.I2CSTR.bit.BB != 0U))
        {
            g_st.i2cstr = I2caRegs.I2CSTR.all;
            return(R_BUS_NOT_IDLE);
        }
    }
    while((start - now()) < msTicks(1U));
    return(R_OK);
}

//
// Wait for a flag in I2CSTR. NACK and arbitration loss end the wait.
//
static uint16_t waitFlag(Uint16 flag, Uint32 start)
{
    Uint16 str;

    for(;;)
    {
        str = I2caRegs.I2CSTR.all;
        if((str & STR_ARBL) != 0U)
        {
            return(R_ARB_LOST);
        }
        if((str & STR_NACK) != 0U)
        {
            return(R_NACK);
        }
        if((str & flag) != 0U)
        {
            return(R_OK);
        }
        if((start - now()) >= msTicks(XFER_TIMEOUT_MS))
        {
            return(R_TIMEOUT);
        }
    }
}

static uint16_t finish(Uint32 start)
{
    while(((I2caRegs.I2CSTR.all & STR_BB) != 0U) ||
          (I2caRegs.I2CMDR.bit.STP != 0U))
    {
        if((start - now()) >= msTicks(XFER_TIMEOUT_MS))
        {
            return(fail(R_TIMEOUT));
        }
    }
    g_st.i2cstr = I2caRegs.I2CSTR.all;
    g_st.phase = PH_DONE;
    return(R_OK);
}

//
// S 5C A command A data A P
//
uint16_t Hw_write2(uint16_t command, uint16_t data)
{
    Uint32 start;
    uint16_t r = begin();

    if(r != R_OK)
    {
        return(r);
    }
    g_st.phase = PH_WRITE;
    I2caRegs.I2CCNT = 2U;
    I2caRegs.I2CDXR.all = command;
    I2caRegs.I2CDXR.all = data;
    start = now();
    I2caRegs.I2CMDR.all = MDR_BASE | MDR_MST | MDR_TRX | MDR_STT | MDR_STP;

    r = waitFlag(STR_SCD, start);
    if(r != R_OK)
    {
        return(fail(r));
    }
    return(finish(start));
}

//
// S 5C A command A Sr 5D A high A low NA P
//
uint16_t Hw_randomRead(uint16_t command, uint16_t *hi, uint16_t *lo)
{
    Uint32 start;
    uint16_t r = begin();

    if(r != R_OK)
    {
        return(r);
    }

    g_st.phase = PH_READ_POINTER;
    I2caRegs.I2CCNT = 1U;
    I2caRegs.I2CDXR.all = command;
    start = now();
    I2caRegs.I2CMDR.all = MDR_BASE | MDR_MST | MDR_TRX | MDR_STT;
    r = waitFlag(STR_ARDY, start);      // count is 0 and no STOP was asked for
    if(r != R_OK)
    {
        return(fail(r));
    }

    g_st.phase = PH_READ_DATA;
    I2caRegs.I2CCNT = 2U;
    I2caRegs.I2CMDR.all = MDR_BASE | MDR_MST | MDR_STT | MDR_STP;
    r = waitFlag(STR_SCD, start);       // repeated START, 2 bytes, NACK, STOP
    if(r != R_OK)
    {
        return(fail(r));
    }
    while(I2caRegs.I2CFFRX.bit.RXFFST < 2U)
    {
        if((start - now()) >= msTicks(XFER_TIMEOUT_MS))
        {
            return(fail(R_TIMEOUT));
        }
    }
    *hi = I2caRegs.I2CDRR.all & 0xFFU;
    *lo = I2caRegs.I2CDRR.all & 0xFFU;
    return(finish(start));
}
