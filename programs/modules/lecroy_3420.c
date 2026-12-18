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

/* =========================================================================
 * Persistent JSON configuration helpers (zero external library dependencies)
 * ========================================================================= */

/* Find the value pointer right after `"key" :` within [begin, end) */
static const char *L3420JsonFindKey(const char *begin, const char *end, const char *key){
	char pattern[96];
	const char *p;
	size_t plen;

	if (begin == NULL || end == NULL || begin >= end || key == NULL) return NULL;
	snprintf(pattern, sizeof(pattern), "\"%s\"", key);
	plen = strlen(pattern);

	p = begin;
	while (p < end){
		p = strstr(p, pattern);
		if (p == NULL || p >= end) return NULL;
		p += plen;
		while (p < end && isspace((unsigned char)*p)) p++;
		if (p < end && *p == ':'){
			p++;
			while (p < end && isspace((unsigned char)*p)) p++;
			return p;
		}
	}
	return NULL;
}

/* Locate matching '{' ... '}' object bounds for a named JSON object key */
static int L3420JsonFindObject(const char *begin, const char *end, const char *key,
                               const char **obj_begin, const char **obj_end){
	const char *p = L3420JsonFindKey(begin, end, key);
	int depth = 0;
	int in_str = 0;

	if (p == NULL || p >= end || *p != '{') return -1;
	*obj_begin = p;
	while (p < end){
		if (*p == '"' && (p == *obj_begin || *(p - 1) != '\\')){
			in_str = !in_str;
		} else if (!in_str){
			if (*p == '{') depth++;
			else if (*p == '}'){
				depth--;
				if (depth == 0){
					*obj_end = p + 1;
					return 0;
				}
			}
		}
		p++;
	}
	return -1;
}

static int L3420JsonParseString(const char *begin, const char *end, const char *key,
                                char *out, size_t out_size){
	const char *p = L3420JsonFindKey(begin, end, key);
	size_t i = 0;
	if (p == NULL || p >= end || *p != '"') return -1;
	p++;
	while (p < end && *p != '"' && i + 1 < out_size){
		out[i++] = *p++;
	}
	out[i] = '\0';
	return 0;
}

static int L3420JsonParseBool(const char *begin, const char *end, const char *key,
                              unsigned char *out){
	const char *p = L3420JsonFindKey(begin, end, key);
	if (p == NULL || p >= end) return -1;
	if ((size_t)(end - p) >= 4 && strncmp(p, "true", 4) == 0){
		*out = 1;
		return 0;
	}
	if ((size_t)(end - p) >= 5 && strncmp(p, "false", 5) == 0){
		*out = 0;
		return 0;
	}
	return -1;
}

static int L3420JsonParseInt(const char *begin, const char *end, const char *key, int *out){
	const char *p = L3420JsonFindKey(begin, end, key);
	char *ep = NULL;
	long val;
	if (p == NULL || p >= end) return -1;
	val = strtol(p, &ep, 0);
	if (ep == p) return -1;
	*out = (int)val;
	return 0;
}

static int L3420JsonParseDouble(const char *begin, const char *end, const char *key, double *out){
	const char *p = L3420JsonFindKey(begin, end, key);
	char *ep = NULL;
	double val;
	if (p == NULL || p >= end) return -1;
	val = strtod(p, &ep);
	if (ep == p) return -1;
	*out = val;
	return 0;
}

static int L3420JsonParseMask(const char *begin, const char *end, const char *key,
                              unsigned short *out){
	const char *p = L3420JsonFindKey(begin, end, key);
	char *ep = NULL;
	unsigned long val;
	if (p == NULL || p >= end) return -1;
	if (*p == '"') p++; /* Accept either "0x0000" or numeric 0 */
	val = strtoul(p, &ep, 0);
	if (ep == p) return -1;
	*out = (unsigned short)(val & 0xFFFF);
	return 0;
}

