#ifndef CAMAC_CONFIG
#define CAMAC_CONFIG

#include <stdio.h>
#include "crate_lib.h"

/*
 * Runtime loader for the consolidated CAMAC crate configuration file
 * (config/camac_crate.json). Allows updating controller IP, module slots,
 * and module metadata without recompiling acquisition software.
 *
 * Resolution order when filepath == NULL:
 *   1. Environment variable CAMAC_CONFIG (if set)
 *   2. "config/camac_crate.json" (when executed from repository root)
 *   3. "../config/camac_crate.json" (when executed from a subdirectory such as espectros/)
 */

#define CAMAC_MAX_MODULES           23
#define CAMAC_DEFAULT_CONFIG_ROOT   "config/camac_crate.json"
#define CAMAC_DEFAULT_CONFIG_SUBDIR "../config/camac_crate.json"

typedef struct {
	char id[32];                /* Unique logical identifier, e.g. "cfd_3420", "gate_2323" */
	char manufacturer[32];      /* e.g. "LeCroy", "CES", "LAB"                             */
	char model[32];             /* e.g. "3420/10", "2249A", "OR 1320", "2323"              */
	char function[64];          /* Module role description                                 */
	short physical_slots[2];    /* Physical slots occupied (second is 0 if single-width)   */
	short width_slots;          /* 1 = single-width, 2 = double-width                      */
	short effective_n;          /* Effective CAMAC station address N (1..23), 0 if N/A     */
	char driver[64];            /* Associated driver path in repository                    */
	char manual[96];            /* Associated datasheet path in repository                 */
} CamacModuleEntry;

typedef struct {
	char crate_manufacturer[32];
	char crate_model[32];
	short total_slots;

	char controller_manufacturer[32];
	char controller_model[32];
	short controller_slots[2];
	char controller_ip[64];
	int cmd_port;
	int bin_port;
	int irq_port;
	char controller_driver[64];
	char controller_manual[96];

	CamacModuleEntry modules[CAMAC_MAX_MODULES];
	int module_count;
} CamacCrateConfig;

/* Load crate inventory & network settings from JSON file (pass NULL for auto-discovery) */
short CamacConfigLoad(const char *filepath, CamacCrateConfig *cfg);

/* Lookup helpers returning effective CAMAC station N (1..23), or -1 if not found */
const CamacModuleEntry *CamacConfigFindById(const CamacCrateConfig *cfg, const char *id);
short CamacConfigGetSlotById(const CamacCrateConfig *cfg, const char *id);
short CamacConfigGetSlotByModel(const CamacCrateConfig *cfg, const char *model, int occurrence);

/* Connect & initialize the CAEN C111C controller using cfg->controller_ip via Linit() */
short CamacInitFromConfig(const CamacCrateConfig *cfg);

/* Print crate inventory, network settings, physical vs effective N, and drivers */
void CamacConfigPrint(const CamacCrateConfig *cfg);

#endif
