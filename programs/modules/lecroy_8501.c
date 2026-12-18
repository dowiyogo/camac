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
#include "caen_c111c.h"
#include "lecroy_8501.h"

/*
 * LeCroy Model 8501 Programmable 3-Speed Clock Generator driver
 * All CAMAC commands use 16-bit CSSA transfers over crate_lib.
 */

/* Default 19-entry frequency lookup table (20 Hz to 20 MHz) */
camac_clock frequencies[19] = {
	{      20,  0, CLOCK_RANGE_LOW  },
	{      50,  1, CLOCK_RANGE_LOW  },
	{     100,  2, CLOCK_RANGE_LOW  },
	{     200,  3, CLOCK_RANGE_LOW  },
	{     500,  4, CLOCK_RANGE_LOW  },
	{    1000,  5, CLOCK_RANGE_LOW  },
	{    2000,  6, CLOCK_RANGE_LOW  },
	{    5000,  7, CLOCK_RANGE_LOW  },
	{   10000,  8, CLOCK_RANGE_LOW  },
	{   20000,  9, CLOCK_RANGE_LOW  },
	{   50000, 10, CLOCK_RANGE_LOW  },
	{  100000, 11, CLOCK_RANGE_LOW  },
	{  200000, 12, CLOCK_RANGE_LOW  },
	{  500000, 13, CLOCK_RANGE_LOW  },
	{ 1000000, 14, CLOCK_RANGE_LOW  },
	{ 2000000, 15, CLOCK_RANGE_LOW  },
	{ 5000000, 13, CLOCK_RANGE_HIGH },
	{10000000, 14, CLOCK_RANGE_HIGH },
	{20000000, 15, CLOCK_RANGE_HIGH }
};

/* Helper: map frequency (Hz) to 4-bit code (0..15) within a specific range */
static int LClockFreqToCode(int frequency, short range){
	static const int low_freqs[16] = {
		20, 50, 100, 200, 500, 1000, 2000, 5000,
		10000, 20000, 50000, 100000, 200000, 500000, 1000000, 2000000
	};
	int i;
	int scale = (range == CLOCK_RANGE_HIGH) ? 10 : 1;

	if (range != CLOCK_RANGE_LOW && range != CLOCK_RANGE_HIGH){
		return -1;
	}
	for (i=0; i<16; i++){
		if (low_freqs[i] * scale == frequency){
			return i;
		}
	}
	return -1;
}

/* Initialize CAMAC crate controller connection and default settings (legacy helper) */
short Linit_clock(char* ip){
	return Linit(ip);
}

/*
 * Set a single clock frequency (f1) in Hz and its corresponding range.
 * Preserves backwards compatibility with earlier programs.
 * Returns the clock period in seconds (1.0 / frequency), or -1 on error.
 */
double LSetClock(short CID, short card, int frequency){
	short res;
	CRATE_OP op;
	int i;

	for (i=0; i<19; i++){
		if (frequencies[i].freq == frequency){
			/* F(16) A(2): select frequency range (W1=1,W2=0 High; W1=0,W2=1 Low) */
			res = LSetClockRange(CID, card, (short)frequencies[i].mult);
			if (res < 0){
				return -1;
			}
			/* F(16) A(3): load f1 into W1-W4 (f2 and f3 set to 0) */
			op.F = 16;
			op.N = card;
			op.A = 3;
			op.DATA = frequencies[i].reg & 0x0F;
			res = CSSA(CID, &op);
			if (res < 0){
				printf("Error: Couldn't set CLOCK frequency register\n");
				return -1;
			}
			printf("CAMAC Clock Frequency set to: %d Hz\n", frequency);
			return (1.0 / (double)frequency);
		}
	}
	printf("ERROR: Frequency %d not allowed\n", frequency);
	return -1;
}

/* F(0) A(0): Read 16-bit f2 pulse counter (valid in Mode 2 after sequence completes; Q=1) */
int LReadClockF2Count(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 0;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read f2 count in card %d\n", card);
		return -1;
	}
	if (op.Q == 0){
		printf("Warning: f2 count not ready (Q=0; requires Mode 2 and completed sequence)\n");
		return -1;
	}
	return (op.DATA & 0xFFFF);
}