static int L3420JsonParseIntArray(const char *begin, const char *end, const char *key,
                                  int *arr, int expected_len){
	const char *p = L3420JsonFindKey(begin, end, key);
	char *ep = NULL;
	int i;
	if (p == NULL || p >= end || *p != '[') return -1;
	p++;
	for (i=0; i<expected_len; i++){
		while (p < end && (isspace((unsigned char)*p) || *p == ',')) p++;
		if (p >= end || *p == ']') return -1;
		arr[i] = (int)strtol(p, &ep, 0);
		if (ep == p) return -1;
		p = ep;
	}
	return 0;
}

static int L3420JsonParseDoubleArray(const char *begin, const char *end, const char *key,
                                     double *arr, int expected_len){
	const char *p = L3420JsonFindKey(begin, end, key);
	char *ep = NULL;
	int i;
	if (p == NULL || p >= end || *p != '[') return -1;
	p++;
	for (i=0; i<expected_len; i++){
		while (p < end && (isspace((unsigned char)*p) || *p == ',')) p++;
		if (p >= end || *p == ']') return -1;
		arr[i] = strtod(p, &ep);
		if (ep == p) return -1;
		p = ep;
	}
	return 0;
}

/*
 * Populate L3420Config with the documented LeCroy 3420/10 physical metadata
 * and safe manual CAMAC power-up defaults (40 mV, mask 0x0000, 250 ns, 10 mA).
 */
void L3420GetDefaultConfig(L3420Config *cfg){
	int i;
	static const int default_taps[CFD_3420_DELAY_TAPS] = {2, 4, 6, 8, 10};

	if (cfg == NULL) return;
	memset(cfg, 0, sizeof(L3420Config));

	/* Physical / PCB metadata (NOT programmable via CAMAC) */
	strncpy(cfg->physical.model, "3420/10", sizeof(cfg->physical.model) - 1);
	cfg->physical.channels = CFD_3420_CHANNELS;
	strncpy(cfg->physical.analog_input_polarity, "negative", sizeof(cfg->physical.analog_input_polarity) - 1);
	strncpy(cfg->physical.input_coupling, "AC", sizeof(cfg->physical.input_coupling) - 1);
	cfg->physical.input_impedance_ohm = 50;
	cfg->physical.r13_r21_installed = 1;
	cfg->physical.nominal_fraction_percent = 33.33;
	cfg->physical.rf1_ohm = 100;
	cfg->physical.rf2_ohm = 200;
	cfg->physical.rt_ohm = 100;
	cfg->physical.resistors_verified = 0;
	strncpy(cfg->physical.delay_line_model, "Data Delay Devices 1505-10B",
	        sizeof(cfg->physical.delay_line_model) - 1);
	for (i=0; i<CFD_3420_DELAY_TAPS; i++){
		cfg->physical.available_taps_ns[i] = default_taps[i];
	}
	for (i=0; i<CFD_3420_CHANNELS; i++){
		cfg->physical.selected_delay_ns[i] = 10;
	}
	cfg->physical.delay_optimized = 0;
	strncpy(cfg->physical.j1_position, "upper", sizeof(cfg->physical.j1_position) - 1);
	strncpy(cfg->physical.charge_output_mode, "NIM", sizeof(cfg->physical.charge_output_mode) - 1);
	strncpy(cfg->physical.j2_position, "rear", sizeof(cfg->physical.j2_position) - 1);
	cfg->physical.ecl_internal_termination = 1;

	/* CAMAC-programmable defaults (Manual p. 13; slot N=20 in current crate) */
	cfg->camac.slot_n = 20;
	for (i=0; i<CFD_3420_CHANNELS; i++){
		cfg->camac.thresholds_mv[i] = 40.0;
	}
	cfg->camac.mask = 0x0000;
	cfg->camac.dead_time_ns = 250;
	cfg->camac.output_width_ns = 250;
	cfg->camac.tqc_current_ma = 10.0;
}

