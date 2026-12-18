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
#include "lecroy_4300B.h"

/*
 * LeCroy Model 4300B FERA 16-Channel ADC driver
 * All CAMAC commands use 16-bit CSSA transfers over crate_lib.
 *
 * Note: After power-on, issue L4300BClear() (or CAMAC Z/C) so the module
 * enters the "ready" state before writing Status Register or Pedestal Memory.
 */

/* F(0) A(0): Read 16-bit Status Register (module must be ready; returns -1 if Q=0 or error) */
int L4300BReadStatus(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 0;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read 4300B Status Register in card %d\n", card);
		return -1;
	}
	if (op.Q == 0){
		printf("Error: 4300B Status Register read rejected (Q=0, module busy) in card %d\n", card);
		return -1;
	}
	return (op.DATA & 0xFFFF);
}

/* F(16) A(0): Write 16-bit Status Register (VSN + command bits; module must be ready) */
short L4300BWriteStatus(short CID, short card, unsigned short status){
	short res;
	CRATE_OP op;
	op.F = 16;
	op.A = 0;
	op.N = card;
	op.DATA = status;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't write 4300B Status Register in card %d\n", card);
		return -1;
	}
	if (op.Q == 0){
		printf("Error: 4300B Status Register write rejected (Q=0, module busy) in card %d\n", card);
		return -1;
	}
	return 0;
}

/* Enable CAMAC LAM by setting CLE (W15) in the Status Register */
short L4300BEnableLAM(short CID, short card){
	int status = L4300BReadStatus(CID, card);
	if (status < 0){
		return -1;
	}
	if (L4300BWriteStatus(CID, card, (unsigned short)(status | FERA_CLE)) < 0){
		return -1;
	}
	printf("4300B LAM enabled (CLE=1) in card %d\n", card);
	return 0;
}

/* Disable CAMAC LAM by clearing CLE (W15) in the Status Register */
short L4300BDisableLAM(short CID, short card){
	int status = L4300BReadStatus(CID, card);
	if (status < 0){
		return -1;
	}
	if (L4300BWriteStatus(CID, card, (unsigned short)(status & ~FERA_CLE)) < 0){
		return -1;
	}
	printf("4300B LAM disabled (CLE=0) in card %d\n", card);
	return 0;
}

/* F(8) A(0): Test LAM. Returns op.Q (1 if LAM present, 0 otherwise), or -1 on error */
short L4300BTestLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 8;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't test 4300B LAM in card %d\n", card);
		return -1;
	}
	return op.Q;
}

/* F(10) A(0): Test and Clear LAM. Returns op.Q before clear (1 if LAM was set), or -1 on error */
short L4300BClearLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 10;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't clear 4300B LAM in card %d\n", card);
		return -1;
	}
	return op.Q;
}

/* F(9) A(0): Clear module, ADC data memory, and LAM (returns module to ready state) */
short L4300BClear(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 9;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't clear 4300B in card %d\n", card);
		return -1;
	}
	return 0;
}

/*
 * F(25) A(0): Execute internal Test Function (requires ready state, Q=1).
 * Opens an internal 550 ns gate, enables pedestal injection, applies charge
 * proportional to front-panel TRV voltage (0..+10.24 V -> 0..512 pC),
 * and starts conversion.
 */
short L4300BTest(short CID, short card){
	short res;
	CRATE_OP op;
	op.F = 25;
	op.A = 0;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't execute 4300B test in card %d\n", card);
		return -1;
	}
	if (op.Q == 0){
		printf("Error: 4300B test rejected (Q=0, module busy) in card %d\n", card);
		return -1;
	}
	return 0;
}

/* F(1) A(0..15): Read 8-bit pedestal memory value for channel (0..15); requires ready state */
short L4300BReadPedestal(short CID, short card, short channel){
	short res;
	CRATE_OP op;
	if (channel < 0 || channel >= FERA_CHANNELS){
		printf("Error: Invalid 4300B channel %d (expected 0..15)\n", channel);
		return -1;
	}
	op.F = 1;
	op.A = channel;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read pedestal ch %d in card %d\n", channel, card);
		return -1;
	}
	if (op.Q == 0){
		printf("Error: 4300B pedestal read rejected (Q=0, module busy) in card %d\n", card);
		return -1;
	}
	return (short)(op.DATA & 0xFF);
}

/* F(17) A(0..15): Write 8-bit pedestal memory value (0..255) for channel (0..15); requires ready state */
short L4300BWritePedestal(short CID, short card, short channel, unsigned char pedestal){
	short res;
	CRATE_OP op;
	if (channel < 0 || channel >= FERA_CHANNELS){
		printf("Error: Invalid 4300B channel %d (expected 0..15)\n", channel);
		return -1;
	}
	op.F = 17;
	op.A = channel;
	op.N = card;
	op.DATA = pedestal;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't write pedestal ch %d in card %d\n", channel, card);
		return -1;
	}
	if (op.Q == 0){
		printf("Error: 4300B pedestal write rejected (Q=0, module busy) in card %d\n", card);
		return -1;
	}
	return 0;
}

