#ifndef LECROY_2249A
#define LECROY_2249A

#include <stdio.h>
#include "crate_lib.h"

/* Default fallback slots matching current crate inventory (override at runtime via L2249ASetSlots) */
#define QDCn1	18
#define QDCn2	19
#define address 1

extern unsigned int datos[24];
extern short qdc_slot_1;
extern short qdc_slot_2;

void  L2249ASetSlots(short slot1, short slot2);
short Lread(short CID, short card, short add);
float Lreadf(short CID, short card, short add);
short LenableLAM(short CID, short card);
short LdisableLAM(short CID, short card);
short LreadallSlots(short CID, short slot1, short slot2);
short Lreadall(short CID);
short LreadBLOCKSlot(short CID, short start_slot, short num_words);
short LreadBLOCK(short CID);

#endif