/* Locate the cfd_3420 / 3420/10 module object inside a consolidated camac_crate.json */
static int L3420FindModuleInCrate(const char *buf, const char *end,
                                  const char **mod_b, const char **mod_e){
	const char *p = L3420JsonFindKey(buf, end, "modules");
	const char *cur;
	int depth = 0, in_str = 0;

	if (p == NULL || p >= end || *p != '[') return -1;
	cur = p + 1;
	while (cur < end){
		while (cur < end && *cur != '{' && *cur != ']') cur++;
		if (cur >= end || *cur == ']') return -1;

		/* Find end of this module object */
		const char *ob = cur;
		const char *oe = NULL;
		depth = 0;
		in_str = 0;
		while (cur < end){
			if (*cur == '"' && (cur == ob || *(cur - 1) != '\\')){
				in_str = !in_str;
			} else if (!in_str){
				if (*cur == '{') depth++;
				else if (*cur == '}'){
					depth--;
					if (depth == 0){
						oe = cur + 1;
						break;
					}
				}
			}
			cur++;
		}
		if (oe == NULL) return -1;

		{
			char id_val[32] = {0};
			char model_val[32] = {0};
			L3420JsonParseString(ob, oe, "id", id_val, sizeof(id_val));
			L3420JsonParseString(ob, oe, "model", model_val, sizeof(model_val));
			if (strcmp(id_val, "cfd_3420") == 0 || strncmp(model_val, "3420", 4) == 0){
				*mod_b = ob;
				*mod_e = oe;
				return 0;
			}
		}
		cur = oe;
	}
	return -1;
}

/* Open config file using explicit path, CAMAC_CONFIG env var, or default relative paths */
static FILE *L3420OpenConfigFile(const char *filepath, const char **used_path){
	FILE *fp;
	const char *env_path;

	if (filepath != NULL && filepath[0] != '\0'){
		*used_path = filepath;
		return fopen(filepath, "rb");
	}
	env_path = getenv("CAMAC_CONFIG");
	if (env_path != NULL && env_path[0] != '\0'){
		fp = fopen(env_path, "rb");
		if (fp != NULL){
			*used_path = env_path;
			return fp;
		}
	}
	fp = fopen("config/camac_crate.json", "rb");
	if (fp != NULL){
		*used_path = "config/camac_crate.json";
		return fp;
	}
	fp = fopen("../config/camac_crate.json", "rb");
	if (fp != NULL){
		*used_path = "../config/camac_crate.json";
		return fp;
	}
	*used_path = "config/camac_crate.json";
	return NULL;
}

/*
 * Load LeCroy 3420/10 configuration from the consolidated config/camac_crate.json
 * (pass filepath == NULL for auto-discovery via CAMAC_CONFIG or default paths).
 * Also supports standalone 3420 JSON files. Returns 0 on success, -1 on error.
 */
