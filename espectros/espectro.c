#include "crate_lib.h"
#include "lecroy_2249A.h"
#include "caen_c111c.h"
#include "OR_1320.h"
#include "camac_config.h"
#include <time.h>
#include <math.h>
#include <stdlib.h>
#include <sys/time.h>

//llamar a funcion asi..  ./spectra num_event filename.dat ej:  ./spectra 10000 ejemplo.dat
int events;
short CID, res;
char cmd_res[33];
char filename[50];
int i,t0;
int counter=1;
int data=0;
float percent,remainingtime0,remainingtime1;
FILE *outfile;
int block_data_size=17;
int total_data_size;
struct timeval ti, tf;
double tiempo;
int chn=0;


void *IRQHandler(short CID, short irq_type, unsigned int irq_data){
	CRATE_OP op;
	if(counter >= events ){ 
		pthread_exit(NULL);
		return;
		}
	switch (irq_type){
		case COMBO_INT:
			usleep(60);
			op.F=18;				
			op.N=21;
			/*op.A=1;
			res=CSSA(CID,&op);
				if (res<0){
					printf("ERROR: Couldn't read module\n");
			}
			data=op.DATA;
			fprintf(outfile,"%d\t",data);*/
			/*op.A=4;
			res=CSSA(CID,&op);
				if (res<0){
					printf("ERROR: Couldn't read module\n");
			}
			data=op.DATA;
			fprintf(outfile,"%d\t",data);*/
			op.A=11;
			res=CSSA(CID,&op);
				if (res<0){
					printf("ERROR: Couldn't read module\n");
			}
			data=op.DATA;
			fprintf(outfile,"%d\n",data);
			percent=(float)counter/events*100;
			remainingtime1=(100-percent)/(percent/((int)time(NULL)-t0));
			remainingtime0=(1-0.7)*remainingtime1+0.7*remainingtime0;
			printf("\t%3.0f%%...complete\tremaining time:%3.1f\tcounts:%d\r",percent,remainingtime0,counter);
			fflush(NULL);
			CMDSR(CID,"nim_cack 1\r",cmd_res,32);
			counter++;
			break;
		default: 
			break;
		}
	return;
}

int main(int argc,char *argv[]){

CRATE_INFO crInfo;
CamacCrateConfig crate_cfg;
const char *config_path = (argc > 1) ? argv[1] : NULL;
short nim_slot, qdc1_slot, qdc2_slot;
total_data_size=block_data_size;
cmd_res[32]='\0';
	if (CamacConfigLoad(config_path, &crate_cfg) < 0){
			printf("couldn't load CAMAC crate configuration (set CAMAC_CONFIG or pass path as argv[1])\n");
			return 1;
	}
	qdc1_slot = CamacConfigGetSlotById(&crate_cfg, "qdc_2249a_1");
	qdc2_slot = CamacConfigGetSlotById(&crate_cfg, "qdc_2249a_2");
	if (qdc1_slot > 0 && qdc2_slot > 0){
			L2249ASetSlots(qdc1_slot, qdc2_slot);
	}
	nim_slot = CamacConfigGetSlotById(&crate_cfg, "nim_out_or1320");
	if (nim_slot < 0){
			printf("couldn't resolve CES OR 1320 slot from crate configuration\n");
			return 1;
	}
	if ( (CID=CamacInitFromConfig(&crate_cfg))<0 ){
			printf("couldn't initialize device at ip: %s\n", crate_cfg.controller_ip);
			return 0;
	}
	printf("CID: %d\n",CID);		/*if Linit is successful, it returns CAMAC assigned ID*/

	printf("Event to be measured: %d\n",events);
	t0=(int)time(NULL);
	//res=CRIRQ(CID,(IRQ_CALLBACK)IRQHandler);
	//CRGET(CID,&crInfo);
	//pthread_join(crInfo.irq_tid,NULL);
	LEnableNimOutPulse(CID, nim_slot);
	LSetNimOutPulse(CID, nim_slot, 0xFFFF);

	
	float rate=events/(float)((int)time(NULL)-t0);
	putchar('\n');	

	printf("Elapsed time: %d Average Adquisition Rate: %5.2f\n",(int)time(NULL)-t0,rate);

	//this lines will close connection with CAMAC, it needs CID
	res = CRCLOSE(CID);
	printf("CRCLOSE %d\n", res);
	if (res < 0){
			printf("couldn't close connection\n");
			return 1;	}	
	return 0;
}
