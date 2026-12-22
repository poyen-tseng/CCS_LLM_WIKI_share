#ifndef I2C_HW_H
#define I2C_HW_H

#include "F28x_Project.h"

//
// SYSCLK 100 MHz / (IPSC + 1) = 10 MHz module clock.
// SCL low = (I2CCLKL + 5) / 10 MHz = 5 us, SCL high = (I2CCLKH + 5) / 10 MHz
// = 5 us, so SCL is 100 kHz or slightly lower (bus rise time adds to it).
//
#define I2C_IPSC            9U
#define I2C_CLKL            45U
#define I2C_CLKH            45U
#define SYSCLK_PER_MS       100000UL
#define XFER_TIMEOUT_MS     5U

//
// g_st.phase
//
#define PH_IDLE_CHECK       1U
#define PH_WRITE            2U
#define PH_READ_POINTER     3U          // S 5C A 0C A (or 4C)
#define PH_READ_DATA        4U          // Sr 5D A hi A lo NA P
#define PH_DONE             5U

void I2cHw_init(void);

#endif
