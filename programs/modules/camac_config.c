#ifdef WIN32

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#else
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <netinet/in.h>

#endif
#include "crate_lib.h"
#include "caen_c111c.h"
#include "camac_config.h"

/*
 * Lightweight zero-dependency JSON parser for config/camac_crate.json.
 * Handles nested objects and arrays safely without requiring external libraries.
 */

/* Find a key at depth 0 (top level of [begin, end)) so nested keys do not collide */
static const char *CfgFindTopKey(const char *begin, const char *end, const char *key){
	const char *p = begin;
	int depth = 0;
	int in_str = 0;
	size_t klen = strlen(key);

	if (begin == NULL || end == NULL || begin >= end) return NULL;
	if (*p == '{') p++;

	while (p < end){
		if (*p == '"' && (p == begin || *(p - 1) != '\\')){
			if (!in_str && depth == 0){
				const char *ks = p + 1;
				const char *ke = ks;
				while (ke < end && !(*ke == '"' && *(ke - 1) != '\\')) ke++;
				if (ke < end && (size_t)(ke - ks) == klen && strncmp(ks, key, klen) == 0){
					const char *v = ke + 1;
					while (v < end && isspace((unsigned char)*v)) v++;
					if (v < end && *v == ':'){
						v++;
						while (v < end && isspace((unsigned char)*v)) v++;
						return v;
					}
				}
				p = (ke < end) ? ke + 1 : end;
				continue;
			}
			in_str = !in_str;
		} else if (!in_str){
			if (*p == '{' || *p == '[') depth++;
			else if (*p == '}' || *p == ']'){
				if (depth == 0) return NULL;
				depth--;
			}
		}
		p++;
	}
	return NULL;
}

static int CfgFindDelimited(const char *start, const char *end, char open_ch, char close_ch,
                            const char **out_begin, const char **out_end){
	const char *p = start;
	int depth = 0;
	int in_str = 0;

	if (start == NULL || start >= end || *start != open_ch) return -1;
	*out_begin = start;
	while (p < end){
		if (*p == '"' && (p == start || *(p - 1) != '\\')){
			in_str = !in_str;
		} else if (!in_str){
			if (*p == open_ch) depth++;
			else if (*p == close_ch){
				depth--;
				if (depth == 0){
					*out_end = p + 1;
					return 0;
				}
			}
		}
		p++;
	}
	return -1;
}

static int CfgParseString(const char *begin, const char *end, const char *key,
                          char *out, size_t out_size){
	const char *p = CfgFindTopKey(begin, end, key);
	size_t i = 0;
	if (p == NULL || p >= end || *p != '"') return -1;
	p++;
	while (p < end && *p != '"' && i + 1 < out_size){
		out[i++] = *p++;
	}
	out[i] = '\0';
	return 0;
}

static int CfgParseInt(const char *begin, const char *end, const char *key, int *out){
	const char *p = CfgFindTopKey(begin, end, key);
	char *ep = NULL;
	long val;
	if (p == NULL || p >= end) return -1;
	if ((size_t)(end - p) >= 4 && strncmp(p, "null", 4) == 0){
		*out = 0;
		return 0;
	}
	val = strtol(p, &ep, 0);
	if (ep == p) return -1;
	*out = (int)val;
	return 0;
}

static int CfgParseSlotArray(const char *begin, const char *end, const char *key,
                             short slots[2]){
	const char *p = CfgFindTopKey(begin, end, key);
	char *ep = NULL;
	int count = 0;

	slots[0] = 0;
	slots[1] = 0;
	if (p == NULL || p >= end || *p != '[') return -1;
	p++;
	while (p < end && *p != ']' && count < 2){
		while (p < end && (isspace((unsigned char)*p) || *p == ',')) p++;
		if (p >= end || *p == ']') break;
		slots[count++] = (short)strtol(p, &ep, 0);
		if (ep == p) break;
		p = ep;
	}
	return (count > 0) ? 0 : -1;
}

/* Open config file using explicit path, CAMAC_CONFIG env var, or default relative paths */
static FILE *CfgOpenFile(const char *filepath, const char **resolved_path){
	FILE *fp;
	const char *env_path;

	if (filepath != NULL && filepath[0] != '\0'){
		*resolved_path = filepath;
		return fopen(filepath, "rb");
	}
	env_path = getenv("CAMAC_CONFIG");
	if (env_path != NULL && env_path[0] != '\0'){
		fp = fopen(env_path, "rb");
		if (fp != NULL){
			*resolved_path = env_path;
			return fp;
		}
	}
	fp = fopen(CAMAC_DEFAULT_CONFIG_ROOT, "rb");
	if (fp != NULL){
		*resolved_path = CAMAC_DEFAULT_CONFIG_ROOT;
		return fp;
	}
	fp = fopen(CAMAC_DEFAULT_CONFIG_SUBDIR, "rb");
	if (fp != NULL){
		*resolved_path = CAMAC_DEFAULT_CONFIG_SUBDIR;
		return fp;
	}
	*resolved_path = CAMAC_DEFAULT_CONFIG_ROOT;
	return NULL;
}

