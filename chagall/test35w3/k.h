/* SPDX-License-Identifier: GPL-2.0 */
/* Virtual window only. Hardware must stay in the measured AC hold state. */
struct k_run {
    unsigned long long last, began;
    unsigned int running, done;
    const char *reason;
};
static void k_stop(struct k_run *r,const char *why)
{
    r->running=0;
    r->done=1;
    r->reason=why;
}
static void k_tick(struct k_run *r,unsigned long long now,int event,
                   int eligible,const char *decision)
{
    if (r->done) return;
    if (event) { k_stop(r,event==1?"PM_PREPARE":"REBOOT"); return; }
    if (!r->running) {
        if (!eligible) return;
        r->began=r->last=now;
        r->running=1;
        r->reason="VIRTUAL_WINDOW";
        return;
    }
    if (now<=r->last || now-r->last>800) { k_stop(r,"POLL_GAP"); return; }
    r->last=now;
    if (!eligible) {
        k_stop(r,strcmp(decision,"HOLD_NEAR_ZERO")?decision:"GUARD_LOST");
        return;
    }
    if (now-r->began>=5000) k_stop(r,"TIMEOUT_5S");
}
