#ifdef WIN32

#include <stdio.h>

#else
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <dirent.h>
#include <signal.h>
#include <unistd.h>
#include <ctype.h>
#include <netdb.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/ioctl.h>
#include <math.h>

#endif
#include "crate_lib.h"
#include "lecroy_3420.h"

/*
 * LeCroy Model 3420 16-Channel Constant Fraction Discriminator (CFD) driver
 * Uses 16-bit CSSA transfers over crate_lib.
 */

/* Helper: convert nanoseconds (25..250 ns) to 4-bit register code (0..15) */
static unsigned char L3420NsToCode(int time_ns){
	int code;
	if (time_ns <= CFD_3420_TIME_MIN_NS){
		return 0;
	}
	if (time_ns >= CFD_3420_TIME_MAX_NS){
		return 15;
	}
	code = (time_ns - CFD_3420_TIME_MIN_NS + (CFD_3420_TIME_STEP_NS / 2)) / CFD_3420_TIME_STEP_NS;
	if (code < 0) code = 0;
	if (code > 15) code = 15;
	return (unsigned char)code;
}

/* F(0) A(0..15): Read raw 8-bit Threshold DAC value (0..255) for channel (0..15) */
short L3420ReadThreshold(short CID, short card, short channel){
	short res;
	CRATE_OP op;
	if (channel < 0 || channel >= CFD_3420_CHANNELS){
		printf("Error: Invalid 3420 channel %d (expected 0..15)\n", channel);
		return -1;
	}
	op.F = 0;
	op.A = channel;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read 3420 threshold ch %d in card %d\n", channel, card);
		return -1;
	}
	return (short)(op.DATA & 0xFF);
}

/* F(16) A(0..15): Write raw 8-bit Threshold DAC value (0..255) for channel (0..15) */
short L3420WriteThreshold(short CID, short card, short channel, unsigned char dac_val){
	short res;
	CRATE_OP op;
	if (channel < 0 || channel >= CFD_3420_CHANNELS){
		printf("Error: Invalid 3420 channel %d (expected 0..15)\n", channel);
		return -1;
	}
	op.F = 16;
	op.A = channel;
	op.N = card;
	op.DATA = dac_val;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't write 3420 threshold ch %d in card %d\n", channel, card);
		return -1;
	}
	return 0;
}

/* Read channel threshold magnitude in mV (5.5 mV/step; returns -1.0 on error) */
double L3420ReadThresholdMv(short CID, short card, short channel){
	short dac = L3420ReadThreshold(CID, card, channel);
	if (dac < 0){
		return -1.0;
	}
	return (double)dac * CFD_3420_THRESH_STEP_MV;
}

/*
 * Set channel threshold in mV (accepts positive magnitude or negative voltage;
 * e.g. 40.0 or -40.0 both set ~-40 mV). Range is 0 to 1402.5 mV (5.5 mV steps).
 * Warns if magnitude < 20 mV (outputs may oscillate per manual).
 */
short L3420SetThresholdMv(short CID, short card, short channel, double mv){
	double mag = fabs(mv);
	int dac;

	if (mag < CFD_3420_THRESH_MIN_MV){
		printf("Warning: 3420 ch %d threshold %.1f mV is below 20 mV (risk of oscillation)\n",
		       channel, mag);
	}
	dac = (int)floor((mag / CFD_3420_THRESH_STEP_MV) + 0.5);
	if (dac < 0) dac = 0;
	if (dac > 255){
		printf("Warning: 3420 ch %d threshold %.1f mV clamped to max (255 = %.1f mV)\n",
		       channel, mag, 255.0 * CFD_3420_THRESH_STEP_MV);
		dac = 255;
	}
	return L3420WriteThreshold(CID, card, channel, (unsigned char)dac);
}

/* Convenience helper: set the same threshold (in mV) on all 16 channels */
short L3420SetAllThresholdsMv(short CID, short card, double mv){
	short ch;
	for (ch=0; ch<CFD_3420_CHANNELS; ch++){
		if (L3420SetThresholdMv(CID, card, ch, mv) < 0){
			return -1;
		}
	}
	return 0;
}

/* F(1) A(0): Read 16-bit Mask register (R1-R16; bit i = 1 masked, 0 unmasked) */
int L3420ReadMask(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 1;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read 3420 Mask register in card %d\n", card);
		return -1;
	}
	return (op.DATA & 0xFFFF);
}

/* F(17) A(0): Write 16-bit Mask register (W1-W16; bit i = 1 masks channel i, 0 unmasks) */
short L3420WriteMask(short CID, short card, unsigned short mask){
	short res;
	CRATE_OP op;
	op.F = 17;
	op.A = 0;
	op.N = card;
	op.DATA = mask;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't write 3420 Mask register in card %d\n", card);
		return -1;
	}
	return 0;
}

/* Read-modify-write single channel mask bit (masked=1 masks channel; masked=0 unmasks) */
short L3420MaskChannel(short CID, short card, short channel, short masked){
	int current_mask;
	unsigned short new_mask;

	if (channel < 0 || channel >= CFD_3420_CHANNELS){
		printf("Error: Invalid 3420 channel %d (expected 0..15)\n", channel);
		return -1;
	}
	current_mask = L3420ReadMask(CID, card);
	if (current_mask < 0){
		return -1;
	}
	if (masked){
		new_mask = (unsigned short)(current_mask | (1U << channel));
	} else {
		new_mask = (unsigned short)(current_mask & ~(1U << channel));
	}
	return L3420WriteMask(CID, card, new_mask);
}

