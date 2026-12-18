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
#include "m.h"
#include "n.h"
int main(void)
{
 struct observation x={63,67,0,96,56,4,45,72,0,12,93};
 struct f2_input i={1,1,300,3800000,0,96,56,0,4,0,1,0,0};
 struct f2_state s={0};
 const char *real=h_step(&s,i,1,&x);
 assert(!strcmp(real,"HOLD_NEAR_ZERO") && h_classify(&x)==G4_WALL);
 assert(old_classify(&x)==G4_FAULT);
 assert(!strcmp(h_flow(1,i.ua),"NEAR_ZERO") && !strcmp(h_mode(&x),"CHGR_OFF_BUCK_ON"));
 assert(!strcmp(f3_baseline(&x,&i,&s),"NO_AC_BASELINE"));
 assert(!i_transient(&x,G4_OFF));
 assert(n_config(48,63,217,4) && !n_config(48,32,217,4) && !n_config(-1,63,217,4));
 assert(n_feedback(1,2499).b4==49 && n_feedback(1,2500).b4==50);
 assert(n_feedback(1,2499).ua==950000 && n_feedback(1,2500).ua==800000);
 for(int j=0;j<256;j++){
    struct n_view v={5,j,950000};
    assert((!strcmp(n_check(&x,&i,real,1,1,v),"MODEL_CHARGING"))==(j==49 || j==50));
 }
 const char *why[]={"TIMEOUT_5S","MODEL_FULL","MODEL_MODE","MODEL_CURRENT","CONFIG_CHANGED",
 "NO_INPUT","READ_ERROR","REAL_GUARD_LOST","PM_PREPARE","REBOOT","UNLOAD","POLL_GAP","TIMEOUT_5S"};
 unsigned count=0;
 for(unsigned span=1;span<=3;span++) for(unsigned f=0;f<256;f++) for(int e=0;e<13;e++){
    struct l_ctl c={0}; struct m_bus b={.span=span}; struct i_track t={0};
    for(int j=1;j<=12;j++){
        n_poll(&c,&b,f,&t,&x,&i,real,1,1,250*j,n_feedback(0,0));
        if(j<12) assert(!b.starts);
    }
    assert(b.starts==1 && !!c.run.running==!(f&15));
    for(int j=1;j<20;j++){
        struct n_view v=n_feedback(b.on,j*250);
        n_poll(&c,&b,f,&t,&x,&i,real,1,1,3000+j*250,v);
        if(!(f&15)) assert(c.run.running && !b.stops && b.on);
    }
    struct n_view v=n_feedback(b.on,4800);
    if(e==1) v.b4=51;
    if(e==2) v.b7=4;
    if(e==3) v.ua=0;
    if(e>=8 && e<=10) m_update(&c,&b,f,7800,e-7,0,"",0);
    else if(e==12) m_update(&c,&b,f,8000,0,0,"",1);
    else n_poll(&c,&b,f,&t,&x,&i,e==5||e==6?why[e]:real,e!=7,e!=4,
                e==0?8000:e==11?8600:7800,v);
    assert(c.run.done && !c.run.running && !strcmp(c.run.reason,(f&15)?"MOCK_START_ERROR":why[e]));
    int stuck=!(f&2) && (f&32);
    int fail=(f&208) || stuck;
    unsigned attempts=!fail?1:span==1?2:3;
    int uncertain=fail && span==3;
    const char *phase=uncertain?"MOCK_STOP_UNCERTAIN":
                       fail?"MOCK_OFF_RECOVERED":"MOCK_OFF_VERIFIED";
    assert(b.stops==1 && b.attempts==attempts && b.on==(unsigned)(stuck && uncertain));
    assert(!strcmp(b.phase,phase));
    const char *reason=c.run.reason;
    unsigned long long ended=c.ended;
    for(int j=1;j<=15;j++) n_poll(&c,&b,0,&t,&x,&i,real,1,1,9000+j*250,v);
    for(int j=0;j<=3;j++) m_update(&c,&b,0,14000+j,j,0,"",!j);
    assert(b.starts==1 && b.stops==1 && !t.stable && b.attempts==attempts);
    assert(!strcmp(b.phase,phase) && c.run.reason==reason && c.ended==ended);
    assert(b.on==(unsigned)(stuck && uncertain));
    count++;
 }
 printf("TEST35O recovery PASS %u paths, 256 B4 codes\n",count);
}
