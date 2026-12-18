#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "k.h"
int main(void)
{
 const char *why[]={"TIMEOUT_5S","PM_PREPARE","REBOOT","READ_ERROR",
   "INPUT_REMOVAL_PENDING","NO_INPUT","WOULD_HOLD_TEMP","VOLTAGE_REVIEW",
   "GUARD_LOST","POLL_GAP","HOLD_POSITIVE_REVIEW","PMIC_REVIEW"};
 for(unsigned int n=0;n<sizeof(why)/sizeof(*why);n++){
   struct k_run r={0};
   k_tick(&r,100,0,0,"NO_INPUT"); assert(!r.running && !r.done);
   k_tick(&r,400,0,1,"HOLD_NEAR_ZERO"); assert(r.running);
   if(!n){
     for(int t=650;t<5400;t+=250) {k_tick(&r,t,0,1,"HOLD_NEAR_ZERO");assert(r.running);}
     k_tick(&r,5400,0,1,"HOLD_NEAR_ZERO");
   } else k_tick(&r,n==9?1201:700,n<=2?n:0,n<=2||n==9,n==8?"HOLD_NEAR_ZERO":why[n]);
   k_tick(&r,6000,0,1,"HOLD_NEAR_ZERO");
   assert(r.done && !r.running && !strcmp(r.reason,why[n]));
 }

 struct k_run z={0};
 k_tick(&z,100,0,1,"HOLD_NEAR_ZERO");
 k_tick(&z,5200,1,0,"SAMPLE_GAP");
 assert(z.done && !z.running && !strcmp(z.reason,"PM_PREPARE"));
 k_tick(&z,5400,0,1,"HOLD_NEAR_ZERO");
 assert(z.done && !z.running && !strcmp(z.reason,"PM_PREPARE"));
 puts("TEST35K2 PM priority PASS");
}
