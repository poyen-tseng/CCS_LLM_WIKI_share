/* Host test: the real wiper_flow.c with a simulated MCP4551. No hardware. */
#include <stdio.h>
#include <string.h>
#include "wiper_flow.h"

static uint16_t wiper, tcon, wrResult, rdResult, flip, stuck;
static int writes, reads, badBus, fails, checks;
static uint16_t lastCmdByte, lastData;

/* Anything except write 00h = 40/80 and read 00h/04h is a specification error. */
uint16_t Hw_write2(uint16_t c, uint16_t d)
{
    if(c != 0x00 || (d != 0x40 && d != 0x80)) badBus++;
    if(wrResult == R_BUS_NOT_IDLE) return wrResult;
    writes++; lastCmdByte = c; lastData = d;
    if(wrResult != R_OK) return wrResult;
    if(!stuck) wiper = (uint16_t)(((c & 1) << 8) | d);
    return R_OK;
}
uint16_t Hw_randomRead(uint16_t c, uint16_t *h, uint16_t *l)
{
    uint16_t v;
    if(c != 0x0C && c != 0x4C) { badBus++; return R_NACK; }
    if(rdResult != R_OK) return rdResult;
    reads++;
    v = (c == 0x4C) ? tcon : wiper;
    if(c == 0x0C && flip && (reads & 1) == 0) v ^= 1;
    *h = v >> 8; *l = v & 0xFF; return R_OK;
}
void Hw_delayMs(uint16_t ms) { (void)ms; }

static void reload(void) { memset((void*)&g_st, 0xA5, sizeof g_st); memset((void*)&g_ctl, 0xA5, sizeof g_ctl); Flow_init(); }
static void fresh(uint16_t v)
{ wiper = v; tcon = 0x1FF; wrResult = rdResult = flip = stuck = 0; writes = reads = 0; reload(); }
static uint16_t cmd(uint16_t c) { g_ctl.cmd = c; Flow_poll(); return g_st.result; }
static void arm(uint16_t pt, uint16_t pr)
{ g_ctl.key1 = KEY1; g_ctl.key2 = KEY2; g_ctl.orig = 0x80; g_ctl.e5Pass = KEY_E5_PASS; g_ctl.saved = KEY_SAVED;
  g_ctl.priorTest = pt; g_ctl.priorRestore = pr; g_ctl.hwClear = KEY_HW_CLEAR; }
#define CK(x) do { checks++; if(!(x)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while(0)
#define NOTEST()    do { int w = writes; arm(0, 0); CK(cmd(CMD_TEST_WRITE) == R_DENIED && writes == w); } while(0)
#define NORESTORE() do { int w = writes; arm(0, 0); CK(cmd(CMD_RESTORE) == R_DENIED && writes == w); } while(0)

/* close one gate */
static void breakGate(int i)
{
    if(i == 1) g_ctl.key1 = 0;           if(i == 2) g_ctl.key2 = 0;       if(i == 3) g_ctl.orig = 0x40;
    if(i == 4) g_ctl.e5Pass = 1;         if(i == 5) g_ctl.saved = 0;      if(i == 6) g_ctl.hwClear = 0;
    if(i == 7) g_ctl.priorTest = VALUE_UNKNOWN; if(i == 8) g_ctl.priorRestore = 1; if(i == 9) g_ctl.priorRestore = VALUE_UNKNOWN;
    if(i == 10) g_ctl.priorTest = 1;
}