short L3420LoadConfigFile(const char *filepath, L3420Config *cfg){
	FILE *fp;
	const char *used_path = NULL;
	long fsize;
	char *buf;
	const char *scope_b, *scope_e;
	const char *sec_b, *sec_e, *sub_b, *sub_e;
	int tmp_int;

	if (cfg == NULL){
		printf("Error: NULL config passed to L3420LoadConfigFile\n");
		return -1;
	}

	L3420GetDefaultConfig(cfg);

	fp = L3420OpenConfigFile(filepath, &used_path);
	if (fp == NULL){
		printf("Error: Couldn't open 3420 config file: %s\n", used_path);
		return -1;
	}
	if (fseek(fp, 0, SEEK_END) != 0 || (fsize = ftell(fp)) <= 0 || fseek(fp, 0, SEEK_SET) != 0){
		fclose(fp);
		printf("Error: Couldn't determine size of 3420 config file: %s\n", used_path);
		return -1;
	}
	buf = (char *)malloc((size_t)fsize + 1);
	if (buf == NULL){
		fclose(fp);
		printf("Error: Out of memory reading 3420 config file\n");
		return -1;
	}
	if (fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize){
		free(buf);
		fclose(fp);
		printf("Error: Failed reading 3420 config file: %s\n", used_path);
		return -1;
	}
	buf[fsize] = '\0';
	fclose(fp);

	/* If this is the consolidated camac_crate.json, narrow scope to the cfd_3420 entry */
	if (L3420FindModuleInCrate(buf, buf + fsize, &scope_b, &scope_e) == 0){
		L3420JsonParseString(scope_b, scope_e, "model", cfg->physical.model, sizeof(cfg->physical.model));
		if (L3420JsonParseInt(scope_b, scope_e, "effective_n", &tmp_int) == 0){
			cfg->camac.slot_n = (short)tmp_int;
		}
	} else {
		scope_b = buf;
		scope_e = buf + fsize;
		if (L3420JsonFindObject(scope_b, scope_e, "module", &sec_b, &sec_e) == 0){
			L3420JsonParseString(sec_b, sec_e, "model", cfg->physical.model, sizeof(cfg->physical.model));
		}
	}

	/* Parse physical_hardware metadata (read-only; never written over CAMAC) */
	if (L3420JsonFindObject(scope_b, scope_e, "physical_hardware", &sec_b, &sec_e) == 0){
		if (L3420JsonParseInt(sec_b, sec_e, "channels", &tmp_int) == 0){
			cfg->physical.channels = (short)tmp_int;
		}
		L3420JsonParseString(sec_b, sec_e, "analog_input_polarity",
		                     cfg->physical.analog_input_polarity, sizeof(cfg->physical.analog_input_polarity));
		L3420JsonParseString(sec_b, sec_e, "input_coupling",
		                     cfg->physical.input_coupling, sizeof(cfg->physical.input_coupling));
		L3420JsonParseInt(sec_b, sec_e, "input_impedance_ohm", &cfg->physical.input_impedance_ohm);
		L3420JsonParseBool(sec_b, sec_e, "r13_r21_installed", &cfg->physical.r13_r21_installed);

		if (L3420JsonFindObject(sec_b, sec_e, "constant_fraction", &sub_b, &sub_e) == 0){
			L3420JsonParseDouble(sub_b, sub_e, "nominal_percent", &cfg->physical.nominal_fraction_percent);
			L3420JsonParseInt(sub_b, sub_e, "rf1_ohm", &cfg->physical.rf1_ohm);
			L3420JsonParseInt(sub_b, sub_e, "rf2_ohm", &cfg->physical.rf2_ohm);
			L3420JsonParseInt(sub_b, sub_e, "rt_ohm", &cfg->physical.rt_ohm);
			L3420JsonParseBool(sub_b, sub_e, "verified", &cfg->physical.resistors_verified);
		}
		if (L3420JsonFindObject(sec_b, sec_e, "delay_line", &sub_b, &sub_e) == 0){
			L3420JsonParseString(sub_b, sub_e, "model",
			                     cfg->physical.delay_line_model, sizeof(cfg->physical.delay_line_model));
			L3420JsonParseIntArray(sub_b, sub_e, "available_taps_ns",
			                       cfg->physical.available_taps_ns, CFD_3420_DELAY_TAPS);
			if (L3420JsonParseIntArray(sub_b, sub_e, "per_channel_delay_ns",
			                           cfg->physical.selected_delay_ns, CFD_3420_CHANNELS) != 0){
				if (L3420JsonParseInt(sub_b, sub_e, "selected_delay_ns", &tmp_int) == 0){
					int i;
					for (i=0; i<CFD_3420_CHANNELS; i++){
						cfg->physical.selected_delay_ns[i] = tmp_int;
					}
				}
			}
			L3420JsonParseBool(sub_b, sub_e, "optimized", &cfg->physical.delay_optimized);
		}
		if (L3420JsonFindObject(sec_b, sec_e, "jumpers", &sub_b, &sub_e) == 0){
			const char *j_b, *j_e;
			if (L3420JsonFindObject(sub_b, sub_e, "J1", &j_b, &j_e) == 0){
				L3420JsonParseString(j_b, j_e, "position",
				                     cfg->physical.j1_position, sizeof(cfg->physical.j1_position));
				L3420JsonParseString(j_b, j_e, "charge_output_mode",
				                     cfg->physical.charge_output_mode, sizeof(cfg->physical.charge_output_mode));
			}
			if (L3420JsonFindObject(sub_b, sub_e, "J2", &j_b, &j_e) == 0){
				L3420JsonParseString(j_b, j_e, "position",
				                     cfg->physical.j2_position, sizeof(cfg->physical.j2_position));
				L3420JsonParseBool(j_b, j_e, "ecl_internal_termination",
				                   &cfg->physical.ecl_internal_termination);
			}
		}
	}

	/* Parse camac_programmable section (required) */
	if (L3420JsonFindObject(scope_b, scope_e, "camac_programmable", &sec_b, &sec_e) != 0){
		free(buf);
		printf("Error: Missing 'camac_programmable' section for 3420 in %s\n", used_path);
		return -1;
	}
	if (L3420JsonParseInt(sec_b, sec_e, "slot_n", &tmp_int) == 0 && tmp_int > 0){
		cfg->camac.slot_n = (short)tmp_int;
	}
	L3420JsonParseDoubleArray(sec_b, sec_e, "thresholds_mv",
	                          cfg->camac.thresholds_mv, CFD_3420_CHANNELS);
	L3420JsonParseMask(sec_b, sec_e, "mask", &cfg->camac.mask);
	L3420JsonParseInt(sec_b, sec_e, "dead_time_ns", &cfg->camac.dead_time_ns);
	L3420JsonParseInt(sec_b, sec_e, "output_width_ns", &cfg->camac.output_width_ns);
	L3420JsonParseDouble(sec_b, sec_e, "tqc_current_ma", &cfg->camac.tqc_current_ma);

	free(buf);
	return 0;
}

