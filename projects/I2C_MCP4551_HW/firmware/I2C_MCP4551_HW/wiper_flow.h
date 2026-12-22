//
// wiper_flow.h
// Report 5: MCP4551 volatile wiper write / Random Read flow (spec v1.3).
// No hardware access here, so the same source is tested on a PC with a
// simulated device before it runs on the F280049C.
//
#ifndef WIPER_FLOW_H
#define WIPER_FLOW_H

#include <stdint.h>

//
// Fixed by the approved spec v1.3. Only address 00h is ever written.
//
#define MCP_ADDR            0x2EU       // 7-bit address
#define MCP_CMD_RD_WIPER0   0x0CU       // address 00h, command 11b (read)
#define MCP_CMD_WR_WIPER0   0x00U       // address 00h, command 00b, D8 = 0
#define MCP_CMD_RD_TCON     0x4CU       // address 04h, command 11b (read)
#define ORIG_VALUE          0x0080U     // required start value, also restored
#define TEST_VALUE          0x0040U
#define VALUE_MAX           0x0100U
#define VALUE_UNKNOWN       0xFFFFU
#define TCON_WIPER0_ON      0x000FU     // not shut down, A, W and B connected

//
// g_ctl.cmd
//
#define CMD_NONE            0U
#define CMD_PREFLIGHT       1U          // read 00h twice, then read TCON
#define CMD_READ00          2U          // one Random Read of 00h
#define CMD_READ_TCON       3U          // one Random Read of 04h
#define CMD_LOCK            9U          // end of round: refuse all writes
#define CMD_TEST_WRITE      0x0A01U     // one gated write of 0x0040 to 00h
#define CMD_RESTORE         0x0A02U     // one gated write of 0x0080 to 00h

//
// Keys that must be present for a write. They are erased on every use.
//
#define KEY1                0xA55AU
#define KEY2                0x5AA5U
#define KEY_E5_PASS         0xE5A5U     // E5 timing measured and passed
#define KEY_SAVED           0x5AFEU     // original value and write counts are
                                        // on file, no write failed or is unknown
#define KEY_HW_CLEAR        0xE0A5U     // E0 passed and the P0W fault is cleared

//
// g_st.state
//
#define ST_IDLE             0U
#define ST_PREFLIGHT_OK     1U
#define ST_TEST_SENT        2U
#define ST_RESTORE_SENT     3U
#define ST_VERIFIED         4U          // test and restore both read back
#define ST_LOCKED           5U
#define ST_TEST_READ_OK     6U          // 0x0040 read back after the test
#define ST_FAULT            0xEU

//
// g_st.result
//
#define R_OK                0U
#define R_BUS_NOT_IDLE      1U          // SDA or SCL low before START
#define R_NACK              2U
#define R_ARB_LOST          3U
#define R_TIMEOUT           4U
#define R_RANGE             5U          // 00h outside 0x0000-0x0100
#define R_MISMATCH          6U          // two reads differ
#define R_UNEXPECTED        7U          // not the value required at this step
#define R_TCON_BAD          8U          // TCON low four bits are not 1111
#define R_DENIED            10U         // a write gate is closed
#define R_UNKNOWN_CMD       11U
#define R_NEVER_RUN         0xFFFFU

//
// g_st.denyMask: which gates were closed
//
#define DENY_KEYS           0x0001U
#define DENY_E5             0x0002U
#define DENY_NOT_SAVED      0x0004U
#define DENY_PREFLIGHT      0x0008U
#define DENY_ORIG           0x0010U
#define DENY_TEST_COUNT     0x0020U
#define DENY_RESTORE_COUNT  0x0040U
#define DENY_READBACK       0x0080U
#define DENY_INHIBIT        0x0100U
#define DENY_LOCKED         0x0200U
#define DENY_SAME_VALUE     0x0400U     // nothing to restore
#define DENY_HW_HOLD        0x0800U     // hardware hold not cleared

//
// Written by the operator (debugger). All fields are 16 bits, in this order.
//
typedef struct
{
    uint16_t cmd;               // +0  write this one last
    uint16_t key1;              // +1
    uint16_t key2;              // +2
    uint16_t orig;              // +3  original value, copied from the saved file
    uint16_t e5Pass;            // +4
    uint16_t saved;             // +5
    uint16_t priorTest;         // +6  test writes tried before this load
    uint16_t priorRestore;      // +7  restores tried before this load
    uint16_t hwClear;           // +8
} FLOW_CTL;

typedef struct
{
    uint16_t magic;             // +0  0x4551 when the flow is initialised
    uint16_t state;             // +1
    uint16_t lastCmd;           // +2
    uint16_t result;            // +3
    uint16_t phase;             // +4  I2C phase of the last transaction
    uint16_t i2cstr;            // +5  I2CSTR at the end or at the fault
    uint16_t lines;             // +6  before START: bit0 SDA, bit1 SCL
    uint16_t busy;              // +7
    uint16_t heartbeat;         // +8
    uint16_t cmdCount;          // +9  finished commands
    uint16_t rdCount;           // +10 read transactions put on the bus
    uint16_t wrCount;           // +11 data write transactions put on the bus
    uint16_t pre1Hi;            // +12
    uint16_t pre1Lo;            // +13
    uint16_t pre2Hi;            // +14
    uint16_t pre2Lo;            // +15
    uint16_t orig;              // +16 from a passed preflight, else 0xFFFF
    uint16_t preflightOk;       // +17
    uint16_t tcon;              // +18 last TCON value, else 0xFFFF
    uint16_t testCount;         // +19 test writes tried in this session
    uint16_t restoreCount;      // +20 restores tried in this session
    uint16_t rdHi;              // +21 last CMD_READ00
    uint16_t rdLo;              // +22
    uint16_t rdValue;           // +23
    uint16_t rdValid;           // +24
    uint16_t expected;          // +25 value that the next read must return
    uint16_t testOk;            // +26 0x0040 was read back after the test
    uint16_t finalOk;           // +27 0x0080 was read back after the restore
    uint16_t writeInhibit;      // +28 a transfer failed after a write was tried
    uint16_t denyMask;          // +29
} FLOW_STATUS;

extern volatile FLOW_CTL    g_ctl;
extern volatile FLOW_STATUS g_st;

void Flow_init(void);
void Flow_poll(void);

//
// Supplied by i2c_hw.c on the target and by the simulator on the PC.
// Return value is one of R_OK, R_BUS_NOT_IDLE, R_NACK, R_ARB_LOST, R_TIMEOUT.
// phase, i2cstr and lines are filled in by these functions.
//
uint16_t Hw_write2(uint16_t command, uint16_t data);
uint16_t Hw_randomRead(uint16_t command, uint16_t *hi, uint16_t *lo);
void     Hw_delayMs(uint16_t ms);

#endif
