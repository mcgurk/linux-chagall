#include <stdio.h>
#include <string.h>
#include <assert.h>
#define pr_warn_ratelimited(...) ((void)0)
enum source { G4_OFF,G4_PC,G4_WALL,G4_FAULT,G4_OTHER,G4_POWERED,G4_DRY };
#include "original.h"
#include "shadow.h"
#include "f3.h"
#include "h.h"
#include "classify.h"
int main(void)
{
 struct observation x={63,67,0,96,56,4,45,72,0,12,93};
 struct f2_input i={1,1,293,4090312,-312,96,56,0,4,0,1,0,0};
 struct f2_state s={0};
 assert(old_classify(&x)==G4_FAULT && h_classify(&x)==G4_WALL);
 assert(!strcmp(h_mode(&x),"CHGR_OFF_BUCK_ON"));
 assert(!strcmp(h_step(&s,i,1,&x),"HOLD_NEAR_ZERO"));
 assert(!strcmp(f3_baseline(&x,&i,&s),"NO_AC_BASELINE"));
 i.ua=10001; assert(!strcmp(h_step(&s,i,2,&x),"HOLD_POSITIVE_REVIEW"));
 i.ua=-10001; assert(!strcmp(h_step(&s,i,3,&x),"HOLD_NET_DISCHARGE"));
 i.temp=450; assert(!strcmp(h_step(&s,i,4,&x),"WOULD_HOLD_TEMP"));
 i.temp=299; i.valid=0; assert(!strcmp(h_step(&s,i,5,&x),"READ_ERROR"));
 i.valid=1; i.ua=-801718; i.external=0; i.off=1; i.b3=x.b3=x.b=0; x.b2=29;
 assert(h_classify(&x)==G4_OFF);
 assert(!strcmp(h_step(&s,i,6,&x),"NO_INPUT") && s.session);
 assert(!strcmp(h_step(&s,i,9,&x),"NO_INPUT") && !s.session && !s.elapsed);
 assert(!strcmp(h_flow(1,i.ua),"OUT_OF_BATTERY"));
 assert(!strcmp(h_flow(0,0),"UNKNOWN"));
 x.b=67; x.b2=93; x.b3=i.b3=96; i.off=0; i.external=1; i.ua=1718;
 assert(!strcmp(h_step(&s,i,10,&x),"HOLD_NEAR_ZERO") && !s.elapsed);
#define BAD(f,v) do {struct observation y=x; y.f=v; assert(h_classify(&y)==G4_FAULT);}while(0)
 BAD(a,32); BAD(b,65); BAD(byp,8); BAD(c2,1); BAD(b3,0); BAD(b2,-1);
 BAD(b4,49); BAD(b9,12); BAD(c0,20); BAD(bd,-1); BAD(b7,0);
 x.a=32; x.b=65; assert(h_classify(&x)==G4_FAULT);
 x.b7=5; assert(h_classify(&x)==G4_POWERED);
 puts("TEST35H replay PASS");
}
