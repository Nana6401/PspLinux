#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;
typedef uint32_t u32;
#define __iomem
#define BIT(n) (1u<<(n))
#define mb() ((void)0)
static unsigned delays;
#define udelay(x) (delays+=(x))
static u32 rd(uintptr_t);
static void wr(u32,uintptr_t);
#define __raw_readl(p) rd((uintptr_t)(p))
#define __raw_writel(v,p) wr(v,(uintptr_t)(p))
#include "syscon.inc"
static unsigned tx[2],nt,pos,n,active,req,mode,mask;
static u8 packet[16];
static u32 rd(uintptr_t a){
 if(a==0xbe58000c)return (mode==1?0:3)|(active&&pos<n?4:0);
 if(a==0xbe240020)return req&&mode!=2?16:0;
 if(a==0xbe580008){unsigned i=pos;pos+=2;return packet[i]*256+packet[i+1];}
 return 0;
}
static void wr(u32 v,uintptr_t a){
 if(a==0xbe580008){assert(nt<2);tx[nt++]=v;}
 if(a==0xbe580004)active=v==6;
 if(a==0xbe24000c)req=0;
 if(a==0xbe240008){
  assert(active&&nt==2);
  bool key=tx[0]==0x702;
  assert((key&&tx[1]==0xf6ff)||(tx[0]==2&&tx[1]==0xfdff)||(tx[0]==0x3502&&tx[1]==0xc8ff));
  req=1;
  unsigned len=key?7:3;
  packet[0]=1;packet[1]=mode==3?16:len;packet[2]=mode==5?0x80:0;
  packet[3]=~mask;packet[4]=(~mask)>>8;packet[5]=packet[6]=255;
  u8 sum=0;
  for(unsigned i=0;i<len;i++)sum+=packet[i];
  packet[len]=~sum^(mode==4);
  n=len+1;pos=0;
 }
}
int main(void){
 sc_setup();
 for(mode=0;mode<=5;mode++)
  for(mask=0;mask<16384;mask=mode?16384:mask+1)
   for(int key=0;key<=1;key++){
    nt=delays=0;
    int result=sc_request(key?SC_KEYS:SC_NOP);
    assert(result==(mode?-(int)mode:(key?(int)mask:0)));
    assert(!req&&!active&&delays<=5000);
   }
 mode=0;nt=0;assert(sc_request(SC_STANDBY)==0 && tx[0]==0x3502 && tx[1]==0xc8ff);
 puts("PASS: NOP and key packets, 16384 masks, FIFO, timeout, length, checksum, busy, cleanup");
}
