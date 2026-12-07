#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/threadmgr/thread.h>
extern int stress_media(void);
int stress_worker(SceSize bytes,void* arg){
 (void)bytes;(void)arg;
 int result=stress_media();
 sceKernelExitThread(result==0?42:result);
 return 99;
}