short CamacConfigLoad(const char *filepath, CamacCrateConfig *cfg){
	FILE *fp;
	const char *used_path = NULL;
	long fsize;
	char *buf;
	const char *end;
	const char *sec_b, *sec_e, *sub_b, *sub_e, *arr_b, *arr_e, *p;
	int tmp_int;

	if (cfg == NULL){
		printf("Error: NULL CamacCrateConfig passed to CamacConfigLoad\n");
		return -1;
	}
	memset(cfg, 0, sizeof(CamacCrateConfig));
	cfg->cmd_port = CMD_PORT;
	cfg->bin_port = BIN_PORT;
	cfg->irq_port = IRQ_PORT;

	fp = CfgOpenFile(filepath, &used_path);
	if (fp == NULL){
		printf("Error: Couldn't open CAMAC crate config file: %s\n", used_path);
		return -1;
	}
	if (fseek(fp, 0, SEEK_END) != 0 || (fsize = ftell(fp)) <= 0 || fseek(fp, 0, SEEK_SET) != 0){
		fclose(fp);
		printf("Error: Couldn't read size of CAMAC config file: %s\n", used_path);
		return -1;
	}
	buf = (char *)malloc((size_t)fsize + 1);
	if (buf == NULL){
		fclose(fp);
		printf("Error: Out of memory reading CAMAC config file\n");
		return -1;
	}
	if (fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize){
		free(buf);
		fclose(fp);
		printf("Error: Failed reading CAMAC config file: %s\n", used_path);
		return -1;
	}
	buf[fsize] = '\0';
	fclose(fp);
	end = buf + fsize;

	/* Parse crate metadata */
	p = CfgFindTopKey(buf, end, "crate");
	if (p != NULL && CfgFindDelimited(p, end, '{', '}', &sec_b, &sec_e) == 0){
		CfgParseString(sec_b, sec_e, "manufacturer", cfg->crate_manufacturer, sizeof(cfg->crate_manufacturer));
		CfgParseString(sec_b, sec_e, "model", cfg->crate_model, sizeof(cfg->crate_model));
		if (CfgParseInt(sec_b, sec_e, "total_slots", &tmp_int) == 0){
			cfg->total_slots = (short)tmp_int;
		}
	}

	/* Parse controller & network section */
	p = CfgFindTopKey(buf, end, "controller");
	if (p == NULL || CfgFindDelimited(p, end, '{', '}', &sec_b, &sec_e) != 0){
		free(buf);
		printf("Error: Missing 'controller' section in %s\n", used_path);
		return -1;
	}
	CfgParseString(sec_b, sec_e, "manufacturer", cfg->controller_manufacturer, sizeof(cfg->controller_manufacturer));
	CfgParseString(sec_b, sec_e, "model", cfg->controller_model, sizeof(cfg->controller_model));
	CfgParseSlotArray(sec_b, sec_e, "physical_slots", cfg->controller_slots);
	CfgParseString(sec_b, sec_e, "driver", cfg->controller_driver, sizeof(cfg->controller_driver));
	CfgParseString(sec_b, sec_e, "manual", cfg->controller_manual, sizeof(cfg->controller_manual));

	p = CfgFindTopKey(sec_b, sec_e, "network");
	if (p != NULL && CfgFindDelimited(p, sec_e, '{', '}', &sub_b, &sub_e) == 0){
		CfgParseString(sub_b, sub_e, "ip", cfg->controller_ip, sizeof(cfg->controller_ip));
		CfgParseInt(sub_b, sub_e, "cmd_port", &cfg->cmd_port);
		CfgParseInt(sub_b, sub_e, "bin_port", &cfg->bin_port);
		CfgParseInt(sub_b, sub_e, "irq_port", &cfg->irq_port);
	}
	if (cfg->controller_ip[0] == '\0'){
		free(buf);
		printf("Error: Missing controller.network.ip in %s\n", used_path);
		return -1;
	}

	/* Parse modules[] array */
	p = CfgFindTopKey(buf, end, "modules");
	if (p != NULL && CfgFindDelimited(p, end, '[', ']', &arr_b, &arr_e) == 0){
		const char *cur = arr_b + 1;
		while (cur < arr_e && cfg->module_count < CAMAC_MAX_MODULES){
			while (cur < arr_e && *cur != '{') cur++;
			if (cur >= arr_e) break;
			if (CfgFindDelimited(cur, arr_e, '{', '}', &sec_b, &sec_e) != 0) break;

			CamacModuleEntry *m = &cfg->modules[cfg->module_count];
			memset(m, 0, sizeof(CamacModuleEntry));
			CfgParseString(sec_b, sec_e, "id", m->id, sizeof(m->id));
			CfgParseString(sec_b, sec_e, "manufacturer", m->manufacturer, sizeof(m->manufacturer));
			CfgParseString(sec_b, sec_e, "model", m->model, sizeof(m->model));
			CfgParseString(sec_b, sec_e, "function", m->function, sizeof(m->function));
			CfgParseSlotArray(sec_b, sec_e, "physical_slots", m->physical_slots);
			if (CfgParseInt(sec_b, sec_e, "width_slots", &tmp_int) == 0){
				m->width_slots = (short)tmp_int;
			} else {
				m->width_slots = (m->physical_slots[1] > 0) ? 2 : 1;
			}
			if (CfgParseInt(sec_b, sec_e, "effective_n", &tmp_int) == 0){
				m->effective_n = (short)tmp_int;
			}
			CfgParseString(sec_b, sec_e, "driver", m->driver, sizeof(m->driver));
			CfgParseString(sec_b, sec_e, "manual", m->manual, sizeof(m->manual));

			cfg->module_count++;
			cur = sec_e;
		}
	}

	free(buf);
	return 0;
}