/*
 * Program ONLY the CAMAC-programmable registers from cfg->camac.
 * Physical hardware metadata in cfg->physical is NEVER written to CAMAC; it is
 * used only for operator diagnostics and mode awareness (e.g. J1 in NIM mode).
 * If card <= 0, uses cfg->camac.slot_n. Enforces Dead Time >= Output Width.
 */
short L3420InitFromConfig(short CID, short card, const L3420Config *cfg){
	short slot;
	short ch;

	if (cfg == NULL){
		printf("Error: NULL config passed to L3420InitFromConfig\n");
		return -1;
	}

	slot = (card > 0) ? card : cfg->camac.slot_n;
	if (slot < 1 || slot > 23){
		printf("Error: Invalid CAMAC slot %d for 3420 initialization (expected 1..23)\n", slot);
		return -1;
	}

	if (cfg->camac.dead_time_ns < cfg->camac.output_width_ns){
		printf("Error: 3420 Dead Time (%d ns) < Output Width (%d ns); manual requires Dead Time >= Width\n",
		       cfg->camac.dead_time_ns, cfg->camac.output_width_ns);
		return -1;
	}

	/* 1. F(16) A(0..15): Program individual 8-bit channel thresholds */
	for (ch=0; ch<CFD_3420_CHANNELS; ch++){
		if (L3420SetThresholdMv(CID, slot, ch, cfg->camac.thresholds_mv[ch]) < 0){
			return -1;
		}
	}

	/* 2. F(17) A(0): Program 16-bit channel mask register */
	if (L3420WriteMask(CID, slot, cfg->camac.mask) < 0){
		return -1;
	}

	/* 3. F(17) A(1): Program common Dead Time (W1-W4) and Output Width (W5-W8) */
	if (L3420SetDeadTimeWidthNs(CID, slot, cfg->camac.dead_time_ns, cfg->camac.output_width_ns) < 0){
		return -1;
	}

	/* 4. F(17) A(2): Program common 8-bit TQC DAC register */
	if (L3420SetTQCMa(CID, slot, cfg->camac.tqc_current_ma) < 0){
		return -1;
	}

	printf("LeCroy %s (slot N=%d) CAMAC registers initialized.\n", cfg->physical.model, slot);
	if (strcmp(cfg->physical.charge_output_mode, "NIM") == 0){
		printf("Note: J1=%s -> Charge outputs are in NIM (-16 mA) mode; TQC DAC (%.2f mA) does not drive TQC current.\n",
		       cfg->physical.j1_position, cfg->camac.tqc_current_ma);
	}
	if (!cfg->physical.resistors_verified){
		printf("Note: Physical Rf1/Rf2/Rt (%d/%d/%d ohm, %.2f%%) are nominal factory values pending PCB verification.\n",
		       cfg->physical.rf1_ohm, cfg->physical.rf2_ohm, cfg->physical.rt_ohm,
		       cfg->physical.nominal_fraction_percent);
	}
	if (!cfg->physical.delay_optimized){
		printf("Note: Delay line (%s, ch0=%d ns) is an initial baseline pending experimental optimization.\n",
		       cfg->physical.delay_line_model, cfg->physical.selected_delay_ns[0]);
	}
	return 0;
}

