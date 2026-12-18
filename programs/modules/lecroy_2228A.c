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
#include "lecroy_2228A.h"

/*
 * LeCroy Model 2228A Octal Time-to-Digital Converter (TDC) driver
 * Uses 16-bit CSSA transfers over crate_lib (data is on R1-R11, overflow on R12).
 */

/*
 * F(0) A(0..7): Non-destructive read of a single TDC channel (0..7).
 * Returns raw 12-bit word (bits 0..10 = time counts, bit 11 = overflow),
 * or -1 on communication error.
 */
int L2228ARead(short CID, short card, short channel){
	short res;
	CRATE_OP op;
	if (channel < 0 || channel >= TDC_2228A_CHANNELS){
		printf("Error: Invalid 2228A channel %d (expected 0..7)\n", channel);
		return -1;
	}
	op.F = 0;
	op.A = channel;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read 2228A channel %d in card %d\n", channel, card);
		return -1;
	}
	return (op.DATA & (TDC_2228A_DATA_MASK | TDC_2228A_OVF_MASK));
}

/*
 * F(2) A(0..7): Read a single TDC channel (0..7) and clear module + LAM when A=7.
 * Note: Per the 2228A manual, F(2) clears the module ONLY when subaddress A(7) is read.
 * Returns raw 12-bit word (R1-R12), or -1 on error.
 */
int L2228AReadClear(short CID, short card, short channel){
	short res;
	CRATE_OP op;
	if (channel < 0 || channel >= TDC_2228A_CHANNELS){
		printf("Error: Invalid 2228A channel %d (expected 0..7)\n", channel);
		return -1;
	}
	op.F = 2;
	op.A = channel;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read/clear 2228A channel %d in card %d\n", channel, card);
		return -1;
	}
	return (op.DATA & (TDC_2228A_DATA_MASK | TDC_2228A_OVF_MASK));
}

/*
 * Read all 8 TDC channels (A=0..7) using F(2).
 * Automatically clears all registers and LAM on the final A(7) read.
 * Stores raw 12-bit words (R1-R12) into data[0..7]. Returns 0 on success, -1 on error.
 */
short L2228AReadAll(short CID, short card, unsigned int data[TDC_2228A_CHANNELS]){
	short ch;
	int val;
	for (ch=0; ch<TDC_2228A_CHANNELS; ch++){
		val = L2228AReadClear(CID, card, ch);
		if (val < 0){
			return -1;
		}
		data[ch] = (unsigned int)val;
	}
	return 0;
}

/*
 * Read all 8 TDC channels (A=0..7) using F(0) without clearing the module.
 * Stores raw 12-bit words (R1-R12) into data[0..7]. Returns 0 on success, -1 on error.
 */
short L2228AReadAllNoClear(short CID, short card, unsigned int data[TDC_2228A_CHANNELS]){
	short ch;
	int val;
	for (ch=0; ch<TDC_2228A_CHANNELS; ch++){
		val = L2228ARead(CID, card, ch);
		if (val < 0){
			return -1;
		}
		data[ch] = (unsigned int)val;
	}
	return 0;
}

/*
 * Convert a raw 2228A 12-bit word into nanoseconds for a given full-scale range:
 *   TDC_2228A_RANGE_100NS (100) -> 0.05 ns/count (50 ps/count)
 *   TDC_2228A_RANGE_200NS (200) -> 0.10 ns/count (100 ps/count)
 *   TDC_2228A_RANGE_500NS (500) -> 0.25 ns/count (250 ps/count)
 * Returns -1.0 if overflow bit (R12) is set or if range_ns is unsupported.
 */
double L2228ACountsToNs(unsigned int raw_word, int range_ns){
	double ns_per_count;
	if (raw_word & TDC_2228A_OVF_MASK){
		return -1.0; /* Overflow occurred (no Stop within full-scale range) */
	}
	switch (range_ns){
		case TDC_2228A_RANGE_100NS:
			ns_per_count = 0.05;
			break;
		case TDC_2228A_RANGE_200NS:
			ns_per_count = 0.10;
			break;
		case TDC_2228A_RANGE_500NS:
			ns_per_count = 0.25;
			break;
		default:
			printf("Error: Unsupported 2228A range %d ns (use 100, 200, or 500)\n", range_ns);
			return -1.0;
	}
	return (double)(raw_word & TDC_2228A_DATA_MASK) * ns_per_count;
}

/* F(8) A(0): Test LAM. Returns op.Q (1 if LAM is present and enabled, 0 otherwise), or -1 on error */
short L2228ATestLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 8;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't test 2228A LAM in card %d\n", card);
		return -1;
	}
	return op.Q;
}

/* F(9) A(0): Clear all 8 TDC registers and LAM */
short L2228AClear(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 9;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't clear 2228A in card %d\n", card);
		return -1;
	}
	return 0;
}

/* F(10) A(0): Clear LAM without clearing channel registers */
short L2228AClearLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 10;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't clear 2228A LAM in card %d\n", card);
		return -1;
	}
	return 0;
}

/* F(24) A(0): Disable LAM */
short L2228ADisableLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 24;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't disable 2228A LAM in card %d\n", card);
		return -1;
	}
	printf("2228A LAM disabled in card %d\n", card);
	return 0;
}

/*
 * F(25) A(0): Test module.
 * Generates an internal start/stop cycle with spacing ~80% of full scale on all 8 channels.
 * Wait ~100 us (or poll LAM) for digitization to complete before reading channels.
 */
short L2228ATest(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 25;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't execute 2228A test in card %d\n", card);
		return -1;
	}
	return 0;
}

/* F(26) A(0): Enable LAM (remains enabled until Z or F(24); arbitrary state after power-on) */
short L2228AEnableLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 26;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't enable 2228A LAM in card %d\n", card);
		return -1;
	}
	printf("2228A LAM enabled in card %d\n", card);
	return 0;
}
