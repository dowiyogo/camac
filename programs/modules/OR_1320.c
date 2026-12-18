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
#include "OR_1320.h"

int LReadNimOut(short CID, short card){
	short res;
	CRATE_OP op;
	op.F=0;
	op.A=0;
	op.N=card;
	op.DATA=0;
	res=CSSA(CID,&op);
	if (res<0){
		printf("Error: Couldn't read Nim Out Reg in card %d\n",card);
		return -1;
	}
	return (op.DATA & 0xFFFF);
}

short LReadNimOutIdLow(short CID, short card, short add){
	short res;
	CRATE_OP op;
	if (add<0 || add>15){
		printf("Error: Invalid ID subaddress %d (expected 0..15)\n",add);
		return -1;
	}
	op.F=6;
	op.A=add;
	op.N=card;
	op.DATA=0;
	res=CSSA(CID,&op);
	if (res<0){
		printf("Error: Couldn't read ID code %d in card %d\n",add,card);
		return -1;
	}
	return (short)(op.DATA & 0xFF);
}

short LReadNimOutIdHigh(short CID, short card, short add){
	short res;
	CRATE_OP op;
	if (add<0 || add>15){
		printf("Error: Invalid ID subaddress %d (expected 0..15)\n",add);
		return -1;
	}
	op.F=7;
	op.A=add;
	op.N=card;
	op.DATA=0;
	res=CSSA(CID,&op);
	if (res<0){
		printf("Error: Couldn't read ID code %d in card %d\n",add+16,card);
		return -1;
	}
	return (short)(op.DATA & 0xFF);
}

short LTestNimOutLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F=8;
	op.A=0;
	op.N=card;
	op.DATA=0;
	res=CSSA(CID,&op);
	if (res<0){
		printf("Error: Couldn't test LAM in card %d\n",card);
		return -1;
	}
	return op.Q;
}

short LClearNimOut(short CID, short card){
	short res;
	CRATE_OP op;
	op.F=9;
	op.A=0;
	op.N=card;
	op.DATA=0;
	res=CSSA(CID,&op);
	if (res<0){
		printf("Error: Couldn't clear Nim Out Reg in card %d\n",card);
		return -1;
	}
	printf("Nim Out Reg cleared in card %d\n",card);
	return 0;
}

short LClearNimOutLAM(short CID, short card){
	short res;
	CRATE_OP op;
	op.F=10;
	op.A=0;
	op.N=card;
	op.DATA=0;
	res=CSSA(CID,&op);
	if (res<0){
		printf("Error: Couldn't clear LAM in card %d\n",card);
		return -1;
	}
	return 0;
}

short LEnableNimOutPulse(short CID, short card){
	short res;
	CRATE_OP op;			
	op.F=26;			
	op.A=0;				
	op.N=card;
	op.DATA=0;
	res=CSSA(CID,&op);		
	if (res<0){			
		printf("Error: Couldn't enable Nim Out Reg Pulse Mode\n");
		return -1;
	}
	printf("Nim Out Reg Pulse Mode Enabled in card %d\n",card);
	return 0;
}

short LDisableNimOutPulse(short CID, short card){
	short res;
	CRATE_OP op;
	op.F=24;
	op.A=0;
	op.N=card;
	op.DATA=0;
	res=CSSA(CID,&op);
	if (res<0){
		printf("Error: Couldn't disable Nim Out Reg Pulse Mode\n");
		return -1;
	}
	printf("Nim Out Reg Pulse Mode Disabled in card %d\n",card);
	return 0;
}

short LExecNimOutPulse(short CID, short card){
	short res;
	CRATE_OP op;
	op.F=25;
	op.A=0;
	op.N=card;
	op.DATA=0;
	res=CSSA(CID,&op);
	if (res<0){
		printf("Error: Couldn't execute Nim Out Reg Pulse\n");
		return -1;
	}
	return 0;
}

short LSetNimOutPulse(short CID, short card,int word){
	short res;
	CRATE_OP op;			
	op.F=18;			/* Selective Set of output register bits from W1-W16 */
	op.A=0;				
	op.N=card;
	op.DATA=word;			
	res=CSSA(CID,&op);		
	if (res<0){			
		printf("Error: Couldn't Set Nim Out Reg\n");
		return -1;
	}
	printf("Nim Out Reg Set in card %d\n",card);
	return 0;
}

short LResetNimOutBits(short CID, short card, int word){
	short res;
	CRATE_OP op;
	op.F=21;			/* Selective Reset of output register bits from W1-W16 */
	op.A=0;
	op.N=card;
	op.DATA=word;
	res=CSSA(CID,&op);
	if (res<0){
		printf("Error: Couldn't reset Nim Out Reg bits\n");
		return -1;
	}
	printf("Nim Out Reg bits reset in card %d\n",card);
	return 0;
}

short LWordNimOut(short CID, short card, int word){
	short res;
	CRATE_OP op;			
	op.F=16;			/* Loads output register from W1-W16 */
	op.A=0;				
	op.N=card;
	op.DATA=word;			
	res=CSSA(CID,&op);		
	if (res<0){			
		printf("Error: Couldn't send Word to Register\n");
		return -1;
	}
	printf("Nim Out Word sent to Slot %d\n",card);
	return 0;
}

void FastLWordNimOut(short CID, short card, int word){
	short res;
	CRATE_OP op;			
	op.F=16;			
	op.A=0;				
	op.N=card;
	op.DATA=word;			
	res=CSSA(CID,&op);		
}