/* Print a structured summary separating physical PCB metadata from CAMAC registers */
void L3420PrintConfig(const L3420Config *cfg){
	int i;
	if (cfg == NULL) return;

	printf("=== LeCroy %s Configuration ===\n", cfg->physical.model);
	printf("[Physical / PCB Metadata - NOT CAMAC Programmable]\n");
	printf("  Channels            : %d (%s polarity, %s coupled)\n",
	       cfg->physical.channels, cfg->physical.analog_input_polarity, cfg->physical.input_coupling);
	printf("  Input impedance     : %d ohm (R13/R21 %s)\n",
	       cfg->physical.input_impedance_ohm,
	       cfg->physical.r13_r21_installed ? "installed" : "removed");
	printf("  Constant fraction   : %.2f%% (Rf1=%d, Rf2=%d, Rt=%d ohm) [%s]\n",
	       cfg->physical.nominal_fraction_percent,
	       cfg->physical.rf1_ohm, cfg->physical.rf2_ohm, cfg->physical.rt_ohm,
	       cfg->physical.resistors_verified ? "verified" : "nominal - pending verification");
	printf("  Delay line          : %s (taps: %d,%d,%d,%d,%d ns; ch0=%d ns) [%s]\n",
	       cfg->physical.delay_line_model,
	       cfg->physical.available_taps_ns[0], cfg->physical.available_taps_ns[1],
	       cfg->physical.available_taps_ns[2], cfg->physical.available_taps_ns[3],
	       cfg->physical.available_taps_ns[4], cfg->physical.selected_delay_ns[0],
	       cfg->physical.delay_optimized ? "optimized" : "initial - pending optimization");
	printf("  Jumper J1           : %s (Charge outputs: %s)\n",
	       cfg->physical.j1_position, cfg->physical.charge_output_mode);
	printf("  Jumper J2           : %s (ECL internal termination: %s)\n",
	       cfg->physical.j2_position,
	       cfg->physical.ecl_internal_termination ? "enabled" : "disabled");

	printf("[CAMAC Programmable Registers]\n");
	printf("  Slot N              : %d%s\n", cfg->camac.slot_n,
	       (cfg->camac.slot_n == 0) ? " (passed at runtime)" : "");
	printf("  Mask (F17 A0)       : 0x%04X\n", cfg->camac.mask);
	printf("  Dead Time (F17 A1)  : %d ns (code %u)\n",
	       cfg->camac.dead_time_ns, L3420NsToCode(cfg->camac.dead_time_ns));
	printf("  Width (F17 A1)      : %d ns (code %u)\n",
	       cfg->camac.output_width_ns, L3420NsToCode(cfg->camac.output_width_ns));
	printf("  TQC Current (F17 A2): %.2f mA\n", cfg->camac.tqc_current_ma);
	printf("  Thresholds (F16 A0-15) [mV]:");
	for (i=0; i<CFD_3420_CHANNELS; i++){
		if (i % 8 == 0) printf("\n    ");
		printf("ch%02d=%.1f ", i, cfg->camac.thresholds_mv[i]);
	}
	printf("\n");
}