/* F(0) A(1): Read 16-bit f3 pulse counter (valid in Mode 2 after sequence completes; Q=1) */
int LReadClockF3Count(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 0;
	op.A = 1;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read f3 count in card %d\n", card);
		return -1;
	}
	if (op.Q == 0){
		printf("Warning: f3 count not ready (Q=0; requires Mode 2 and completed sequence)\n");
		return -1;
	}
	return (op.DATA & 0xFFFF);
}

/*
 * F(0) A(2): Read 3-bit LAM register on R1-R3 (returns Q=0 if Mode 3 is enabled).
 *   bit 0 (CLOCK_LAM_STOP):   Stop output low-to-high transition (Modes 1, 2, 4)
 *   bit 1 (CLOCK_LAM_F2_OVF): f2 counter overflow (Mode 2)
 *   bit 2 (CLOCK_LAM_F3_OVF): f3 counter overflow (Mode 2)
 */
short LReadClockLAMReg(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 0;
	op.A = 2;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read LAM register in card %d\n", card);
		return -1;
	}
	if (op.Q == 0){
		printf("Warning: LAM register unavailable (Q=0; Mode 3 enabled)\n");
		return -1;
	}
	return (short)(op.DATA & 0x07);
}

/* F(8) A(0): Test LAM. Returns op.Q (1 if LAM is set, 0 otherwise), or -1 on error */
short LTestClockLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 8;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't test LAM in card %d\n", card);
		return -1;
	}
	return op.Q;
}

/* F(9) A(0): Clear unit, clear LAM register, and place 8501 into Mode 3 (continuous clock) */
short LClearClock(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 9;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't clear clock in card %d\n", card);
		return -1;
	}
	printf("Clock cleared (Mode 3 active) in card %d\n", card);
	return 0;
}

/*
 * F(10) A(source): Clear individual LAM source:
 *   source = 0 (CLOCK_LAM_CLR_STOP):   Clear Stop Trigger LAM
 *   source = 1 (CLOCK_LAM_CLR_F2_OVF): Clear f2 Counter Overflow LAM
 *   source = 2 (CLOCK_LAM_CLR_F3_OVF): Clear f3 Counter Overflow LAM
 */
short LClearClockLAM(short CID, short card, short source){
	short res;
	CRATE_OP op;
	if (source < 0 || source > 2){
		printf("Error: Invalid LAM clear subaddress %d (expected 0..2)\n", source);
		return -1;
	}
	op.F = 10;
	op.A = source;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't clear LAM source %d in card %d\n", source, card);
		return -1;
	}
	return 0;
}

/* F(16) A(0): Set 16-bit pulse count at f2 (Mode 1) or burst pulse count (Mode 4) */
short LSetClockF2Count(short CID, short card, unsigned short count){
	short res;
	CRATE_OP op;
	op.F = 16;
	op.A = 0;
	op.N = card;
	op.DATA = count;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't set f2 count in card %d\n", card);
		return -1;
	}
	return 0;
}

/* F(16) A(1): Set 16-bit pulse count at f3 (Mode 1) */
short LSetClockF3Count(short CID, short card, unsigned short count){
	short res;
	CRATE_OP op;
	op.F = 16;
	op.A = 1;
	op.N = card;
	op.DATA = count;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't set f3 count in card %d\n", card);
		return -1;
	}
	return 0;
}

/*
 * F(16) A(2): Set frequency range on W1-W2:
 *   CLOCK_RANGE_HIGH (1): W1=1, W2=0 -> 200 Hz to 20 MHz
 *   CLOCK_RANGE_LOW  (2): W1=0, W2=1 ->  20 Hz to  2 MHz
 */
short LSetClockRange(short CID, short card, short range){
	short res;
	CRATE_OP op;
	if (range != CLOCK_RANGE_HIGH && range != CLOCK_RANGE_LOW){
		printf("Error: Invalid clock range %d (use CLOCK_RANGE_HIGH=1 or CLOCK_RANGE_LOW=2)\n", range);
		return -1;
	}
	op.F = 16;
	op.A = 2;
	op.N = card;
	op.DATA = range;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't set clock frequency range in card %d\n", card);
		return -1;
	}
	return 0;
}

