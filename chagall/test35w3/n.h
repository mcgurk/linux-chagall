/* SPDX-License-Identifier: GPL-2.0 */
/* Virtual feedback only. Never substitute these fields in real telemetry. */
struct n_view { int b7,b4,ua; };
static struct n_view n_feedback(unsigned int on,unsigned long long elapsed)
{
    if (!on) return (struct n_view){4,56,0};
    if (elapsed<2500) return (struct n_view){5,49,950000};
    return (struct n_view){5,50,800000};
}
static int n_config(int b8,int ba,int bb,int c3)
{
    return b8==0x30 && ba==0x3f && bb==0xd9 && c3==4;
}
static const char *n_check(const struct observation *x,const struct f2_input *i,
             const char *real,int device,int config,struct n_view v)
{
    if (strcmp(real,"HOLD_NEAR_ZERO")) return real;
    if (!config) return "CONFIG_CHANGED";
    if (!device || !h_known(x) || x->b!=67 || !i->valid || !i->battery_ok ||
        !i->external || i->off || i->temp<200 || i->temp>350 ||
        i->uv<3700000 || i->uv>4150000 || i->ua < -10000 || i->ua>10000)
        return "REAL_GUARD_LOST";
    if (v.b7!=5) return "MODEL_MODE";
    if (v.b4==51 || v.b4==52) return "MODEL_FULL";
    if (v.b4!=49 && v.b4!=50) return "MODEL_STATE";
    if (v.ua<=0 || v.ua>1800000) return "MODEL_CURRENT";
    return "MODEL_CHARGING";
}
static const char *n_poll(struct l_ctl *c,struct m_bus *b,unsigned int flags,
    struct i_track *track,const struct observation *x,const struct f2_input *i,
    const char *real,int device,int config,unsigned long long ms,struct n_view v)
{
    const char *status="BLOCKED", *why=real;
    int ok=0;
    if (!c->run.done && !c->event) {
        if (c->run.running) {
            why=n_check(x,i,real,device,config,v);
            ok=!strcmp(why,"MODEL_CHARGING");
            status="ACTIVE";
        } else {
            status=i_watch(track,x,i,real,device && config,ms);
            ok=!strcmp(status,"WOULD_RESUME");
        }
    }
    m_update(c,b,flags,ms,0,ok,why,0);
    if (c->run.done) {
        track->stable=0;
        return "BLOCKED";
    }
    return c->run.running?"ACTIVE":status;
}
