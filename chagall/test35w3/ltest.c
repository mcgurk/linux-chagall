#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "l.h"
int main(void)
{
 for(int event=0;event<=2;event++){
    struct l_ctl c={0};
    l_update(&c,100,0,1,"HOLD_NEAR_ZERO",0);
    assert(c.run.running);
    l_update(&c,5099,0,0,"",1);
    assert(c.run.running);
    if(event) l_update(&c,5100,event,0,"SAMPLE_GAP",0);
    l_update(&c,5100,0,0,"",1);
    l_update(&c,5200,1,0,"",0);
    l_update(&c,5300,0,1,"HOLD_NEAR_ZERO",0);
    assert(c.run.done && !c.run.running && c.ended==5100);
    assert(!strcmp(c.via,event?"NOTIFIER":"DELAYED_WORK"));
    assert(!strcmp(c.run.reason,event==1?"PM_PREPARE":event==2?"REBOOT":"TIMEOUT_5S"));
 }
 puts("TEST35L serialized events PASS");
}
