/* Original VitaSDK C fixture. Public ABI: VitaSDK headers and NID database. */
#include <stdlib.h>
#include <string.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
int abi_probe(void){
    const char *source=" -0x2a!";
    char *end=0;
    if(strtol(source,&end,0)!=-42 || *end!='!')return 1;
    char *p=malloc(32);
    if(!p)return 2;
    strncpy(p,"pitaya",8);
    if(strcmp(p,"pitaya")!=0)return 3;
    p=realloc(p,64);
    if(!p||memcmp(p,"pitaya",7)!=0)return 4;
    const char *path="savedata0:/abi-test.txt";
    SceUID fd=sceIoOpen(path,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0600);
    if(fd<0)return 5;
    if(sceIoWrite(fd,p,7)!=7||sceIoClose(fd)!=0)return 6;
    memset(p,0,7);
    fd=sceIoOpen(path,SCE_O_RDONLY,0);
    if(fd<0)return 7;
    if(sceIoRead(fd,p,7)!=7||sceIoClose(fd)!=0)return 8;
    if(strcmp(p,"pitaya")!=0)return 9;
    const char *folder="savedata0:/abi-dir";
    const char *renamed="savedata0:/abi-dir/renamed.txt";
    if(sceIoMkdir(folder,0700)!=0)return 11;
    if(sceIoRename(path,renamed)!=0)return 12;
    if(sceIoRemove(renamed)!=0)return 10;
    if(sceIoRmdir(folder)!=0)return 13;
    free(p);
    return 0;
}
