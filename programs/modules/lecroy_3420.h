#ifndef LECROY_3420
#define LECROY_3420

#include <stdio.h>
#include "crate_lib.h"

/*
 * LeCroy Model 3420 16-Channel Constant Fraction Discriminator (CFD)
 * Reference: LeCroy Model 3420 Operator's Manual (datasheet/3420.pdf)
 *
 * Specifications:
 *   - 16 independent CFD channels (A=0..15) in a single-width CAMAC module
 *   - Individual 8-bit threshold DAC per channel: 0 to -1.4 V (5.5 mV/step; recommended >= 20 mV)
 *   - Common 16-bit channel mask register (bit i = 1 masks channel i; 0 unmasks)
 *   - Common Dead Time (W1-W4) & Output Width (W5-W8): 25 ns (0x0) to 250 ns (0xF), ~16 ns/step
 *     Note: Dead Time MUST be >= Output Width for proper operation.
 *   - Common 8-bit Time-to-Charge (TQC) current DAC: 0 to 10 mA (40 uA/step)
 *   - Caution: Registers power up with random values; program all registers after power-on.
 *
 * CAMAC Function Codes (all valid F, N, A generate Q=1 and X=1):
 *   F(0)  A(0..15) : Read channel Threshold on R1-R8
 *   F(1)  A(0)     : Read Mask register on R1-R16
 *   F(1)  A(1)     : Read Dead Time (R1-R4) and Output Width (R5-R8)
 *   F(1)  A(2)     : Read Time-to-Charge (TQC) register on R1-R8
 *   F(16) A(0..15) : Write channel Threshold on W1-W8
 *   F(17) A(0)     : Write Mask register on W1-W16
 *   F(17) A(1)     : Write Dead Time (W1-W4) and Output Width (W5-W8)
 *   F(17) A(2)     : Write Time-to-Charge (TQC) register on W1-W8
 *   F(25) A(0)     : Trigger internal Test pulse (> 800 mV, ~125 ns)
 *   Z              : Clears Mask register at S2 time
 */

#define CFD_3420_CHANNELS       16
#define CFD_3420_THRESH_STEP_MV 5.5     /* 5.5 mV per DAC step (8-bit, 0..255)   */
#define CFD_3420_THRESH_MIN_MV  20.0    /* Minimum recommended magnitude (20 mV) */
#define CFD_3420_TIME_MIN_NS    25      /* Code 0x0 = 25 ns                      */
#define CFD_3420_TIME_MAX_NS    250     /* Code 0xF = 250 ns                     */
#define CFD_3420_TIME_STEP_NS   15      /* Nominal step across 0..15 (16 ns spec)*/
#define CFD_3420_TQC_STEP_MA    0.04    /* 40 uA (0.04 mA) per DAC step          */

#define CFD_3420_DEADTIME_MASK  0x0F    /* R1-R4 / W1-W4                         */
#define CFD_3420_WIDTH_MASK     0xF0    /* R5-R8 / W5-W8                         */
#define CFD_3420_WIDTH_SHIFT    4

/* Threshold registers: F(0) A(0..15) & F(16) A(0..15) */
short  L3420ReadThreshold(short CID, short card, short channel);
short  L3420WriteThreshold(short CID, short card, short channel, unsigned char dac_val);
double L3420ReadThresholdMv(short CID, short card, short channel);
short  L3420SetThresholdMv(short CID, short card, short channel, double mv);
short  L3420SetAllThresholdsMv(short CID, short card, double mv);

/* Channel Mask register: F(1) A(0) & F(17) A(0) */
int    L3420ReadMask(short CID, short card);
short  L3420WriteMask(short CID, short card, unsigned short mask);
short  L3420MaskChannel(short CID, short card, short channel, short masked);

/* Dead Time & Output Width register: F(1) A(1) & F(17) A(1) */
short  L3420ReadDeadTimeWidth(short CID, short card, unsigned char *dead_time, unsigned char *width);
short  L3420WriteDeadTimeWidth(short CID, short card, unsigned char dead_time, unsigned char width);
short  L3420SetDeadTimeWidthNs(short CID, short card, int dead_time_ns, int width_ns);

/* Time-to-Charge (TQC) register: F(1) A(2) & F(17) A(2) */
short  L3420ReadTQC(short CID, short card);
short  L3420WriteTQC(short CID, short card, unsigned char dac_val);
short  L3420SetTQCMa(short CID, short card, double current_ma);

/* Test & recommended power-up initialization */
short  L3420Test(short CID, short card);
short  L3420InitDefaults(short CID, short card);

#endif
