/* Original multi-file VitaSDK sample; uses public SDK headers, no copied sample. */
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/threadmgr/thread.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
extern int stress_worker(SceSize,void*);
SceKernelThreadEntry volatile stress_entry=stress_worker;
static SceCtrlData pad;
static SceTouchData touch;
int stress_main(void){
 int status=-1;
 if(sceCtrlPeekBufferPositive(0,&pad,1)!=1)return 10;
 if(!(pad.buttons&0x4000))return 11;
 SceCtrlPadInputMode mode; if(sceCtrlGetSamplingMode(&mode)!=1||mode!=1)return 20;
 if(sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START))return 12;
 if(sceTouchPeek(SCE_TOUCH_PORT_FRONT,&touch,1)!=1)return 13;
 if(touch.reportNum!=1||touch.report[0].x!=960||touch.report[0].y!=544)return 14;
 SceUID worker=sceKernelCreateThread("pitaya-media",stress_entry,64,16384,0,0,0);
 if(worker<0)return 15;
 if(sceKernelStartThread(worker,0,0))return 16;
 if(sceKernelWaitThreadEnd(worker,&status,0))return 17;
 if(sceKernelDeleteThread(worker))return 18;
 return status==42?0:19;
}