const CamacModuleEntry *CamacConfigFindById(const CamacCrateConfig *cfg, const char *id){
	int i;
	if (cfg == NULL || id == NULL) return NULL;
	for (i=0; i<cfg->module_count; i++){
		if (strcmp(cfg->modules[i].id, id) == 0){
			return &cfg->modules[i];
		}
	}
	return NULL;
}

short CamacConfigGetSlotById(const CamacCrateConfig *cfg, const char *id){
	const CamacModuleEntry *m = CamacConfigFindById(cfg, id);
	if (m == NULL || m->effective_n < 1 || m->effective_n > 23){
		printf("Error: Module id '%s' not found or has no valid CAMAC slot N\n",
		       (id != NULL) ? id : "(null)");
		return -1;
	}
	return m->effective_n;
}

short CamacConfigGetSlotByModel(const CamacCrateConfig *cfg, const char *model, int occurrence){
	int i, seen = 0;
	if (cfg == NULL || model == NULL || occurrence < 0) return -1;
	for (i=0; i<cfg->module_count; i++){
		if (strcmp(cfg->modules[i].model, model) == 0){
			if (seen == occurrence){
				return (cfg->modules[i].effective_n >= 1 && cfg->modules[i].effective_n <= 23)
				       ? cfg->modules[i].effective_n : -1;
			}
			seen++;
		}
	}
	return -1;
}

short CamacInitFromConfig(const CamacCrateConfig *cfg){
	char ip_buf[64];
	if (cfg == NULL || cfg->controller_ip[0] == '\0'){
		printf("Error: Invalid CamacCrateConfig or missing controller IP\n");
		return -1;
	}
	strncpy(ip_buf, cfg->controller_ip, sizeof(ip_buf) - 1);
	ip_buf[sizeof(ip_buf) - 1] = '\0';
	return Linit(ip_buf);
}

void CamacConfigPrint(const CamacCrateConfig *cfg){
	int i;
	if (cfg == NULL) return;

	printf("=== CAMAC Crate Configuration ===\n");
	printf("Crate      : %s %s (%d slots)\n",
	       cfg->crate_manufacturer, cfg->crate_model, cfg->total_slots);
	printf("Controller : %s %s (physical slots %d-%d, IP %s, ports %d/%d/%d)\n",
	       cfg->controller_manufacturer, cfg->controller_model,
	       cfg->controller_slots[0], cfg->controller_slots[1],
	       cfg->controller_ip, cfg->cmd_port, cfg->bin_port, cfg->irq_port);
	printf("Modules (%d):\n", cfg->module_count);
	printf("  %-15s %-8s %-11s %-10s %-10s %s\n",
	       "ID", "PhysSlot", "EffectiveN", "Maker", "Model", "Driver");
	for (i=0; i<cfg->module_count; i++){
		const CamacModuleEntry *m = &cfg->modules[i];
		char slot_str[16];
		if (m->width_slots == 2 && m->physical_slots[1] > 0){
			snprintf(slot_str, sizeof(slot_str), "%d-%d", m->physical_slots[0], m->physical_slots[1]);
		} else {
			snprintf(slot_str, sizeof(slot_str), "%d", m->physical_slots[0]);
		}
		printf("  %-15s %-8s N=%-8d %-10s %-10s %s\n",
		       m->id, slot_str, m->effective_n, m->manufacturer, m->model, m->driver);
	}
}
