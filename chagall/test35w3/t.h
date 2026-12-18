// SPDX-License-Identifier: GPL-2.0
/* Executed with l_lock held. Only increases from the poller. */
struct t_run {
    int cap, stable, failures;
    unsigned long long since, last, absent;
    const char *phase, *reason;
    bool watch, locked;
};
static struct t_run tr={.phase="IDLE",.reason="NONE"};
static int t_max(void) { return calibrate ? 36 : (int)ceiling_ma/25; }
static void s_deadline_fn(struct work_struct *work);
static DECLARE_DELAYED_WORK(s_deadline,s_deadline_fn);

static void t_clear(void)
{
    tr=(struct t_run){.cap=t_max(),.phase="IDLE",.reason="NONE"};
}

/* Fallback is downward only. Do not overwrite an unexpected C0 owner. */
static bool t_restore(void)
{
    int j,c;
    tr.watch=false;
    tr.last=tr.since=0;
    for (j=0;j<3;j++) {
        c=rd(pmic,0xc0);
        if (c==20) goto ok;
        if (c<0) continue;
        if (c!=READ_ONCE(s_code) || c<20 || c>36) break;
        write_count++;
        if (!i2c_smbus_write_byte_data(pmic,0xc0,20) &&
            rd(pmic,0xc0)==20) goto ok;
    }
    WRITE_ONCE(s_uncertain,true);
    tr.locked=true;
    tr.phase="UNCERTAIN";
    pr_err("TEST35T cannot verify C0=20, disconnect adapter\n");
    return false;
ok:
    WRITE_ONCE(s_code,20);
    WRITE_ONCE(s_uncertain,false);
    return true;
}
static void t_end(const char *why)
{
    tr.locked=true;
    tr.phase="BASE_ONLY";
    tr.reason=why;
    if (s_code!=20 || s_uncertain) t_restore();
    tr.watch=false;
    tr.last=tr.since=0;
}
static void s_stop(void)
{
    t_end("PM_OR_EXIT");
}
static void s_deadline_fn(struct work_struct *work)
{
    unsigned long long ms;
    (void)work;
    mutex_lock(&l_lock);
    ms=l_now();
    if (tr.watch) {
        if (ms<tr.last || ms-tr.last>=800) t_end("POLL_STALL");
        else mod_delayed_work(system_highpri_wq,&s_deadline,
                              msecs_to_jiffies(800-(ms-tr.last)));
    }
    mutex_unlock(&l_lock);
}
static bool t_powered(const struct observation *x)
{
    return s_host(x) && (x->b4==49 || x->b4==50) &&
           x->b2==93 && x->b3==96;
}
static bool t_role(void)
{
    return active_host && !blocked && !pending_restore && touched &&
           controls(9,0x36) && usb_role_switch_get_role(sw)==USB_ROLE_HOST;
}
static void s_tick(const struct observation *x,const struct f2_input *i,int cfg)
{
    unsigned long long ms=l_now();
    int next,rc,old=s_code;
    bool clean,weak;
    struct observation fresh;
    if (ctl_l.event || s_uncertain) return;
    if (!tr.cap) t_clear();
    if (tr.last && (ms<=tr.last || ms-tr.last>=800)) {
        tr.absent=0;
        t_end("POLL_GAP");
        return;
    }
    if (tr.absent && (ms<=tr.absent || !tr.last || ms-tr.last>=800))
        tr.absent=0;
    tr.last=ms;
    if (!active_host && !blocked && !pending_restore && !touched &&
        cfg && i->valid && r_open(x,20) && s_code==20 &&
        usb_role_switch_get_role(sw)==USB_ROLE_DEVICE) {
        if (!tr.absent) tr.absent=ms;
        if (ms-tr.absent>=3000) t_clear();
        return;
    }
    tr.absent=0;
    if (tr.locked) return;
    if (!active_host && old==20) {
        tr.since=0;
        return;
    }
    clean=cfg && i->valid && i->battery_ok && i->temp>=200 && i->temp<=350 &&
          i->uv>=3500000 && i->uv<=4150000 && i->ua<=1000000 &&
          shadow.elapsed<36000 && !shadow.gap && x->c0==old && t_role();
    if (!clean) { t_end("GUARD"); return; }
    /* Only the observed other/UVLO path can recover automatically.
     * BYP, invalid reads, OVLO, or unexpected signatures keep the OTG fault path. */
    weak=r_base(x) && x->a==32 && x->b==65 &&
         (x->b3==0 || x->b3==32) && x->b2==28 &&
         (x->b4==49 || x->b4==50);
    if (!t_powered(x)) {
        if (weak && old>20 && tr.stable>=20 && !tr.failures) {
            tr.failures++;
            tr.cap=tr.stable-2;
            if (tr.cap<20) tr.cap=20;
            tr.stable=0;
            tr.phase="BACKOFF";
            tr.reason="INPUT_LOST";
            pr_info("TEST35T lost input at %d mA, cap %d mA\n",old*25,tr.cap*25);
            t_restore();
        } else {
            if (weak || x->byp==8) tr.failures++;
            t_end(weak?"REPEATED_OR_BASE_LOSS":"GUARD_LOST");
        }
        return;
    }
    if (!tr.since) {
        tr.since=ms;
        tr.phase="QUALIFY";
    }
    if (old>20) {
        tr.watch=true;
        mod_delayed_work(system_highpri_wq,&s_deadline,msecs_to_jiffies(800));
    }
    if (ms-tr.since < (tr.failures && old==20 ? 6000ULL : 4000ULL)) return;
    tr.stable=old;
    if (old>=tr.cap) { tr.phase="HOLD"; return; }
    next=old+(old<32?4:1);
    if (next>tr.cap) next=tr.cap;
    observe(&fresh);
    if (!t_powered(&fresh) || fresh.b4!=x->b4 || !r_config_ok() ||
        !t_role() || l_now()-ms>200) { t_end("RECHECK"); return; }
    write_count++;
    WRITE_ONCE(s_code,next); /* retain attempted value even if write reports failure */
    rc=i2c_smbus_write_byte_data(pmic,0xc0,next);
    if (rc || rd(pmic,0xc0)!=next) { t_end("WRITE_VERIFY"); return; }
    tr.since=l_now();
    tr.phase="RAMP";
    tr.watch=true;
    mod_delayed_work(system_highpri_wq,&s_deadline,msecs_to_jiffies(800));
    pr_info("TEST35T verified %d mA\n",next*25);
}
