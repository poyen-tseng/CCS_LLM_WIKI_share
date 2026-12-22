//
// wiper_flow.c
// Nothing is sent at power-up. Every transaction starts from g_ctl.cmd.
// A write is counted before it is sent, and it is never repeated.
//
#include "wiper_flow.h"

volatile FLOW_CTL    g_ctl;
volatile FLOW_STATUS g_st;

static void clearWriteInputs(void)
{
    g_ctl.key1 = 0U;
    g_ctl.key2 = 0U;
    g_ctl.orig = VALUE_UNKNOWN;
    g_ctl.e5Pass = 0U;
    g_ctl.saved = 0U;
    g_ctl.priorTest = VALUE_UNKNOWN;        // unknown history closes the gate
    g_ctl.priorRestore = VALUE_UNKNOWN;
    g_ctl.hwClear = 0U;
}

void Flow_init(void)
{
    g_ctl.cmd = CMD_NONE;
    clearWriteInputs();

    g_st.state = ST_IDLE;
    g_st.lastCmd = CMD_NONE;
    g_st.result = R_NEVER_RUN;
    g_st.phase = 0U;
    g_st.i2cstr = 0U;
    g_st.lines = 0U;
    g_st.busy = 0U;
    g_st.heartbeat = 0U;
    g_st.cmdCount = 0U;
    g_st.rdCount = 0U;
    g_st.wrCount = 0U;
    g_st.pre1Hi = VALUE_UNKNOWN;
    g_st.pre1Lo = VALUE_UNKNOWN;
    g_st.pre2Hi = VALUE_UNKNOWN;
    g_st.pre2Lo = VALUE_UNKNOWN;
    g_st.orig = VALUE_UNKNOWN;
    g_st.preflightOk = 0U;
    g_st.tcon = VALUE_UNKNOWN;
    g_st.testCount = 0U;
    g_st.restoreCount = 0U;
    g_st.rdHi = VALUE_UNKNOWN;
    g_st.rdLo = VALUE_UNKNOWN;
    g_st.rdValue = VALUE_UNKNOWN;
    g_st.rdValid = 0U;
    g_st.expected = ORIG_VALUE;
    g_st.testOk = 0U;
    g_st.finalOk = 0U;
    g_st.writeInhibit = 0U;
    g_st.denyMask = 0U;
    g_st.magic = 0x4551U;
}

static uint16_t readReg(uint16_t command, uint16_t *hi, uint16_t *lo)
{
    uint16_t r;

    *hi = VALUE_UNKNOWN;
    *lo = VALUE_UNKNOWN;
    r = Hw_randomRead(command, hi, lo);
    if(r != R_BUS_NOT_IDLE)
    {
        g_st.rdCount++;
    }
    if((r != R_OK) && (g_st.testCount != 0U))
    {
        // Communication is no longer reliable: no blind restore.
        g_st.writeInhibit = 1U;
    }
    return(r);
}

static uint16_t joinValue(uint16_t hi, uint16_t lo)
{
    return((uint16_t)(((hi & 0xFFU) << 8) | (lo & 0xFFU)));
}

static uint16_t readTcon(void)
{
    uint16_t hi, lo, r;

    g_st.tcon = VALUE_UNKNOWN;
    r = readReg(MCP_CMD_RD_TCON, &hi, &lo);
    if(r == R_OK)
    {
        g_st.tcon = joinValue(hi, lo);
        if((g_st.tcon & TCON_WIPER0_ON) != TCON_WIPER0_ON)
        {
            r = R_TCON_BAD;
        }
    }
    return(r);
}