int main(void)
{
    int i; uint16_t v;

    /* power-up: nothing on the bus */
    fresh(0x80); for(i = 0; i < 1000; i++) Flow_poll();
    CK(reads == 0 && writes == 0 && g_st.state == ST_IDLE && g_st.magic == 0x4551);

    /* complete normal round: 0080 -> 0040 -> 0080 with exactly two writes */
    fresh(0x80); CK(cmd(CMD_PREFLIGHT) == R_OK && reads == 3 && writes == 0 && g_st.orig == 0x80 && g_st.tcon == 0x1FF);
    CK(cmd(CMD_READ00) == R_OK && writes == 0 && !g_st.testOk && !g_st.finalOk && g_st.state == ST_PREFLIGHT_OK);
    NORESTORE();
    arm(0, 0); CK(cmd(CMD_TEST_WRITE) == R_OK && writes == 1 && lastCmdByte == 0x00 && lastData == 0x40);
    CK(g_ctl.key1 == 0 && g_ctl.hwClear == 0 && g_ctl.priorTest == VALUE_UNKNOWN);
    NORESTORE();                                                     /* readback comes first */
    CK(cmd(CMD_READ00) == R_OK && g_st.rdHi == 0 && g_st.rdLo == 0x40 && g_st.testOk && !g_st.finalOk && g_st.state == ST_TEST_READ_OK);
    NOTEST(); CK(cmd(CMD_PREFLIGHT) == R_DENIED && g_st.orig == 0x80);
    CK(cmd(CMD_RESTORE) == R_DENIED && writes == 1);                 /* keys were erased */
    arm(0, 0); CK(cmd(CMD_RESTORE) == R_OK && writes == 2 && lastCmdByte == 0x00 && lastData == 0x80 && !g_st.finalOk);
    CK(cmd(CMD_READ00) == R_OK && g_st.finalOk && g_st.testOk && g_st.state == ST_VERIFIED && wiper == 0x80);
    NORESTORE(); NOTEST(); CK(cmd(CMD_LOCK) == R_OK); NOTEST(); NORESTORE();
    CK(cmd(CMD_PREFLIGHT) == R_DENIED && cmd(CMD_READ00) == R_OK && g_st.state == ST_LOCKED && writes == 2);

    /* every other start value: preflight fails and nothing is written */
    for(v = 0; v <= 0x1FF; v++) if(v != 0x80) {
        fresh(v); CK(cmd(CMD_PREFLIGHT) == (v > 0x100 ? R_RANGE : R_UNEXPECTED) && g_st.orig == VALUE_UNKNOWN); NOTEST(); NORESTORE(); CK(writes == 0);
    }
    /* TCON: only the low four bits decide */
    for(v = 0; v <= 0x1FF; v++) {
        fresh(0x80); tcon = v; CK(cmd(CMD_PREFLIGHT) == ((v & 15) == 15 ? R_OK : R_TCON_BAD)); if((v & 15) != 15) NOTEST();
    }

    /* each gate alone must stop the test write and the restore */
    fresh(0x80); NOTEST(); CK(g_st.denyMask == DENY_PREFLIGHT);
    for(i = 1; i <= 10; i++) {
        fresh(0x80); cmd(CMD_PREFLIGHT); arm(0, 0); breakGate(i); CK(cmd(CMD_TEST_WRITE) == R_DENIED && writes == 0 && g_st.testCount == 0 && g_st.denyMask);
        CK(cmd(CMD_TEST_WRITE) == R_DENIED && writes == 0);
        fresh(0x80); cmd(CMD_PREFLIGHT); arm(0, 0); cmd(CMD_TEST_WRITE); cmd(CMD_READ00); arm(0, 0); breakGate(i);
        CK(cmd(CMD_RESTORE) == R_DENIED && writes == 1 && g_st.restoreCount == 0);
    }

    /* read faults before the test keep the gate closed */
    fresh(0x80); flip = 1; CK(cmd(CMD_PREFLIGHT) == R_MISMATCH && g_st.orig == VALUE_UNKNOWN); NOTEST();
    for(i = R_BUS_NOT_IDLE; i <= R_TIMEOUT; i++) {
        fresh(0x80); rdResult = (uint16_t)i; CK(cmd(CMD_PREFLIGHT) == i && g_st.state == ST_FAULT); NOTEST();
        fresh(0x80); cmd(CMD_PREFLIGHT); rdResult = (uint16_t)i; CK(cmd(CMD_READ00) == i); rdResult = 0; NOTEST(); CK(writes == 0);
    }
    /* the value changed after the preflight (for example a power loss) */
    fresh(0x80); cmd(CMD_PREFLIGHT); wiper = 0x7F; CK(cmd(CMD_READ00) == R_UNEXPECTED); NOTEST();

    /* write faults: counted, inhibited, never repeated, no blind restore */
    for(i = R_BUS_NOT_IDLE; i <= R_TIMEOUT; i++) {
        fresh(0x80); cmd(CMD_PREFLIGHT); arm(0, 0); wrResult = (uint16_t)i; CK(cmd(CMD_TEST_WRITE) == i && g_st.testCount == 1 && g_st.writeInhibit && g_st.state == ST_FAULT);
        wrResult = 0; NOTEST(); wiper = 0x40; cmd(CMD_READ00); NORESTORE();
        fresh(0x80); cmd(CMD_PREFLIGHT); arm(0, 0); cmd(CMD_TEST_WRITE); cmd(CMD_READ00); arm(0, 0); wrResult = (uint16_t)i;
        CK(cmd(CMD_RESTORE) == i && g_st.restoreCount == 1 && g_st.writeInhibit); wrResult = 0; NORESTORE();
        /* read fault after the test write: also locked, even if a later read works */
        fresh(0x80); cmd(CMD_PREFLIGHT); arm(0, 0); cmd(CMD_TEST_WRITE); rdResult = (uint16_t)i; CK(cmd(CMD_READ00) == i); rdResult = 0; cmd(CMD_READ00); NORESTORE(); CK(writes == 1);
    }
    /* write had no effect: test fails, nothing to restore */
    fresh(0x80); cmd(CMD_PREFLIGHT); arm(0, 0); stuck = 1; cmd(CMD_TEST_WRITE); CK(cmd(CMD_READ00) == R_UNEXPECTED && !g_st.testOk); NORESTORE(); CK(writes == 1);
    /* wrong readback but reliable bus: test fails, one restore is allowed */
    fresh(0x80); cmd(CMD_PREFLIGHT); arm(0, 0); cmd(CMD_TEST_WRITE); wiper = 0x41; CK(cmd(CMD_READ00) == R_UNEXPECTED && !g_st.testOk);
    arm(0, 0); CK(cmd(CMD_RESTORE) == R_OK && writes == 2); CK(cmd(CMD_READ00) == R_OK && g_st.finalOk && !g_st.testOk && g_st.state == ST_FAULT);
    /* restore had no effect: never reported as restored */
    fresh(0x80); cmd(CMD_PREFLIGHT); arm(0, 0); cmd(CMD_TEST_WRITE); cmd(CMD_READ00); stuck = 1; arm(0, 0); cmd(CMD_RESTORE);
    CK(cmd(CMD_READ00) == R_UNEXPECTED && !g_st.finalOk); NORESTORE(); CK(writes == 2);

    /* program reloaded after the test write: only the restore can go on */
    fresh(0x80); cmd(CMD_PREFLIGHT); arm(0, 0); cmd(CMD_TEST_WRITE); reload(); NOTEST();
    CK(cmd(CMD_PREFLIGHT) == R_UNEXPECTED); arm(1, 0); CK(cmd(CMD_TEST_WRITE) == R_DENIED);
    CK(cmd(CMD_READ00) == R_UNEXPECTED && g_st.rdValid); arm(1, 0); CK(cmd(CMD_RESTORE) == R_OK && writes == 2 && wiper == 0x80);
    CK(cmd(CMD_READ00) == R_OK && g_st.finalOk && g_st.state == ST_FAULT);   /* no 0x0040 pass in this load */
    reload(); cmd(CMD_PREFLIGHT); arm(1, 1); CK(cmd(CMD_TEST_WRITE) == R_DENIED); cmd(CMD_READ00); arm(1, 1); CK(cmd(CMD_RESTORE) == R_DENIED && writes == 2);
    /* power lost after the test write: wiper is 0080 again, no restore write */
    fresh(0x80); cmd(CMD_PREFLIGHT); arm(0, 0); cmd(CMD_TEST_WRITE); wiper = 0x80; reload(); cmd(CMD_READ00); arm(1, 0); CK(cmd(CMD_RESTORE) == R_DENIED && writes == 1);

    /* old and unknown commands */
    fresh(0x80); CK(cmd(0x1234) == R_UNKNOWN_CMD && reads == 0 && writes == 0);

    CK(badBus == 0);
    printf("checks=%d fails=%d\n", checks, fails);
    return fails != 0;
}