/* Convenience helper: load all 16 channel pedestals (0..15) */
short L4300BWriteAllPedestals(short CID, short card, const unsigned char pedestals[FERA_CHANNELS]){
	short ch;
	for (ch=0; ch<FERA_CHANNELS; ch++){
		if (L4300BWritePedestal(CID, card, ch, pedestals[ch]) < 0){
			return -1;
		}
	}
	return 0;
}

/*
 * F(2) A(channel): Random-access CAMAC readout of one ADC channel (CSR=0).
 * Returns 11-bit ADC count (0..2047; overflow=2047), or -1 if Q=0 or error.
 */
int L4300BReadChannel(short CID, short card, short channel){
	short res;
	CRATE_OP op;
	if (channel < 0 || channel >= FERA_CHANNELS){
		printf("Error: Invalid 4300B channel %d (expected 0..15)\n", channel);
		return -1;
	}
	op.F = 2;
	op.A = channel;
	op.N = card;
	op.DATA = 0;
	res = CSSA(CID, &op);
	if (res < 0){
		printf("Error: Couldn't read 4300B channel %d in card %d\n", channel, card);
		return -1;
	}
	if (op.Q == 0){
		return -1;
	}
	return (op.DATA & FERA_DATA_MASK);
}

/*
 * Random-access readout of all 16 ADC channels (CSR=0).
 * Stores 11-bit ADC values into data[0..15]. Returns 0 on success, -1 on error.
 */
int L4300BReadAllChannels(short CID, short card, unsigned short data[FERA_CHANNELS]){
	short ch;
	int val;
	for (ch=0; ch<FERA_CHANNELS; ch++){
		val = L4300BReadChannel(CID, card, ch);
		if (val < 0){
			return -1;
		}
		data[ch] = (unsigned short)val;
	}
	return 0;
}

/*
 * F(2) A(0) Q-stop sequential CAMAC readout (requires CSR=1 in Status Register).
 * Reads consecutive 16-bit words until Q=0 or max_words is reached:
 *   - CCE=0: reads 16 data words (channels 0..15, bits R1-R11)
 *   - CCE=1: reads 1 Header Word (R16=1, WC on R12-R15, VSN on R1-R8)
 *            followed by 1..16 data words (SA on R12-R15, DATA on R1-R11)
 * Returns the number of words read (0 if no valid data / Q=0), or -1 on error.
 */
int L4300BReadSequential(short CID, short card, unsigned short *buffer, int max_words){
	short res;
	int count = 0;
	CRATE_OP op;

	if (buffer == NULL || max_words <= 0){
		printf("Error: Invalid buffer for 4300B sequential readout\n");
		return -1;
	}

	while (count < max_words){
		op.F = 2;
		op.A = 0; /* Subaddress A is not decoded in sequential mode (CSR=1) */
		op.N = card;
		op.DATA = 0;
		res = CSSA(CID, &op);
		if (res < 0){
			printf("Error: 4300B sequential read failed in card %d\n", card);
			return -1;
		}
		if (op.Q == 0){
			break; /* Q-stop: end of valid data */
		}
		buffer[count++] = (unsigned short)(op.DATA & 0xFFFF);
	}
	return count;
}

/*
 * Decode a compressed sequential readout packet (Table 1.1.b, CSR=1 & CCE=1).
 * Populates *vsn (if non-NULL), channels[0..15], and valid[0..15] (1 if present).
 * Returns the number of decoded channels, or -1 if header is missing/invalid.
 */
int L4300BDecodeCompressed(const unsigned short *raw, int nwords,
                           unsigned short *vsn,
                           unsigned short channels[FERA_CHANNELS],
                           unsigned char valid[FERA_CHANNELS]){
	int i, wc, decoded = 0;
	unsigned short sa;

	if (raw == NULL || nwords < 1){
		return -1;
	}
	if ((raw[0] & FERA_HEADER_BIT) == 0){
		printf("Error: Expected 4300B compressed Header Word (R16=1), got 0x%04X\n", raw[0]);
		return -1;
	}

	for (i=0; i<FERA_CHANNELS; i++){
		channels[i] = 0;
		valid[i] = 0;
	}

	if (vsn != NULL){
		*vsn = raw[0] & FERA_VSN_MASK;
	}
	wc = (raw[0] & FERA_WC_MASK) >> FERA_WC_SHIFT;
	if (wc == 0){
		wc = FERA_CHANNELS; /* WC=0 indicates 16 data words per Table 1.1.b */
	}

	for (i=1; i<nwords && decoded<wc; i++){
		if (raw[i] & FERA_HEADER_BIT){
			break; /* Unexpected next header */
		}
		sa = (raw[i] & FERA_SA_MASK) >> FERA_SA_SHIFT;
		if (sa < FERA_CHANNELS){
			channels[sa] = raw[i] & FERA_DATA_MASK;
			valid[sa] = 1;
			decoded++;
		}
	}
	return decoded;
}
