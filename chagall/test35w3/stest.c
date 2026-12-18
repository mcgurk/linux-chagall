#include <assert.h>
#include <stdio.h>
#include "s.h"
int main(void){
 int c=20;
 for(int t=0;t<=22000;t+=250){
   c=s_next(c,t,250,1);
   assert(c==(t<3000||t>=22000?20:t<6000?24:t<9000?28:t<12000?32:36));
   assert(s_next(c,t,250,0)==20 && s_next(c,t,801,1)==20);
 }
 puts("S ramp, timeout, lost guard and gap PASS");
}
