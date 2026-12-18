#include <assert.h>
#include <stdio.h>
#include <string.h>
#define pr_warn_ratelimited(...) ((void)0)
enum source {G4_OFF,G4_PC,G4_WALL,G4_FAULT,G4_OTHER,G4_POWERED,G4_DRY};
#include "original.h"
#include "r.h"
int main(void){
 struct observation x={63,0,0,0,72,5,45,72,0,12,29};
 assert(r_open(&x,72) && !r_host(&x));
 x.c0=20; assert(r_open(&x,20) && !r_open(&x,72));
 x=(struct observation){32,72,0,96,72,5,45,72,0,12,93};
 assert(!r_host(&x) && !r_open(&x,72));
 x=(struct observation){32,65,8,0,49,5,45,72,0,12,28};
 assert(!r_host(&x) && !r_open(&x,72));
 x.c0=20; assert(!r_host(&x));
 x.byp=0; assert(!r_host(&x));
 x.b3=96; assert(!r_host(&x));
 x.b2=93; assert(r_host(&x));
 for(int v=-1;v<256;v++){
   x.byp=v; assert(r_host(&x)==(v==0)); x.byp=0;
   x.c0=v; assert(r_host(&x)==(v==20)); x.c0=20;
   x.b7=v; assert(r_host(&x)==(v==5)); x.b7=5;
 }
 puts("R guards PASS");
}