static uint16_t doPreflight(void)
{
    uint16_t hi, lo, r, v1, v2;

    if(g_st.state == ST_LOCKED)
    {
        g_st.denyMask = DENY_LOCKED;
        return(R_DENIED);
    }
    if((g_st.testCount != 0U) || (g_st.restoreCount != 0U))
    {
        // The original value must not be replaced after a write.
        g_st.denyMask = DENY_TEST_COUNT;
        return(R_DENIED);
    }

    g_st.preflightOk = 0U;
    g_st.orig = VALUE_UNKNOWN;
    g_st.pre1Hi = VALUE_UNKNOWN;
    g_st.pre1Lo = VALUE_UNKNOWN;
    g_st.pre2Hi = VALUE_UNKNOWN;
    g_st.pre2Lo = VALUE_UNKNOWN;

    r = readReg(MCP_CMD_RD_WIPER0, &hi, &lo);
    g_st.pre1Hi = hi;
    g_st.pre1Lo = lo;
    if(r != R_OK)
    {
        return(r);
    }
    v1 = joinValue(hi, lo);

    Hw_delayMs(5U);

    r = readReg(MCP_CMD_RD_WIPER0, &hi, &lo);
    g_st.pre2Hi = hi;
    g_st.pre2Lo = lo;
    if(r != R_OK)
    {
        return(r);
    }
    v2 = joinValue(hi, lo);

    Hw_delayMs(5U);
    r = readTcon();
    if(r != R_OK)
    {
        return(r);
    }

    if(v1 != v2)
    {
        return(R_MISMATCH);
    }
    if(v1 > VALUE_MAX)
    {
        return(R_RANGE);
    }
    if(v1 != ORIG_VALUE)
    {
        return(R_UNEXPECTED);           // never write 0x0080 first to fix this
    }
    g_st.orig = v1;
    g_st.preflightOk = 1U;
    g_st.state = ST_PREFLIGHT_OK;
    return(R_OK);
}

static uint16_t doRead00(void)
{
    uint16_t hi, lo, r;

    g_st.rdValid = 0U;
    g_st.finalOk = 0U;
    g_st.rdValue = VALUE_UNKNOWN;
    r = readReg(MCP_CMD_RD_WIPER0, &hi, &lo);
    g_st.rdHi = hi;
    g_st.rdLo = lo;
    if(r != R_OK)
    {
        return(r);
    }
    g_st.rdValue = joinValue(hi, lo);
    if(g_st.rdValue > VALUE_MAX)
    {
        return(R_RANGE);
    }
    g_st.rdValid = 1U;
    if(g_st.rdValue != g_st.expected)
    {
        return(R_UNEXPECTED);
    }
    if(g_st.restoreCount != 0U)
    {
        g_st.finalOk = 1U;
        if(g_st.state != ST_LOCKED)
        {
            // A restored value does not turn a failed test into a pass.
            g_st.state = (g_st.testOk != 0U) ? ST_VERIFIED : ST_FAULT;
        }
    }
    else if(g_st.testCount != 0U)
    {
        g_st.testOk = 1U;
        if((g_st.state != ST_LOCKED) && (g_st.state != ST_FAULT))
        {
            g_st.state = ST_TEST_READ_OK;
        }
    }
    return(R_OK);
}

//
// The only place that sends data. The command byte is always 0x00, so no
// register other than 00h can be written.
//
static uint16_t sendWrite(uint16_t value)
{
    uint16_t r;

    g_st.rdValid = 0U;                  // a new read must follow this write
    g_st.finalOk = 0U;
    r = Hw_write2(MCP_CMD_WR_WIPER0, value);
    if(r != R_BUS_NOT_IDLE)
    {
        g_st.wrCount++;
    }
    if(r != R_OK)
    {
        g_st.writeInhibit = 1U;
    }
    return(r);
}

