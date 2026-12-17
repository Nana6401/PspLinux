#include <assert.h>
#include <stdio.h>
#include "psp-model.h"
int main(void)
{
 unsigned i;
 for(i=0;i<256;i++){
  int ok=i<5||i==6||i==8||i==10;
  unsigned tag=psp_profile(i,"ms0:/PSP/GAME/NuggetD9/EBOOT.PBP");
  assert(!!tag==ok);
  assert(!!psp_identity(tag)==ok);
  assert(psp_card_enabled(tag)==ok);
  assert(psp_card_enabled(psp_profile(i,"ef0:/"))==(ok && i!=4));
  assert(psp_card_enabled(psp_profile(i,NULL))==(ok && i!=4));
  assert(!!psp_identity(PSP_PROFILE_TAG|i)==(ok||i==132));
 }
 assert(!psp_profile(-1,NULL));
 assert(!psp_card_enabled(4));
 assert(!psp_card_enabled(psp_profile(4,"ms1:/")));
 assert(psp_card_enabled(psp_profile(4,"MS0:/")));
 puts("PASS: model whitelist, invalid tags, Go M2, ef0 and unknown paths");
}
