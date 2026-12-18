#ifndef LECROY_4300B
#define LECROY_4300B

#include <stdio.h>
#include "crate_lib.h"

/*
 * LeCroy Model 4300B CAMAC 16-Channel Fast Encoding & Readout ADC (FERA)
 * Reference: LeCroy 4300B Operator's Manual (datasheet/4300b.pdf)
 *
 * CAMAC Function Codes:
 *   F(0)  A(0)      : Read Status Register (R1-R16; requires ready state)
 *   F(1)  A(0..15)  : Read 8-bit Pedestal Memory for channel 0..15 (R1-R8; requires ready state)
 *   F(2)  A(0..15)  : Read ADC data (random access when CSR=0; Q-stop sequential when CSR=1)
 *   F(8)  A(0)      : Test LAM (Q=1 if LAM present)
 *   F(9)  A(0)      : Clear module, data memory, and LAM (returns to ready state)
 *   F(10) A(0)      : Test and Clear LAM (Q=1 if LAM was present)
 *   F(16) A(0)      : Write Status Register (W1-W16; requires ready state)
 *   F(17) A(0..15)  : Write 8-bit Pedestal Memory for channel 0..15 (W1-W8; requires ready state)
 *   F(25) A(0)      : Test function (550 ns gate injecting charge proportional to TRV input)
 */

#define FERA_CHANNELS       16

/* Status Register bit masks (Table 1.1.a: loaded via F(16) A(0), read via F(0) A(0)) */
#define FERA_VSN_MASK       0x00FF  /* W1-W8  : Virtual Station Number (0..255)                 */
#define FERA_EPS            0x0100  /* W9     : ECL port Pedestal Subtraction                   */
#define FERA_ECE            0x0200  /* W10    : ECL port Data Compression Enable                */
#define FERA_EEN            0x0400  /* W11    : ECL port Enable (0=CAMAC only, 1=ECL then CAMAC)*/
#define FERA_CPS            0x0800  /* W12    : CAMAC Pedestal Subtraction                      */
#define FERA_CCE            0x1000  /* W13    : CAMAC Data Compression Enable (sequential only) */
#define FERA_CSR            0x2000  /* W14    : CAMAC Sequential Readout (0=random, 1=seq)      */
#define FERA_CLE            0x4000  /* W15    : CAMAC LAM Enable                                */
#define FERA_OFS            0x8000  /* W16    : Overflow Suppress (with ECE=1 / CCE=1)          */

/* Compressed readout word fields (Table 1.1.b) */
#define FERA_HEADER_BIT     0x8000  /* R16=1 identifies Header Word                             */
#define FERA_WC_MASK        0x7800  /* R12-R15 in Header Word: Word Count (0 means 16 words)    */
#define FERA_WC_SHIFT       11
#define FERA_SA_MASK        0x7800  /* R12-R15 in Data Word: Channel Subaddress (0..15)         */
#define FERA_SA_SHIFT       11
#define FERA_DATA_MASK      0x07FF  /* R1-R11: 11-bit ADC data (overflow = 2047)                */
#define FERA_OVERFLOW       2047

/* Status Register & LAM control */
int   L4300BReadStatus(short CID, short card);
short L4300BWriteStatus(short CID, short card, unsigned short status);
short L4300BEnableLAM(short CID, short card);
short L4300BDisableLAM(short CID, short card);
short L4300BTestLAM(short CID, short card);
short L4300BClearLAM(short CID, short card);
short L4300BClear(short CID, short card);
short L4300BTest(short CID, short card);

/* Pedestal Memory (8-bit, 16 channels) */
short L4300BReadPedestal(short CID, short card, short channel);
short L4300BWritePedestal(short CID, short card, short channel, unsigned char pedestal);
short L4300BWriteAllPedestals(short CID, short card, const unsigned char pedestals[FERA_CHANNELS]);

/* ADC Data Readout (Random Access & Sequential) */
int   L4300BReadChannel(short CID, short card, short channel);
int   L4300BReadAllChannels(short CID, short card, unsigned short data[FERA_CHANNELS]);
int   L4300BReadSequential(short CID, short card, unsigned short *buffer, int max_words);
int   L4300BDecodeCompressed(const unsigned short *raw, int nwords,
                             unsigned short *vsn,
                             unsigned short channels[FERA_CHANNELS],
                             unsigned char valid[FERA_CHANNELS]);

#endif