/*
 * F(1) A(1): Read Dead Time (R1-R4) and Output Width (R5-R8) register.
 * Optionally stores 4-bit codes (0..15) in *dead_time and *width.
 * Returns raw 8-bit register value (0..255), or -1 on error.
 */
short L3420ReadDeadTimeWidth(short CID, short card, unsigned char *dead_time, unsigned char *width){
	short res;
	unsigned char reg;
	CRATE_OP op;
	op.F = 1;
	op.A = 1;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read 3420 Dead Time/Width in card %d\n", card);
		return -1;
	}
	reg = (unsigned char)(op.DATA & 0xFF);
	if (dead_time != NULL){
		*dead_time = reg & CFD_3420_DEADTIME_MASK;
	}
	if (width != NULL){
		*width = (reg & CFD_3420_WIDTH_MASK) >> CFD_3420_WIDTH_SHIFT;
	}
	return (short)reg;
}

/*
 * F(17) A(1): Write Dead Time (W1-W4, 0..15) and Output Width (W5-W8, 0..15).
 * Code 0 = 25 ns, Code 15 = 250 ns (~16 ns steps).
 * Per the 3420 manual, Dead Time MUST be >= Output Width for proper operation.
 */
short L3420WriteDeadTimeWidth(short CID, short card, unsigned char dead_time, unsigned char width){
	short res;
	CRATE_OP op;
	if (dead_time > 15 || width > 15){
		printf("Error: Invalid 3420 dead_time (%u) or width (%u) code (expected 0..15)\n",
		       dead_time, width);
		return -1;
	}
	if (dead_time < width){
		printf("Warning: 3420 Dead Time code (%u) < Output Width code (%u); manual requires Dead Time >= Width\n",
		       dead_time, width);
	}
	op.F = 17;
	op.A = 1;
	op.N = card;
	op.DATA = (dead_time & CFD_3420_DEADTIME_MASK) | ((width & 0x0F) << CFD_3420_WIDTH_SHIFT);
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't write 3420 Dead Time/Width in card %d\n", card);
		return -1;
	}
	return 0;
}

/* Convenience helper: set Dead Time and Output Width in nanoseconds (25..250 ns) */
short L3420SetDeadTimeWidthNs(short CID, short card, int dead_time_ns, int width_ns){
	unsigned char dt_code = L3420NsToCode(dead_time_ns);
	unsigned char w_code  = L3420NsToCode(width_ns);
	return L3420WriteDeadTimeWidth(CID, card, dt_code, w_code);
}

/* F(1) A(2): Read 8-bit Time-to-Charge (TQC) current register (0..255; 40 uA/step) */
short L3420ReadTQC(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 1;
	op.A = 2;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read 3420 TQC register in card %d\n", card);
		return -1;
	}
	return (short)(op.DATA & 0xFF);
}

/* F(17) A(2): Write 8-bit Time-to-Charge (TQC) current register (0..255; 40 uA/step) */
short L3420WriteTQC(short CID, short card, unsigned char dac_val){
	short res;
	CRATE_OP op;
	op.F = 17;
	op.A = 2;
	op.N = card;
	op.DATA = dac_val;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't write 3420 TQC register in card %d\n", card);
		return -1;
	}
	return 0;
}

/* Convenience helper: set TQC output current in mA (0.0 to 10.0 mA in 40 uA steps) */
short L3420SetTQCMa(short CID, short card, double current_ma){
	int dac;
	if (current_ma < 0.0) current_ma = 0.0;
	dac = (int)floor((current_ma / CFD_3420_TQC_STEP_MA) + 0.5);
	if (dac > 255) dac = 255;
	return L3420WriteTQC(CID, card, (unsigned char)dac);
}

/* F(25) A(0): Trigger internal Test pulse (> 800 mV, ~125 ns) on all unmasked channels */
short L3420Test(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 25;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't trigger 3420 test pulse in card %d\n", card);
		return -1;
	}
	return 0;
}

/*
 * Initialize all 3420 registers to the safe power-up test defaults recommended
 * in the Operator's Manual (p. 13):
 *   - All 16 thresholds = 40 mV
 *   - Mask = 0x0000 (all channels unmasked)
 *   - Dead Time = 250 ns (0xF), Output Width = 250 ns (0xF)
 *   - TQC current = 10 mA (250 * 40 uA)
 */
short L3420InitDefaults(short CID, short card){
	if (L3420SetAllThresholdsMv(CID, card, 40.0) < 0) return -1;
	if (L3420WriteMask(CID, card, 0x0000) < 0) return -1;
	if (L3420WriteDeadTimeWidth(CID, card, 15, 15) < 0) return -1;
	if (L3420SetTQCMa(CID, card, 10.0) < 0) return -1;
	printf("3420 initialized to manual defaults in card %d\n", card);
	return 0;
}
