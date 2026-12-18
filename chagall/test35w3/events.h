/* SPDX-License-Identifier: GPL-2.0 */
#include <linux/suspend.h>
#include <linux/reboot.h>
#include "m.h"
#include "n.h"
#include "p.h"
#include <linux/errno.h>
#include "q.h"
static struct q_stats stats_q;
static bool mock_veto;
module_param(mock_veto,bool,0400);
MODULE_PARM_DESC(mock_veto,"Opt-in suspend veto on uncertain RAM stop until unload");
static struct p_gate permit_p;
static struct m_bus mock_m={.phase="IDLE"};
static unsigned int mock_fault;
static unsigned int mock_span=3;
module_param(mock_span,uint,0400);
MODULE_PARM_DESC(mock_span,"RAM stop fault injection on first 1, 2 or all 3 attempts");
module_param(mock_fault,uint,0400);
MODULE_PARM_DESC(mock_fault,"RAM simulation fault mask only, 0..255");
static DEFINE_MUTEX(l_lock);
static struct l_ctl ctl_l={.run={.reason="WAITING"},.via="NONE"};
#define sim_k (ctl_l.run)
static unsigned long long l_now(void)
{
    return ktime_to_ms(ktime_get_boottime());
}
static int p_set(const char *val,const struct kernel_param *kp)
{
    int ok;
    if (!val || !sysfs_streq(val,"ARM_ONCE")) return -EINVAL;
    mutex_lock(&l_lock);
    ok=p_arm(&permit_p,&ctl_l,&tracker,l_now());
    mutex_unlock(&l_lock);
    return ok ? 0 : -EAGAIN;
}
static const struct kernel_param_ops p_ops={.set=p_set};
module_param_cb(permit,&p_ops,NULL,0200);
MODULE_PARM_DESC(permit,"ARM_ONCE for one RAM simulation after stable AC");
static void l_expire(struct work_struct *work);
static DECLARE_DELAYED_WORK(l_deadline,l_expire);
static void l_expire(struct work_struct *work)
{
    unsigned long long now;
    mutex_lock(&l_lock);
    now=l_now();
    if (sim_k.running) {
        m_update(&ctl_l,&mock_m,mock_fault,now,0,0,"",1);
        if (sim_k.running)
            mod_delayed_work(system_highpri_wq,&l_deadline,msecs_to_jiffies(10));
    }
    mutex_unlock(&l_lock);
}
static void s_stop(void);
static int q_notify(int event,int suspend_prepare)
{
    int err;
    mutex_lock(&l_lock);
    s_stop();
    err=q_event(&stats_q,&ctl_l,&mock_m,mock_fault,l_now(),event,
                suspend_prepare,mock_veto);
    if (suspend_prepare && s_uncertain) err=-EIO;
    pr_info("TEST35W3 event=%d suspend=%d result=%s phase=%s err=%d vetoes=%u\n",
            event,suspend_prepare,sim_k.reason,mock_m.phase,err,stats_q.vetoes);
    mutex_unlock(&l_lock);
    return err ? notifier_from_errno(err) : NOTIFY_DONE;
}
static int l_event(int event)
{
    return q_notify(event,0);
}
static int k_pm_event(struct notifier_block *nb,unsigned long what,void *arg)
{
    if (what==PM_SUSPEND_PREPARE || what==PM_HIBERNATION_PREPARE ||
        what==PM_RESTORE_PREPARE) return q_notify(1,what==PM_SUSPEND_PREPARE);
    return NOTIFY_DONE;
}
static int k_reboot_event(struct notifier_block *nb,unsigned long what,void *arg)
{
    return l_event(2);
}
static struct notifier_block pm_k={ .notifier_call=k_pm_event };
static struct notifier_block reboot_k={ .notifier_call=k_reboot_event };
static int l_read(char *buf,const struct kernel_param *kp)
{
    int n;
    struct n_view v;
    unsigned long long ms;
    mutex_lock(&l_lock);
    ms=l_now();
    v=n_feedback(mock_m.on,ms-sim_k.began);
    n=scnprintf(buf,PAGE_SIZE,
        "pm_latch=%d sim_running=%u sim_done=%u sim_result=%s via=%s began_ms=%llu ended_ms=%llu now_ms=%llu mock_phase=%s mock_starts=%u mock_stops=%u mock_on=%u model_b7=%d model_b4=%d model_ua=%d mock_attempts=%u mock_span=%u permit_state=%s permit_ms=%llu mock_veto=%d suspend_checks=%u suspend_vetoes=%u suspend_errno=%d mock_fault=%u\n",
        ctl_l.event,sim_k.running,sim_k.done,sim_k.reason,ctl_l.via,
        sim_k.began,ctl_l.ended,l_now(),mock_m.phase,mock_m.starts,mock_m.stops,mock_m.on,v.b7,v.b4,v.ua,mock_m.attempts,mock_span,sim_k.done?"CLOSED":sim_k.running?"USED":!permit_p.stage?"DISARMED":ms-permit_p.issued>=750?"EXPIRED":permit_p.stage==1?"ARMED":"RECHECK",permit_p.issued,mock_veto,stats_q.checks,stats_q.vetoes,stats_q.last_error,mock_fault);
    mutex_unlock(&l_lock);
    return n;
}
static const struct kernel_param_ops l_ops={.get=l_read};
module_param_cb(window,&l_ops,NULL,0444);
MODULE_PARM_DESC(window,"Live simulation state, boottime milliseconds");
