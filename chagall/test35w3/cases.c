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
    struct observation x={63,67,0,96,50,5,45,72,0,12,93};
    struct f2_input in={1,1,295,4347656,909687,96,50,0,5,0,1,0,0};
    struct f2_state st={0};
    assert(old_classify(&x)==G4_WALL);
    assert(h_classify(&x)==G4_WALL); assert(!strcmp(h_mode(&x),"CHGR_ON")); assert(!strcmp(h_flow(1,0),"NEAR_ZERO")); assert(!strcmp(h_step(&st,in,1,&x),"NET_NONNEGATIVE"));
    assert(!strcmp(f2_step(&st,in,1),"NET_NONNEGATIVE"));
    assert(!strcmp(f3_baseline(&x,&in,&st),"AC_NET_POSITIVE"));
    x.c0=20; in.ua=-285000;
    assert(!strcmp(f3_baseline(&x,&in,&st),"AC_NO_NET_CHARGE"));
    x.b7=in.mode=4;
    assert(old_classify(&x)==G4_FAULT && classify_mode(&x,0)==G4_FAULT);
    assert(!strcmp(f2_step(&st,in,2),"PMIC_REVIEW"));
    assert(classify_mode(&x,1)==G4_WALL);
    assert(!strcmp(f3_step(&st,in,3,f3_expected(&x,1)),"HOLD_OBSERVED_CHECK_CURRENT"));
    in.temp=450;
    assert(!strcmp(f3_step(&st,in,4,1),"WOULD_HOLD_TEMP"));
    in.temp=290; in.valid=0;
    assert(!strcmp(f3_step(&st,in,5,1),"READ_ERROR"));
    for(int k=-1;k<=255;k++){
        x.b7=k;
        assert(classify_mode(&x,0)==old_classify(&x));
        assert((classify_mode(&x,1)==G4_WALL)==(k==4||k==5));
    }
    x.b7=4;
#define BAD(field,v) do { struct observation y=x; y.field=v; assert(classify_mode(&y,1)==G4_FAULT); } while(0)
    BAD(byp,8); BAD(c2,1); BAD(b3,0); BAD(b3,64); BAD(b2,-1);
    BAD(b4,-1); BAD(b9,-1); BAD(c0,-1); BAD(bd,-1); BAD(b,65);
    x.a=32; x.b=65;
    assert(classify_mode(&x,1)==G4_FAULT);
    x.b7=5; assert(classify_mode(&x,0)==G4_POWERED);
    puts("TEST35F3 replay PASS");
}
