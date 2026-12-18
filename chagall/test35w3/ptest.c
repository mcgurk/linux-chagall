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
#include "p.h"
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
 for(int j=0;j<13;j++){
    struct p_gate g={0}; struct l_ctl c={0}; struct i_track t={0};
    struct m_bus b={.span=3};
    unsigned f=j==10?32:j==11?64:j==12?1:0;
#define POLL(ms,d,dev,cfg) p_poll(&g,&c,&b,f,&t,&x,&i,d,dev,cfg,ms,n_feedback(b.on,0))
    assert(!p_arm(&g,&c,&t,0));
    for(int k=1;k<=40;k++){
        POLL(k*250,real,1,1);
        assert(!b.starts);
        if(k<12) assert(!p_arm(&g,&c,&t,k*250));
    }
    assert(!p_arm(&g,&c,&t,10501));
    assert(p_arm(&g,&c,&t,10502)==0);
    POLL(10700,real,1,1);
    assert(p_arm(&g,&c,&t,10701));
    assert(!p_arm(&g,&c,&t,10702));
    POLL(10950,j==1?"NO_INPUT":real,j!=2,j!=3);
    assert(!b.starts);
    if(j>=4 && j<=6) m_update(&c,&b,f,10960,j-3,0,"",0);
    POLL(j==7?11451:11200,j==8?"READ_ERROR":real,1,j!=9);
    if(j>=1 && j<=9){
        assert(c.run.done && !b.starts);
        if(j==7) assert(!strcmp(c.run.reason,"PERMIT_EXPIRED"));
    } else {
        assert(b.starts==1);
        m_update(&c,&b,f,16200,0,0,"",1);
        assert(b.stops==1 && c.run.done);
        if(j==10 || j==11) assert(b.attempts==3 && !strcmp(b.phase,"MOCK_STOP_UNCERTAIN"));
        if(j==12) assert(!strcmp(c.run.reason,"MOCK_START_ERROR"));
    }
    unsigned starts=b.starts;
    for(int k=0;k<25;k++) POLL(17000+k*250,real,1,1);
    assert(b.starts==starts && !p_arm(&g,&c,&t,23000));
 }
 puts("TEST35P permit PASS 13 scenarios");
}
