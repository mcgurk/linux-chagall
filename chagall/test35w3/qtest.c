/* SPDX-License-Identifier: GPL-2.0 */
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <errno.h>
#include "m.h"
#include "q.h"
int main(void)
{
 unsigned count=0;
 for(unsigned f=0;f<256;f++) for(unsigned span=1;span<=3;span++)
 for(int enabled=0;enabled<2;enabled++) for(int prior=0;prior<3;prior++){
    struct q_stats q={0};
    struct l_ctl c={.run={.reason="WAITING"},.via="NONE"};
    struct m_bus b={.span=span,.phase="IDLE"};
    if(prior!=2) m_update(&c,&b,f,100,0,1,"HOLD_NEAR_ZERO",0);
    if(prior==1) m_update(&c,&b,f,5100,0,0,"",1);
    int err=q_event(&q,&c,&b,f,5300,1,1,enabled);
    int bad=prior!=2 && span==3 && ((f&208) || ((f&32) && !(f&2)));
    assert(err==(enabled && bad ? -EIO : 0));
    assert(q.checks==1 && q.vetoes==(unsigned)!!err && q.last_error==err);
    assert(c.run.done && !c.run.running && c.event==1);
    assert(!strcmp(c.run.reason,prior==2?"PM_PREPARE":(f&15)?"MOCK_START_ERROR":
                   prior?"TIMEOUT_5S":"PM_PREPARE"));
    assert(b.starts==(unsigned)(prior!=2) && b.stops==b.starts);
    unsigned attempts=b.attempts;
    assert(q_event(&q,&c,&b,f,5400,1,1,enabled)==err);
    assert(q.checks==2 && q.vetoes==2u*!!err);
    for(int e=1;e<=3;e++) assert(!q_event(&q,&c,&b,f,5500+e,e,0,enabled));
    assert(q.checks==2 && b.attempts==attempts && b.starts==b.stops);
    count++;
 }
 printf("TEST35Q suspend policy PASS %u cases\n",count);
}