/*
 * F(16) A(2) + F(16) A(3): Program all three frequencies f1, f2, f3 (in Hz).
 * Per the LeCroy 8501 manual, f1, f2, and f3 must belong to the same range
 * (either all within Low 20 Hz..2 MHz or all within High 200 Hz..20 MHz).
 * W1-W4 determine f1, W5-W8 determine f2, and W9-W12 determine f3.
 */
short LSetClockFrequencies(short CID, short card, int f1, int f2, int f3){
	short res;
	short range;
	int c1, c2, c3;
	CRATE_OP op;

	/* Try Low range first, then High range */
	c1 = LClockFreqToCode(f1, CLOCK_RANGE_LOW);
	c2 = LClockFreqToCode(f2, CLOCK_RANGE_LOW);
	c3 = LClockFreqToCode(f3, CLOCK_RANGE_LOW);
	if (c1 >= 0 && c2 >= 0 && c3 >= 0){
		range = CLOCK_RANGE_LOW;
	} else {
		c1 = LClockFreqToCode(f1, CLOCK_RANGE_HIGH);
		c2 = LClockFreqToCode(f2, CLOCK_RANGE_HIGH);
		c3 = LClockFreqToCode(f3, CLOCK_RANGE_HIGH);
		if (c1 >= 0 && c2 >= 0 && c3 >= 0){
			range = CLOCK_RANGE_HIGH;
		} else {
			printf("Error: Frequencies (%d, %d, %d Hz) are invalid or do not share a common range\n", f1, f2, f3);
			return -1;
		}
	}

	res = LSetClockRange(CID, card, range);
	if (res < 0){
		return -1;
	}

	op.F = 16;
	op.A = 3;
	op.N = card;
	op.DATA = (c1 & 0x0F) | ((c2 & 0x0F) << 4) | ((c3 & 0x0F) << 8);
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't set f1/f2/f3 frequencies in card %d\n", card);
		return -1;
	}
	printf("Clock frequencies set in card %d: f1=%d Hz, f2=%d Hz, f3=%d Hz (%s range)\n",
	       card, f1, f2, f3, (range == CLOCK_RANGE_HIGH) ? "High" : "Low");
	return 0;
}

/* F(24) A(0): Disable LAM */
short LDisableClockLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 24;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't disable LAM in card %d\n", card);
		return -1;
	}
	printf("Clock LAM disabled in card %d\n", card);
	return 0;
}

/*
 * F(25) A(0): Initiate / reset sequence (same effect as front-panel Initiate button):
 *   Mode 1: resets clock to f1, clears LAM, presets f2/f3 counters
 *   Mode 2: resets clock to f1, clears LAM, clears f2/f3 counters
 *   Mode 3: no effect
 *   Mode 4: terminates active burst, presets burst counter, disables clock until input 2
 */
short LInitiateClock(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 25;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't initiate clock sequence in card %d\n", card);
		return -1;
	}
	return 0;
}

/*
 * F(26) A(0..3): Select operating mode:
 *   CLOCK_MODE_1 (0): Presettable Frequency Shift
 *   CLOCK_MODE_2 (1): Triggerable Frequency Shift
 *   CLOCK_MODE_3 (2): Interleaved / Continuous Clock
 *   CLOCK_MODE_4 (3): Burst Mode
 */
short LSetClockMode(short CID, short card, short mode){
	short res;
	CRATE_OP op;
	if (mode < CLOCK_MODE_1 || mode > CLOCK_MODE_4){
		printf("Error: Invalid clock mode %d (expected 0..3)\n", mode);
		return -1;
	}
	op.F = 26;
	op.A = mode;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't set clock mode %d in card %d\n", mode + 1, card);
		return -1;
	}
	printf("Clock Mode %d enabled in card %d\n", mode + 1, card);
	return 0;
}

/* F(26) A(4): Enable LAM */
short LEnableClockLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 26;
	op.A = 4;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't enable LAM in card %d\n", card);
		return -1;
	}
	printf("Clock LAM enabled in card %d\n", card);
	return 0;
}
