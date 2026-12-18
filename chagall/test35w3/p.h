/* SPDX-License-Identifier: GPL-2.0 */
/* RAM-only one-shot permit, serialized with poll, timeout and notifiers. */
struct p_gate { unsigned int stage; unsigned long long issued; };
static int p_arm(struct p_gate *g,const struct l_ctl *c,const struct i_track *t,
                 unsigned long long ms)
{
    if (g->stage || c->event || c->run.running || c->run.done ||
        t->stable!=12 || ms<t->last || ms-t->last>500) return 0;
    g->issued=ms;
    g->stage=1;
    return 1;
}
static const char *p_poll(struct p_gate *g,struct l_ctl *c,struct m_bus *b,
    unsigned int flags,struct i_track *t,const struct observation *x,
    const struct f2_input *i,const char *real,int device,int config,
    unsigned long long ms,struct n_view v)
{
    const char *s;
    if (c->run.running || c->run.done || c->event)
        return n_poll(c,b,flags,t,x,i,real,device,config,ms,v);
    if (!g->stage) {
        s=i_watch(t,x,i,real,device && config,ms);
        return t->stable==12 ? "AWAIT_PERMIT" : s;
    }
    if (ms<g->issued || ms-g->issued>=750) s="PERMIT_EXPIRED";
    else if (ms<=t->last || ms-t->last>800) s="POLL_GAP";
    else if (g->stage==1) {
        /* Discard a possible in-flight observation for starting. */
        i_watch(t,x,i,real,device && config,ms);
        if (t->stable==12) {
            g->stage=2;
            return "RECHECK";
        }
        s="PERMIT_REVOKED";
    } else {
        s=n_poll(c,b,flags,t,x,i,real,device,config,ms,v);
        if (c->run.running || c->run.done) return s;
        s="PERMIT_REVOKED";
    }
    k_stop(&c->run,s);
    c->via="POLL";
    c->ended=ms;
    t->stable=0;
    return "BLOCKED";
}
