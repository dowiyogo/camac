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
#define CFD_3420_DELAY_TAPS     5       /* 5 equally spaced taps on 1505-xB SIP  */

/*
 * Physical / PCB hardware metadata (NOT programmable via CAMAC).
 * Changing any of these parameters requires opening the module and modifying
 * resistors, SIP networks, delay line taps, or internal jumpers J1/J2.
 */
typedef struct {
	char model[32];                             /* e.g. "3420/10"                        */
	short channels;                             /* 16 channels                           */
	char analog_input_polarity[16];             /* "negative"                            */
	char input_coupling[16];                    /* "AC"                                  */
	int input_impedance_ohm;                    /* 50 ohm (R13 & R21 installed) or 100   */
	unsigned char r13_r21_installed;            /* 1 = installed (50 ohm), 0 = removed   */
	double nominal_fraction_percent;            /* 33.33 % (f = 1/3 nominal)             */
	int rf1_ohm;                                /* Nominal 100 ohm                       */
	int rf2_ohm;                                /* Nominal 200 ohm                       */
	int rt_ohm;                                 /* Nominal 100 ohm                       */
	unsigned char resistors_verified;           /* 0 = nominal pending verification      */
	char delay_line_model[64];                  /* e.g. "Data Delay Devices 1505-10B"    */
	int available_taps_ns[CFD_3420_DELAY_TAPS]; /* e.g. {2, 4, 6, 8, 10}                 */
	int selected_delay_ns[CFD_3420_CHANNELS];   /* Per-channel tap in ns (initial: 10 ns)*/
	unsigned char delay_optimized;              /* 0 = initial pending experimental opt. */
	char j1_position[16];                       /* "upper" (NIM) or "lower" (TQC)        */
	char charge_output_mode[16];                /* "NIM" or "TQC"                        */
	char j2_position[16];                       /* "rear" (ECL term.) or "front" (ext.)  */
	unsigned char ecl_internal_termination;     /* 1 = J2 rear, 0 = J2 front             */
} L3420PhysicalMetadata;

/*
 * CAMAC-programmable register configuration.
 * Written to the module via F(16) A(0..15) and F(17) A(0..2).
 */
typedef struct {
	short slot_n;                               /* Crate slot N (1..23), 0 = caller arg  */
	double thresholds_mv[CFD_3420_CHANNELS];    /* Per-channel threshold magnitude (mV)  */
	unsigned short mask;                        /* 16-bit mask (1=masked, 0=unmasked)    */
	int dead_time_ns;                           /* 25..250 ns (must be >= output_width)  */
	int output_width_ns;                        /* 25..250 ns                            */
	double tqc_current_ma;                      /* 0.0..10.0 mA (40 uA steps)            */
} L3420CamacConfig;

/* Combined module configuration: read-only PCB metadata + CAMAC registers */
typedef struct {
	L3420PhysicalMetadata physical;
	L3420CamacConfig camac;
} L3420Config;

/* Configuration loading, inspection, and CAMAC initialization */
void   L3420GetDefaultConfig(L3420Config *cfg);
short  L3420LoadConfigFile(const char *filepath, L3420Config *cfg);
short  L3420InitFromConfig(short CID, short card, const L3420Config *cfg);
void   L3420PrintConfig(const L3420Config *cfg);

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
