#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
static FILE *image;
static unsigned writes;
static bool corrupt;
static int raw_read(u32 lba,u8 *b){
 if(fseek(image,512L*lba,SEEK_SET)||fread(b,1,512,image)!=512)return -EIO;
 return 0;
}
static int raw_write(u32 lba,u8 *b){
 writes++;
 if(fseek(image,512L*lba,SEEK_SET)||fwrite(b,1,512,image)!=512)return -EIO;
 if(corrupt){fseek(image,-1,SEEK_CUR);fputc(b[511]^255,image);}
 return 0;
}
#include "street-volume.h"
int main(int argc,char **argv){
 struct volume vol;
 u8 b[512],v[512];u32 i;
 assert(argc==4);
 image=fopen(argv[1],"r+b");assert(image);
 assert(!find_fat(&vol));int err=find_save(&vol);
 printf("FAT%u base=%u sectors=%u save=%u status=%d\n",vol.width*8,vol.start,vol.size,vol.save,err);
 if(!strcmp(argv[2],"reject")){
  assert(err&& !vol.save && save_transfer(&vol,0,b,true)&&!writes);return 0;
 }
 assert(!err&&vol.save);
 assert(save_transfer(&vol,SAVE_SECTORS,b,true)&&!writes);
 assert(save_transfer(&vol,0xffffffff,b,true)&&!writes);
 if(!strcmp(argv[2],"corrupt")){
  corrupt=true; memset(b,0x55,512);
  assert(save_transfer(&vol,120,b,true)==-EIO);return 0;
 }
 if(!strcmp(argv[2],"guard")){
  fseek(image,(vol.save-1)*512L,SEEK_SET);fputc(0,image);
  assert(save_transfer(&vol,50,b,true)&&!writes);return 0;
 }
 FILE *desired=fopen(argv[3],"rb"); assert(desired);
 for(i=0;i<SAVE_SECTORS;i++){
  assert(fread(b,1,512,desired)==512);
  assert(!save_transfer(&vol,i,v,false));
  if(memcmp(b,v,512))assert(!save_transfer(&vol,i,b,true));
 }
 assert(writes);printf("Verified writes: %u\n",writes);fclose(desired);fclose(image);
}
