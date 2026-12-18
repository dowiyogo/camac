#ifndef LECROY_8501
#define LECROY_8501

#include <stdio.h>
#include "crate_lib.h"

/*
 * LeCroy Model 8501 Programmable 3-Speed Clock Generator
 * Reference: LeCroy 8501 Technical Information Manual (datasheet/manualsplus_Lecroy_8501.pdf)
 *
 * Supported discrete frequencies (19 values):
 *   Low range  (20 Hz - 2 MHz):  20, 50, 100, 200, 500, 1000, 2000, 5000,
 *                                10000, 20000, 50000, 100000, 200000, 500000,
 *                                1000000, 2000000 Hz
 *   High range (200 Hz - 20 MHz): 200, 500, 1000, 2000, 5000, 10000, 20000,
 *                                 50000, 100000, 200000, 500000, 1000000,
 *                                 2000000, 5000000, 10000000, 20000000 Hz
 */

/* Operating modes selected via F(26) A(0..3) */
#define CLOCK_MODE_1        0   /* Presettable Frequency Shift (f1 -> f2 for N2 -> f3 for N3 -> stop) */
#define CLOCK_MODE_2        1   /* Triggerable Frequency Shift (external triggers; counts f2, f3)     */
#define CLOCK_MODE_3        2   /* Interleaved / Continuous single-frequency clock (f1)               */
#define CLOCK_MODE_4        3   /* Burst mode (external input 2 triggers N2 pulses at f2)             */

/* Frequency ranges selected via F(16) A(2) on W1-W2 */
#define CLOCK_RANGE_HIGH    1   /* W1=1, W2=0: 200 Hz to 20 MHz */
#define CLOCK_RANGE_LOW     2   /* W1=0, W2=1:  20 Hz to  2 MHz */

/* LAM register bits returned by F(0) A(2) on R1-R3 */
#define CLOCK_LAM_STOP      0x01 /* R1: Stop output low-to-high transition (Modes 1, 2, 4) */
#define CLOCK_LAM_F2_OVF    0x02 /* R2: f2 counter overflow (Mode 2)                       */
#define CLOCK_LAM_F3_OVF    0x04 /* R3: f3 counter overflow (Mode 2)                       */

/* Subaddresses for F(10) A(0..2) Clear LAM */
#define CLOCK_LAM_CLR_STOP      0 /* F(10) A(0): Clear Stop Trigger LAM       */
#define CLOCK_LAM_CLR_F2_OVF    1 /* F(10) A(1): Clear f2 Counter Overflow LAM */
#define CLOCK_LAM_CLR_F3_OVF    2 /* F(10) A(2): Clear f3 Counter Overflow LAM */

typedef struct values{
	int freq;   /* Clock frequency in Hz */
	int reg;    /* 4-bit register code (0..15) for F(16) A(3) */
	int mult;   /* Range word for F(16) A(2): CLOCK_RANGE_LOW (2) or CLOCK_RANGE_HIGH (1) */
} camac_clock;

extern camac_clock frequencies[19];

/* Initialization and single-frequency helper (backwards compatible) */
short Linit_clock(char* ip);
double LSetClock(short CID, short card, int frequency);

/* Full LeCroy 8501 CAMAC command set */
int   LReadClockF2Count(short CID, short card);
int   LReadClockF3Count(short CID, short card);
short LReadClockLAMReg(short CID, short card);
short LTestClockLAM(short CID, short card);
short LClearClock(short CID, short card);
short LClearClockLAM(short CID, short card, short source);
short LSetClockF2Count(short CID, short card, unsigned short count);
short LSetClockF3Count(short CID, short card, unsigned short count);
short LSetClockRange(short CID, short card, short range);
short LSetClockFrequencies(short CID, short card, int f1, int f2, int f3);
short LDisableClockLAM(short CID, short card);
short LInitiateClock(short CID, short card);
short LSetClockMode(short CID, short card, short mode);
short LEnableClockLAM(short CID, short card);

#endif
