#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "m.h"
int main(void)
{
    const char *why[]={"TIMEOUT_5S","PM_PREPARE","REBOOT","UNLOAD","NO_INPUT","READ_ERROR","POLL_GAP","GUARD_LOST"};
    unsigned int count=0;
    for(int f=0;f<256;f++) for(int e=0;e<8;e++) {
        struct l_ctl c={0};
        struct m_bus b={0};
        m_update(&c,&b,f,100,0,0,"NO_INPUT",0);
        assert(!b.starts && !c.run.done);
        m_update(&c,&b,f,400,0,1,"HOLD_NEAR_ZERO",0);
        assert(b.starts==1 && !!c.run.running==!(f&15));
        m_update(&c,&b,f,e==0?5400:e==6?1201:700,
                 e>=1 && e<=3?e:0,e==6,e==7?"HOLD_NEAR_ZERO":why[e],e==0);
        assert(c.run.done && !c.run.running && b.stops==1);
        assert(!strcmp(c.run.reason,(f&15)?"MOCK_START_ERROR":why[e]));
        assert(!strcmp(b.phase,((f&0xd0) || ((f&32) && !(f&2)))?"MOCK_STOP_UNCERTAIN":"MOCK_OFF_VERIFIED"));
        assert(b.on==(!(f&2) && !!(f&32)));
        if (b.on) assert(!strcmp(b.phase,"MOCK_STOP_UNCERTAIN"));
        const char *phase=b.phase;
        m_update(&c,&b,0,6000,0,1,"HOLD_NEAR_ZERO",0);
        m_update(&c,&b,0,7000,0,0,"",1);
        m_update(&c,&b,0,8000,1,0,"",0);
        assert(b.starts==1 && b.stops==1 && b.phase==phase && !c.run.running);
        count++;
    }
    printf("TEST35M mock matrix PASS %u\n",count);
}