static uint16_t doGatedWrite(uint16_t cmd)
{
    FLOW_CTL in;
    uint16_t deny = 0U;

    //
    // Copy the inputs, then erase them, so one approval works only once.
    //
    in.key1 = g_ctl.key1;
    in.key2 = g_ctl.key2;
    in.orig = g_ctl.orig;
    in.e5Pass = g_ctl.e5Pass;
    in.saved = g_ctl.saved;
    in.priorTest = g_ctl.priorTest;
    in.priorRestore = g_ctl.priorRestore;
    in.hwClear = g_ctl.hwClear;
    clearWriteInputs();

    if((in.key1 != KEY1) || (in.key2 != KEY2))   { deny |= DENY_KEYS; }
    if(in.e5Pass != KEY_E5_PASS)                 { deny |= DENY_E5; }
    if(in.saved != KEY_SAVED)                    { deny |= DENY_NOT_SAVED; }
    if(in.hwClear != KEY_HW_CLEAR)               { deny |= DENY_HW_HOLD; }
    if(in.orig != ORIG_VALUE)                    { deny |= DENY_ORIG; }
    if(g_st.writeInhibit != 0U)                  { deny |= DENY_INHIBIT; }
    if(g_st.state == ST_LOCKED)                  { deny |= DENY_LOCKED; }
    if((in.priorRestore != 0U) || (g_st.restoreCount != 0U))
    {
        deny |= DENY_RESTORE_COUNT;
    }

    if(cmd == CMD_TEST_WRITE)
    {
        if((g_st.preflightOk != 1U) || (g_st.orig != ORIG_VALUE))
        {
            deny |= DENY_PREFLIGHT;
        }
        if((in.priorTest != 0U) || (g_st.testCount != 0U))
        {
            deny |= DENY_TEST_COUNT;
        }
    }
    else
    {
        //
        // Exactly one test write must exist, either in this session or in
        // the saved record of this round. The last read must prove that the
        // value differs from the original.
        //
        if(!(((in.priorTest == 0U) && (g_st.testCount == 1U)) ||
             ((in.priorTest == 1U) && (g_st.testCount == 0U))))
        {
            deny |= DENY_TEST_COUNT;
        }
        if(g_st.rdValid != 1U)                   { deny |= DENY_READBACK; }
        else if(g_st.rdValue == ORIG_VALUE)      { deny |= DENY_SAME_VALUE; }
    }

    g_st.denyMask = deny;
    if(deny != 0U)
    {
        return(R_DENIED);
    }

    g_st.preflightOk = 0U;
    if(cmd == CMD_TEST_WRITE)
    {
        g_st.testCount++;
        g_st.expected = TEST_VALUE;
        g_st.state = ST_TEST_SENT;
        return(sendWrite(TEST_VALUE));
    }
    g_st.restoreCount++;
    g_st.expected = ORIG_VALUE;
    g_st.state = ST_RESTORE_SENT;
    return(sendWrite(ORIG_VALUE));
}

void Flow_poll(void)
{
    uint16_t cmd, r;

    g_st.heartbeat++;
    cmd = g_ctl.cmd;
    if(cmd == CMD_NONE)
    {
        return;
    }

    g_st.busy = 1U;
    g_ctl.cmd = CMD_NONE;
    g_st.denyMask = 0U;
    g_st.lastCmd = cmd;

    switch(cmd)
    {
        case CMD_PREFLIGHT:   r = doPreflight();      break;
        case CMD_READ00:      r = doRead00();         break;
        case CMD_READ_TCON:   r = readTcon();         break;
        case CMD_TEST_WRITE:
        case CMD_RESTORE:     r = doGatedWrite(cmd);  break;
        case CMD_LOCK:
            clearWriteInputs();
            g_st.state = ST_LOCKED;
            r = R_OK;
            break;
        default:              r = R_UNKNOWN_CMD;      break;
    }

    g_st.result = r;
    if((r != R_OK) && (r != R_DENIED) && (r != R_UNKNOWN_CMD))
    {
        g_st.preflightOk = 0U;
        if(g_st.state != ST_LOCKED)
        {
            g_st.state = ST_FAULT;
        }
    }
    g_st.cmdCount++;
    g_st.busy = 0U;
}
