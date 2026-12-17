#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <kubridge.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "psp-model.h"
PSP_MODULE_INFO("NuggetLinux",0,0,3);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);
#define say pspDebugScreenPrintf
extern void enter_linux(void);
#include "image.h"
static unsigned char image[IMAGE_SIZE] __attribute__((aligned(64)));
static int check(void){
 unsigned char digest[20] __attribute__((aligned(64)));
 if(sceKernelUtilsSha1Digest(image,sizeof image,digest)<0)return 0;
 return !memcmp(expected,digest,20);
}
static unsigned buttons(void){
 SceCtrlData p={0};
 sceDisplayWaitVblankStart();
 sceCtrlPeekBufferPositive(&p,1);
 return p.Buttons;
}
static unsigned long long probe(unsigned a,unsigned b,unsigned tag){
 return ((unsigned long long)(b^tag)<<32)|a;
}
static void run(const char *path){
 int model=kuKernelGetModel();
 say("Model %d   Devkit %08X\n",model,sceKernelDevkitVersion());
 char cwd[256];
 if(model==4 && (!path || !strchr(path,':')))path=getcwd(cwd,sizeof cwd);
 unsigned tag=psp_profile(model,path);
 if(!tag){say("Unknown PSP revision. Boot cancelled.");return;}
 say("%s   32 MiB RAM window\n",psp_identity(tag));
 if(model==4)say(psp_card_enabled(tag)?"Go: M2 save probe enabled.\n":"Go: RAM only. Launch from M2 for saves.\n");
 int ready=0;
 for(int attempt=0;attempt<3;attempt++){
  if(attempt==2){
   int set=sceDisplaySetFrameBuf((void*)0x04000000,512,
       PSP_DISPLAY_PIXEL_FORMAT_8888,PSP_DISPLAY_SETBUF_NEXTFRAME);
   say("Display reset rc=%08X\n",set);
   if(set<0)return;
  }
  int wait=sceDisplayWaitVblankStart();
  if(wait<0){say("Vblank error %08X",wait);return;}
  void *fb=NULL; int stride=0,format=-1;
  int get=sceDisplayGetFrameBuf(&fb,&stride,&format,PSP_DISPLAY_SETBUF_IMMEDIATE);
  say("FB%d rc=%08X addr=%08X %d fmt=%d\n",attempt,get,(unsigned)fb,stride,format);
  if(get>=0 && ((unsigned)fb&0x1fffffff)==0x04000000 &&
     stride==512 && format==PSP_DISPLAY_PIXEL_FORMAT_8888){
   ready=1;break;
  }
 }
 if(!ready){say("Unexpected display layout.");return;}
 FILE *f=fopen("street.bin","rb");
 if(!f){say("Cannot open street.bin");return;}
 int ok=fread(image,1,sizeof image,f)==sizeof image && fgetc(f)==EOF && !ferror(f);
 fclose(f);
 if(!ok||!check()){say("Native kernel verification failed.");return;}
 say("Linux 7.3.5 + BusyBox 1.7.0    Image verified.\n");
 KernelCallArg a={.arg1=(unsigned)image,.arg2=sizeof image,.arg3=tag};
 if(a.arg1<0x08800000 || a.arg1>0x0a000000-sizeof image || (unsigned)enter_linux<0x08800000 || (unsigned)enter_linux>=0x0a000000){
  say("Unexpected app layout.");return;
 }
 sceKernelDcacheWritebackInvalidateAll();
 int rc=kuKernelCall(probe,&a);
 if(rc<0||a.ret1!=a.arg1||a.ret2!=(a.arg2^tag)){say("Bridge test failed %08X",rc);return;}
 say("Verified. Starting Linux in 2 seconds. Circle cancels.\n");
 unsigned since=sceKernelGetSystemTimeLow();
 while(sceKernelGetSystemTimeLow()-since<2000000u)
  if(buttons()&PSP_CTRL_CIRCLE)return;
 if(!check()){say("Image changed.");return;}
 say("Amber = copying, green = jumping to Linux...\n");
 sceDisplayWaitVblankStart();
 a.arg1=(unsigned)image;a.arg2=sizeof image;a.arg3=tag;
 sceKernelDcacheWritebackInvalidateAll();
 rc=kuKernelCall(enter_linux,&a);
 say("Handoff returned %08X",rc);
}
int main(int argc,char **argv){
 pspDebugScreenInit();pspDebugScreenSetTextColor(0xffffffff);sceCtrlSetSamplingCycle(0);
 say("NUGGET LINUX   /   D9   /   EXPERIMENTAL\n\n");
 run(argc>0?argv[0]:NULL);say("\nPress X to exit.");
 while(buttons()&PSP_CTRL_CROSS){}
 while(!(buttons()&PSP_CTRL_CROSS)){}
 sceKernelExitGame();return 0;
}
