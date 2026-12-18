#ifndef OR_1320
#define OR_1320

#include <stdio.h>
#include "crate_lib.h"

int LReadNimOut(short CID, short card);
short LReadNimOutIdLow(short CID, short card, short add);
short LReadNimOutIdHigh(short CID, short card, short add);
short LTestNimOutLAM(short CID, short card);
short LClearNimOut(short CID, short card);
short LClearNimOutLAM(short CID, short card);
short LWordNimOut(short CID, short card, int word);
void FastLWordNimOut(short CID, short card, int word);
short LSetNimOutPulse(short CID, short card, int word);
short LResetNimOutBits(short CID, short card, int word);
short LDisableNimOutPulse(short CID, short card);
short LExecNimOutPulse(short CID, short card);
short LEnableNimOutPulse(short CID, short card);

#endif
