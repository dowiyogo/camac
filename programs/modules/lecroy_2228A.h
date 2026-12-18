#ifndef LECROY_2228A
#define LECROY_2228A

#include <stdio.h>
#include "crate_lib.h"

/*
 * LeCroy Model 2228A Octal Time-to-Digital Converter (TDC)
 * Reference: LeCroy 2228A/2229 Technical Manual (datasheet/2228A.pdf)
 *
 * Specifications:
 *   - 8 independent channels (A=0..7) with Common Start and individual Stops
 *   - 11-bit time data on R1-R11 (0..2047) + overflow flag on R12 (bit 11)
 *   - Switch-selectable full-scale ranges: 100 ns (50 ps/cnt), 200 ns (100 ps/cnt),
 *     and 500 ns (250 ps/cnt)
 *   - Full-scale digitizing time: ~100 us for 11 bits
 *
 * CAMAC Function Codes:
 *   F(0)  A(0..7) : Read channel register (non-destructive)
 *   F(2)  A(0..7) : Read channel register; clears module and LAM on A(7) only
 *   F(8)  A(0..7) : Test LAM (Q=1 if LAM is present and enabled)
 *   F(9)  A(0..7) : Clear module (all 8 registers) and LAM
 *   F(10) A(0..7) : Clear LAM
 *   F(24) A(0..7) : Disable LAM
 *   F(25) A(0..7) : Test module (internal start/stop ~80% of full scale)
 *   F(26) A(0..7) : Enable LAM (remains enabled until Z or F(24))
 */

#define TDC_2228A_CHANNELS      8
#define TDC_2228A_DATA_MASK     0x07FF  /* R1-R11: 11-bit time conversion value (0..2047) */
#define TDC_2228A_OVF_MASK      0x0800  /* R12: Overflow flag                             */

/* Nominal switch-selectable full-scale ranges (ns) */
#define TDC_2228A_RANGE_100NS   100     /*  50 ps / count */
#define TDC_2228A_RANGE_200NS   200     /* 100 ps / count */
#define TDC_2228A_RANGE_500NS   500     /* 250 ps / count */

/* Readout functions */
int    L2228ARead(short CID, short card, short channel);
int    L2228AReadClear(short CID, short card, short channel);
short  L2228AReadAll(short CID, short card, unsigned int data[TDC_2228A_CHANNELS]);
short  L2228AReadAllNoClear(short CID, short card, unsigned int data[TDC_2228A_CHANNELS]);
double L2228ACountsToNs(unsigned int raw_word, int range_ns);

/* Control, Clear, Test, and LAM functions */
short  L2228ATestLAM(short CID, short card);
short  L2228AClear(short CID, short card);
short  L2228AClearLAM(short CID, short card);
short  L2228ADisableLAM(short CID, short card);
short  L2228ATest(short CID, short card);
short  L2228AEnableLAM(short CID, short card);

#endif
