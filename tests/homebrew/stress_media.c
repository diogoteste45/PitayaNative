#include <stdint.h>
#include <psp2/gxm.h>
#include <psp2/audioout.h>
static uint32_t pixels[16] __attribute__((aligned(16)));
static SceGxmTexture texture;
static const int16_t sine[128]={0,0,
 1568,-1568,
 3121,-3121,
 4645,-4645,
 6123,-6123,
 7542,-7542,
 8889,-8889,
 10150,-10150,
 11314,-11314,
 12368,-12368,
 13304,-13304,
 14111,-14111,
 14782,-14782,
 15311,-15311,
 15693,-15693,
 15923,-15923,
 16000,-16000,
 15923,-15923,
 15693,-15693,
 15311,-15311,
 14782,-14782,
 14111,-14111,
 13304,-13304,
 12368,-12368,
 11314,-11314,
 10150,-10150,
 8889,-8889,
 7542,-7542,
 6123,-6123,
 4645,-4645,
 3121,-3121,
 1568,-1568,
 0,0,
 -1568,1568,
 -3121,3121,
 -4645,4645,
 -6123,6123,
 -7542,7542,
 -8889,8889,
 -10150,10150,
 -11314,11314,
 -12368,12368,
 -13304,13304,
 -14111,14111,
 -14782,14782,
 -15311,15311,
 -15693,15693,
 -15923,15923,
 -16000,16000,
 -15923,15923,
 -15693,15693,
 -15311,15311,
 -14782,14782,
 -14111,14111,
 -13304,13304,
 -12368,12368,
 -11314,11314,
 -10150,10150,
 -8889,8889,
 -7542,7542,
 -6123,6123,
 -4645,4645,
 -3121,3121,
 -1568,1568};
int stress_media(void){
 for(unsigned i=0;i<16;i++)pixels[i]=0xff000000u|(i*0x10101u);
 if(sceGxmTextureInitLinear(&texture,pixels,SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR,8,2,1))return 21;
 if(sceGxmTextureSetMinFilter(&texture,SCE_GXM_TEXTURE_FILTER_LINEAR))return 22;
 if(sceGxmTextureSetMagFilter(&texture,SCE_GXM_TEXTURE_FILTER_LINEAR))return 23;
 if(sceGxmTextureGetWidth(&texture)!=8||sceGxmTextureGetHeight(&texture)!=2)return 28;
 if(sceGxmTextureGetData(&texture)!=pixels||sceGxmTextureGetFormat(&texture)!=SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR)return 29;
 int port=sceAudioOutOpenPort((SceAudioOutPortType)0,64,48000,(SceAudioOutMode)1);
 if(port<0)return 24;
 int volume[2]={32768,32768};if(sceAudioOutSetVolume(port,(SceAudioOutChannelFlag)3,volume))return 30;
 for(unsigned i=0;i<4;i++)if(sceAudioOutOutput(port,sine))return 25;
 if(sceAudioOutOutput(port,0))return 26;
 if(sceAudioOutGetRestSample(port)!=0)return 31;
 if(sceAudioOutReleasePort(port))return 27;
 return 0;
}
