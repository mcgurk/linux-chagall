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
#include "i.h"
int main(void)
{
 struct observation x={63,0,0,0,56,4,45,72,0,12,29};
 struct f2_input i={1,1,299,3843281,-830781,0,56,0,4,0,0,1,0};
 struct f2_state s={0};
 struct i_track p={0};
 unsigned long long ms=1000;
 const char *d;
 assert(old_classify(&x)==G4_FAULT && h_classify(&x)==G4_OFF);
 assert(!strcmp(h_mode(&x),"CHGR_OFF_BUCK_ON"));
 assert(!strcmp(h_flow(1,0),"NEAR_ZERO"));
 assert(!strcmp(h_step(&s,i,1,&x),"NO_INPUT"));
 assert(!strcmp(f3_baseline(&x,&i,&s),"NO_AC_BASELINE"));
 for(int k=0;k<4;k++){
    x.b=k==1?0:72; x.b2=93; x.b3=96;
    assert(i_transient(&x,G4_OFF));
    assert(!i_transient(&x,G4_OTHER) && h_classify(&x)==G4_FAULT);
    assert(!i_transient(&x,G4_WALL));
#define BAD(f,v) do {struct observation y=x; y.f=v; assert(!i_transient(&y,G4_OFF));}while(0)
    BAD(byp,8); BAD(a,32); BAD(b,65); BAD(b3,0); BAD(b2,-1);
    BAD(b4,49); BAD(b9,12); BAD(c0,20); BAD(bd,-1); BAD(c2,1); BAD(b7,5);
    x.b=67; i.b3=96; i.off=0; i.external=1; i.uv=4067656; i.ua=0;
    assert(h_classify(&x)==G4_WALL);
    for(int n=1;n<=12;n++){
       ms+=280;
       d=h_step(&s,i,ms/1000,&x);
       assert(!strcmp(i_watch(&p,&x,&i,d,1,ms),n==12?"WOULD_RESUME":"QUALIFYING"));
    }
    {
        struct observation y=x;
        y.b2=29; y.b3=0;
        assert(i_transient(&y,G4_WALL));
        assert(!i_transient(&y,G4_OFF) && !i_transient(&y,G4_OTHER));
        assert(h_classify(&y)==G4_FAULT);
        assert(!strcmp(i_watch(&p,&y,&i,"INPUT_REMOVAL_PENDING",0,ms),"BLOCKED"));
        assert(!p.stable);
        y.byp=8; assert(!i_transient(&y,G4_WALL));
        y.byp=0; y.b2=-1; assert(!i_transient(&y,G4_WALL));
        y.b2=29; y.b7=5; assert(!i_transient(&y,G4_WALL));
        y.b7=4; y.c2=1; assert(!i_transient(&y,G4_WALL));
        assert(!strcmp(i_watch(&p,&x,&i,d,1,ms),"QUALIFYING"));
    }
    ms+=801;
    assert(!strcmp(i_watch(&p,&x,&i,d,1,ms),"QUALIFYING"));
    assert(!strcmp(i_watch(&p,&x,&i,d,0,ms),"BLOCKED"));
    i.ua=-20000;
    assert(!strcmp(i_watch(&p,&x,&i,d,1,ms),"BLOCKED"));
    x.b=x.b3=i.b3=0; x.b2=29; i.off=1; i.external=0;
    for(int j=0;j<5;j++){ms+=1000; assert(!strcmp(h_step(&s,i,ms/1000,&x),"NO_INPUT"));}
    assert(!s.elapsed && h_classify(&x)==G4_OFF);
 }

 {
    struct observation x={63,0,0,0,72,4,45,72,0,12,29};
    struct f2_input i={1,1,295,3622656,-871875,0,72,0,4,0,0,1,0};
    struct f2_state s={0};
    struct i_track t={0};
    assert(h_classify(&x)==G4_OFF);
    assert(!strcmp(h_step(&s,i,10,&x),"NO_INPUT"));
    assert(!strcmp(h_mode(&x),"CHGR_OFF_BUCK_ON"));
    for(int v=0;v<256;v++){
        x.b4=v;
        assert(!!h_known(&x)==(v==56 || v==72));
    }
    x.b4=72; x.b2=-1; assert(h_classify(&x)==G4_FAULT);
    x.b2=29; x.byp=8; assert(h_classify(&x)==G4_FAULT);
    x.byp=0; x.b=67; x.b2=93; x.b3=i.b3=96;
    i.off=0; i.external=1; i.ua=0; i.uv=3900000;
    assert(h_classify(&x)==G4_FAULT);
    for(int j=1;j<=15;j++)
        assert(!strcmp(i_watch(&t,&x,&i,"HOLD_NEAR_ZERO",1,j*280),"BLOCKED"));
 }

 {
    struct observation x={63,72,0,96,72,4,45,72,0,12,93};
    assert(i_transient(&x,G4_OFF) && !i_transient(&x,G4_OTHER));
    assert(!h_known(&x));
    x.byp=8; assert(!i_transient(&x,G4_OFF));
    x.byp=0; x.b=67; assert(i_transient(&x,G4_OFF));
    assert(!i_transient(&x,G4_OTHER) && !h_known(&x));
    assert(h_classify(&x)==G4_FAULT);
    x.byp=8; assert(!i_transient(&x,G4_OFF)); x.byp=0;
    x.b=0;
    assert(i_transient(&x,G4_OFF));
    assert(!i_transient(&x,G4_OTHER) && h_classify(&x)==G4_FAULT);
    assert(!i_transient(&x,G4_WALL) && !i_transient(&x,G4_FAULT));
    assert(!h_known(&x));
    struct i_track t={.stable=11,.last=1000};
    struct f2_input in={1,1,300,3800000,0,96,72,0,4,0,1,0,0};
    assert(!strcmp(i_watch(&t,&x,&in,"INPUT_SETTLING",1,1280),"BLOCKED"));
    assert(t.stable==0);
    for(int b=0;b<256;b++) for(int v=0;v<256;v++){
        x.b=b; x.b4=v;
        int expected=((b==0 || b==72) && (v==56 || v==72)) ||
                      (b==67 && v==72);
        assert(!!i_transient(&x,G4_OFF)==expected);
        assert(!i_transient(&x,G4_OTHER));
    }
    x.b=0; x.b4=72;
    BAD(byp,8); BAD(a,32); BAD(b3,0); BAD(b2,-1); BAD(b9,12);
    BAD(c0,20); BAD(bd,-1); BAD(c2,1); BAD(b7,5);
 }
 puts("TEST35O2 transition PASS 65536 S2/B4 pairs");
}
