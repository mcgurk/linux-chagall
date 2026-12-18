// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/mm.h>
#include <linux/i2c.h>
#include <linux/power_supply.h>
#include <linux/workqueue.h>
#include <linux/string.h>

#include <linux/usb/role.h>
#include <linux/of.h>
#include <linux/delay.h>

enum source { G4_OFF, G4_PC, G4_WALL, G4_FAULT, G4_OTHER, G4_POWERED, G4_DRY };
static const char * const names[] = {
	"open", "pc", "ac", "fault", "other", "powered-otg", "dry-otg"
};
static DEFINE_MUTEX(report_lock);
static char report[192] = "initializing";
static int read_report(char *buf, const struct kernel_param *kp)
{
	int n;

	mutex_lock(&report_lock);
	n = scnprintf(buf, PAGE_SIZE, "%s\n", report);
	mutex_unlock(&report_lock);
	return n;
}
static const struct kernel_param_ops report_ops = { .get = read_report };
module_param_cb(status, &report_ops, NULL, 0444);
MODULE_PARM_DESC(status, "Last completed OTG poll");
static enum source state;
static struct i2c_client *muic, *pmic;
static struct power_supply *usb, *ac;
static char *targets[] = { "max170xx_battery" };
static const enum power_supply_property props[] = { POWER_SUPPLY_PROP_ONLINE };

static int online(struct power_supply *psy, enum power_supply_property p,
                  union power_supply_propval *v)
{
	enum source s = READ_ONCE(state);

	if (p != POWER_SUPPLY_PROP_ONLINE)
		return -EINVAL;
	if (s == G4_FAULT)
		return -ENODATA;
	v->intval = psy->desc->type == POWER_SUPPLY_TYPE_USB ? (s == G4_PC || s == G4_POWERED) : s == G4_WALL;
	return 0;
}

static const struct power_supply_desc usb_desc = {
	.name = "chagall_usb", .type = POWER_SUPPLY_TYPE_USB,
	.properties = props, .num_properties = ARRAY_SIZE(props),
	.get_property = online,
};
static const struct power_supply_desc ac_desc = {
	.name = "chagall_ac", .type = POWER_SUPPLY_TYPE_MAINS,
	.properties = props, .num_properties = ARRAY_SIZE(props),
	.get_property = online,
};

static struct usb_role_switch *sw;
static bool active_host, pending_restore, blocked, touched;
static unsigned int hits, starts, restores, faults;
static void publish_status(enum source s)
{
	enum usb_role r = usb_role_switch_get_role(sw);
	const char *role_name = r == USB_ROLE_DEVICE ? "device" :
				r == USB_ROLE_HOST ? "host" : "none";

	mutex_lock(&report_lock);
	scnprintf(report, sizeof(report),
		  "cable=%s role=%s active=%u blocked=%u restoring=%u starts=%u restores=%u faults=%u",
		  names[s], role_name, active_host, blocked, pending_restore,
		  starts, restores, faults);
	mutex_unlock(&report_lock);
}

static int rd(struct i2c_client *c, u8 r)
{
	return i2c_smbus_read_byte_data(c, r);
}


static char charger_report[1536] = "initializing";
static unsigned int charger_samples;
static unsigned int charger_errors;
static int read_charger_report(char *buf,
                               const struct kernel_param *kp)
{
    int n;

    mutex_lock(&report_lock);
    n = scnprintf(buf, PAGE_SIZE, "%s\n", charger_report);
    mutex_unlock(&report_lock);

    return n;
}

static const struct kernel_param_ops charger_ops = {
    .get = read_charger_report,
};

module_param_cb(charger, &charger_ops, NULL, 0444);

MODULE_PARM_DESC(charger, "Test35W3 read-only charger telemetry");

#include <linux/timekeeping.h>
#include "shadow.h"
/* SPDX-License-Identifier: GPL-2.0 */
struct observation {
    int a,b,byp,b3,b4,b7,b9,c0,c2,bd,b2;
};
static void observe(struct observation *x)
{
    x->a = rd(muic,4);
    x->b = rd(muic,5);
    x->byp = rd(pmic,0xb5);
    x->b3 = rd(pmic,0xb3);
    x->b4 = rd(pmic,0xb4);
    x->b7 = rd(pmic,0xb7);
    x->c2 = rd(pmic,0xc2);
    x->b2 = rd(pmic,0xb2);
    x->b9 = rd(pmic,0xb9);
    x->bd = rd(pmic,0xbd);
    x->c0 = rd(pmic,0xc0);
}

#include "f3.h"
#include "h.h"
#include "i.h"
static struct i_track tracker;
static unsigned int transitions;
static struct f2_state shadow;
static bool s_uncertain;
#include "events.h"
#include "w1.h"
static unsigned int write_count;
static unsigned int ceiling_ma=500;
static bool calibrate;
static int s_code=20;
module_param(ceiling_ma,uint,0400);
module_param(calibrate,bool,0400);
MODULE_PARM_DESC(ceiling_ma,"Normal powered OTG cap 500..900 in steps of 25, default 500");
MODULE_PARM_DESC(calibrate,"Opt-in calibration up to 900 mA per attachment");
static bool controls(int a,int b);
static int r_config_ok(void);
#include "thost.h"
static unsigned int ac_ceiling_ma=500;
module_param(ac_ceiling_ma,uint,0400);
MODULE_PARM_DESC(ac_ceiling_ma,"One 30min AC window per connection. 500..1200 in steps of 25, default 500");
#include "u.h"
#include "boot.h"
static void charger_monitor(enum source cable, const struct observation *x)
{
    struct power_supply *battery;
    union power_supply_propval t = {};
    union power_supply_propval v = {};
    union power_supply_propval i = {};
    union power_supply_propval present = {};
    union power_supply_propval health = {};

    int byp, b3, b4, b7, b9, c0, c2, bd;
    int a, b;
    int ret = -ENODEV;
    int input_ma = -1;
    int charge_ma = -1;
    bool valid;
    struct f2_input in;
    const char *decision, *resume_sim;
    int event_k, was_running, device_ok;
    unsigned long long ms;
    int b8=rd(pmic,0xb8), ba=rd(pmic,0xba);
    int bb=rd(pmic,0xbb), c3=rd(pmic,0xc3);
    int cfg_ok=n_config(b8,ba,bb,c3);

    a=x->a; b=x->b; byp=x->byp; b3=x->b3; b4=x->b4;
    b7=x->b7; b9=x->b9; c0=x->c0; c2=x->c2; bd=x->bd;
    valid = a>=0 && b>=0 && byp>=0 && b3>=0 && b4>=0 &&
            b7>=0 && b9>=0 && c0>=0 && c2>=0 && bd>=0 && x->b2>=0 && b8>=0 && ba>=0 && bb>=0 && c3>=0;

    battery = power_supply_get_by_name("max170xx_battery");

    if (battery) {
        ret = power_supply_get_property(
            battery, POWER_SUPPLY_PROP_TEMP, &t);

        if (!ret)
            ret = power_supply_get_property(
                battery, POWER_SUPPLY_PROP_VOLTAGE_NOW, &v);

        if (!ret)
            ret = power_supply_get_property(
                battery, POWER_SUPPLY_PROP_CURRENT_NOW, &i);

        if (!ret)
            ret = power_supply_get_property(
                battery, POWER_SUPPLY_PROP_PRESENT, &present);

        if (!ret)
            ret = power_supply_get_property(
                battery, POWER_SUPPLY_PROP_HEALTH, &health);

        power_supply_put(battery);
    }

    charger_samples++;

    if (valid) {
        input_ma = (c0 & 0x7f) * 25;
        charge_ma = (b9 & 0x3f) * 40;
    }

    if (!valid || ret)
        charger_errors++;
    in = (struct f2_input) {
        .valid = valid && !ret,
        .battery_ok = present.intval == 1 && health.intval == POWER_SUPPLY_HEALTH_GOOD,
        .temp=t.intval, .uv=v.intval, .ua=i.intval,
        .b3=b3, .b4=b4, .byp=byp, .mode=b7, .boost=c2,
        .external=cable==G4_WALL || cable==G4_PC || cable==G4_POWERED,
        .off=(cable==G4_OFF || cable==G4_DRY) && !b3 && !b,
        .high_usb=(cable==G4_PC || cable==G4_POWERED) && input_ma>500,
    };
    decision = h_step(&shadow, in, ktime_get_boottime_seconds(), x);
    if (cable==G4_OTHER && i_transient(x,state) &&
        !strcmp(decision,"PMIC_REVIEW"))
        decision=state==G4_WALL ? "INPUT_REMOVAL_PENDING" : "INPUT_SETTLING";
    
    device_ok=cable==G4_WALL && !blocked && !pending_restore && !active_host &&
        !touched && usb_role_switch_get_role(sw)==USB_ROLE_DEVICE;
    mutex_lock(&l_lock);
    s_tick(x,&in,cfg_ok);
    was_running=sim_k.running;
    event_k=ctl_l.event;
    ms=l_now();
    resume_sim=p_poll(&permit_p,&ctl_l,&mock_m,mock_fault,&tracker,x,&in,decision,
            device_ok,cfg_ok,ms,n_feedback(mock_m.on,ms-sim_k.began));
    if (!was_running && sim_k.running)
        mod_delayed_work(system_highpri_wq,&l_deadline,msecs_to_jiffies(5000));
    if (sim_k.done) {
        tracker.stable=0;
        resume_sim="BLOCKED";
    }


    mutex_lock(&report_lock);

    scnprintf(charger_report, sizeof(charger_report),
        "version=TEST35W3\nmode=%s\ncable=%s\ndecision=%s\n"
        "samples=%u\nread_errors=%u\npmic_valid=%d\nbattery_valid=%d\n"
        "S1=%d S2=%d B2=%d B3=%d B4=%d B5=%d\n"
        "B7=%d B9=%d C0=%d C2=%d BD=%d\n"
        "input_limit_ma=%d\ncharge_setting_ma=%d\n"
        "battery_temp_decic=%d\nbattery_voltage_uv=%d\nbattery_current_ua=%d\n"
        "battery_present=%d\nbattery_health=%d\n"
        "thermal=%d\nobserved_input_s=%llu\nsample_gap=%d\npmic_writes=%u\nlimit_verified=%d\nuncertain=%d\ntarget_code=%d\ninput_control=ADAPTIVE\nprofile=%s\nac_ceiling_ma=%u\notg_ceiling_ma=%d\ninput_ceiling_ma=%d\nlast_stable_ma=%d\nregulation_events=%d\nregulation_state=%s\nregulation_reason=%s\npm_latch=%d\nsim_running=%u\nsim_done=%u\nsim_result=%s\nac_baseline=%s\ncharger_mode=%s\nbattery_flow=%s\nsettling_events=%u\nstable_samples=%u\nresume_sim=%s\nbat_dtls=%d\nchg_dtls=%d\nbat_low_code=%d\nB8=%d BA=%d BB=%d C3=%d\nwatchdog_enabled=%d\ncharger_protection=%d\nchg_enabled=%d\nbuck_enabled=%d\nconfig_match=%d",
        calibrate?"CALIBRATE":"NORMAL",names[cable],decision,charger_samples,charger_errors,valid,!ret,
        a,b,x->b2,b3,b4,byp,b7,b9,c0,c2,bd,input_ma,charge_ma,
        t.intval,v.intval,i.intval,present.intval,health.intval,
        shadow.thermal,shadow.elapsed,shadow.gap,write_count,!s_uncertain && c0==s_code,s_uncertain,s_code,u_profile(),ac_ceiling_ma,t_max()*25,tr.cap*25,tr.stable*25,tr.failures,tr.phase,tr.reason,event_k,sim_k.running,sim_k.done,sim_k.reason,f3_baseline(x,&in,&shadow),h_mode(x),h_flow(!ret && present.intval==1,i.intval),transitions,tracker.stable,resume_sim,
        b4<0 ? -1 : (b4>>4)&7, b4<0 ? -1 : b4&15,
        b4<0 ? -1 : ((b4&112)==64),b8,ba,bb,c3,
        b7<0?-1:!!(b7&16),bd<0?-1:(bd>>2)&3,b7<0?-1:b7&1,
        b7<0?-1:!!(b7&4),cfg_ok);
    mutex_unlock(&report_lock);
    mutex_unlock(&l_lock);
}

#include "classify.h"
static enum source classify(const struct observation *x)
{
    enum source s=h_classify(x);
    if (s==G4_POWERED && (!s_host(x) || (!active_host && x->c0!=20)))
        return G4_FAULT;
    return s;
}

static enum source sample(void)
{
        struct observation x;
        observe(&x);
        return classify(&x);
}

static bool controls(int a, int b)
{
	return rd(muic, 0x0c) == a && rd(muic, 0x0d) == b &&
	       rd(muic, 0x16) == 0xb1;
}

static bool change_role(enum usb_role wanted)
{
	int i, rc = usb_role_switch_set_role(sw, wanted);

	if (rc) {
		pr_err("TEST35W3 role request failed %d\n", rc);
		return false;
	}
	for (i = 0; i < 40; i++) {
		msleep(50);
		if (usb_role_switch_get_role(sw) == wanted)
			return true;
	}
	pr_err("TEST35W3 role timeout\n");
	return false;
}

static int r_config_ok(void)
{
    return n_config(rd(pmic,0xb8),rd(pmic,0xba),rd(pmic,0xbb),rd(pmic,0xc3));
}
static void restore_device(void)
{
	bool ok = true;
        mutex_lock(&l_lock);
        if (s_code!=20 && !s_uncertain) t_end("ROLE_EXIT");
        mutex_unlock(&l_lock);

	active_host = false;
	hits = 0;
	if (touched) {
		int x = i2c_smbus_write_byte_data(muic, 0x0c, 0);
		int y = i2c_smbus_write_byte_data(muic, 0x0d, 0x33);

		ok = !x && !y && controls(0, 0x33);
		if (ok)
			touched = false;
	}
	if (!change_role(USB_ROLE_DEVICE))
		ok = false;
	pending_restore = !ok;
	if (ok) {
		restores++;
		pr_info("TEST35W3 device restored count=%u\n", restores);
	} else {
		faults++;
		blocked = true;
		pr_err("TEST35W3 RESTORE FAILED - unplug adapter\n");
	}
}

static void start_host(void)
{
	hits = 0;
	if (!controls(0, 0x33) || usb_role_switch_get_role(sw) != USB_ROLE_DEVICE ||
	    sample() != G4_POWERED) {
		faults++;
		blocked = true;
		pr_warn("TEST35W3 precondition failed, unplug adapter\n");
		return;
	}
	pending_restore = true;
	if (!change_role(USB_ROLE_HOST) || sample() != G4_POWERED || !controls(0, 0x33))
		goto abort;
	touched = true;
	if (i2c_smbus_write_byte_data(muic, 0x0c, 9) ||
	    i2c_smbus_write_byte_data(muic, 0x0d, 0x36))
		goto abort;
	msleep(50);
	if (!controls(9, 0x36) || sample() != G4_POWERED)
		goto abort;
	starts++;
	active_host = true;
	pending_restore = false;
	pr_info("TEST35W3 host CTRL=09/36/b1 B7=05 C2=00\n");
	return;
abort:
	faults++;
	pr_warn("TEST35W3 host aborted, unplug adapter\n");
	blocked = true;
	restore_device();
}
static void poll_supply(struct work_struct *work);
static DECLARE_DELAYED_WORK(poller, poll_supply);

static void poll_supply(struct work_struct *work)
{
	struct observation x;
        enum source s;

        observe(&x);
        if (i_transient(&x,state) && !active_host && !pending_restore &&
            !blocked && !touched && usb_role_switch_get_role(sw)==USB_ROLE_DEVICE) {
                transitions++;
                s=G4_OTHER;
        } else {
                s=classify(&x);
        }
        charger_monitor(s, &x);

	if (s == G4_FAULT && state != G4_FAULT) {
                faults++;
                pr_warn("TEST35W3 fault entry S1=%d S2=%d B2=%d B3=%d B4=%d B5=%d B7=%d B9=%d C0=%d C2=%d BD=%d\n",
                        x.a,x.b,x.b2,x.b3,x.b4,x.byp,x.b7,x.b9,x.c0,x.c2,x.bd);
        }
	if (pending_restore) {
		restore_device();
	} else if (active_host) {
		if (READ_ONCE(s_uncertain) || s != G4_POWERED || !controls(9, 0x36) ||
		    usb_role_switch_get_role(sw) != USB_ROLE_HOST) {
			pr_info("TEST35W3 host exit cable=%s\n", names[s]);
			if (s == G4_POWERED)
				faults++;
			if (s == G4_POWERED || s == G4_FAULT)
				blocked = true;
			restore_device();
		}
	} else if (s == G4_POWERED && !blocked) {
		if (++hits >= 3)
			start_host();
	} else {
		hits = 0;
		if (s == G4_OFF)
			blocked = false;
	}
	if (s != READ_ONCE(state)) {
		WRITE_ONCE(state, s);
		pr_info("TEST35W3 cable=%s blocked=%d\n", names[s], blocked);
		power_supply_changed(usb);
		power_supply_changed(ac);
	}

	publish_status(READ_ONCE(state));
	queue_delayed_work(system_freezable_wq, &poller, msecs_to_jiffies(pending_restore ? 1500 : 250));
}

/* Never rewrite the MUIC route on insertion of the module. */
static int initial_cable(void)
{
	int i;
	enum source prev = G4_OTHER;

	for (i = 0; i < 16; i++) {
		enum source s = sample();

		if (s != G4_FAULT && s != G4_OTHER && s == prev &&
		    usb_role_switch_get_role(sw) == USB_ROLE_DEVICE &&
		    (s != G4_POWERED || controls(0, 0x33))) {
			state = s;
			return 0;
		}
		prev = s;
		msleep(125);
	}
	pr_err("TEST35W3 no stable device baseline, cable=%s - disconnect and retry\n",
	       names[prev]);
	return -EAGAIN;
}

static int __init supply_start(void)
{
	struct power_supply_config cfg = {
		.supplied_to = targets, .num_supplicants = ARRAY_SIZE(targets),
	};
	struct device_node *np;
	struct i2c_adapter *bus = i2c_get_adapter(11);
	int ret = -ENODEV;
	const char *step = "adapter name or SMBus support";
	if (!bus)
		pr_err("Test34G1: no i2c-11\n");
	else
		pr_info("Test34G1: i2c-11 name=%s\n", bus->name);

	if (!bus)
                return ret;
        if (!of_machine_is_compatible("samsung,chagall-lte"))
                goto put;
	if (strcmp(bus->name, "i2c-ifpmic") ||
	    !i2c_check_functionality(bus, I2C_FUNC_SMBUS_BYTE_DATA))
		goto put;
	step = "MUIC client";
	muic = i2c_new_dummy_device(bus, 0x25);
	if (IS_ERR(muic)) {
		ret = PTR_ERR(muic);
		goto put;
	}
	step = "MUIC ID";
	ret = i2c_smbus_read_byte_data(muic, 0);
	if (ret != 0x9d) {
		pr_err("Test34G1: MUIC read=%d expected=157\n", ret);
		if (ret >= 0)
			ret = -ENODEV;
		goto drop_muic;
	}
	step = "PMIC client";
	pmic = i2c_new_dummy_device(bus, 0x66);
	if (IS_ERR(pmic)) {
		ret = PTR_ERR(pmic);
		goto drop_muic;
	}
	step = "DT node";
	np = of_find_node_by_path("/soc/usb@12000000/usb@0");
	if (!np) {
		ret = -ENODEV;
		goto drop_clients;
	}
	step = "role switch";
	sw = usb_role_switch_find_by_fwnode(of_fwnode_handle(np));
	of_node_put(np);
	if (IS_ERR_OR_NULL(sw)) {
		ret = sw ? PTR_ERR(sw) : -ENODEV;
		goto drop_clients;
	}
	step = "initial cable";
	ret = w2_boot();
        if (!ret) ret = initial_cable();
	if (ret)
		goto drop_pmic;
	step = "USB supply";
	usb = power_supply_register(&pmic->dev, &usb_desc, &cfg);
	if (IS_ERR(usb)) {
		ret = PTR_ERR(usb);
		goto drop_pmic;
	}
	step = "AC supply";
	ac = power_supply_register(&pmic->dev, &ac_desc, &cfg);
	if (IS_ERR(ac)) {
		ret = PTR_ERR(ac);
		power_supply_unregister(usb);
		goto drop_pmic;
	}
	        {
                struct observation x;
                observe(&x);
                if ((int)state!=w2_expected || !w2_ok(&x,20) || !r_config_ok() ||
                    !controls(0,0x33) || mock_fault || mock_veto) {
                        step="W2 baseline changed";
                        ret=-EINVAL;
                        power_supply_unregister(ac);
                        power_supply_unregister(usb);
                        goto drop_pmic;
                }
        }
        pr_info("TEST35W3 ready cable=%s role=device; see charger parameter for mode\n", names[state]);
	publish_status(READ_ONCE(state));
	queue_delayed_work(system_freezable_wq, &poller, msecs_to_jiffies(pending_restore ? 1500 : 250));
	i2c_put_adapter(bus);
	return 0;
drop_pmic:
	usb_role_switch_put(sw);
drop_clients:
	i2c_unregister_device(pmic);
drop_muic:
	i2c_unregister_device(muic);
put:
	pr_err("Test34G1: %s failed: %d\n", step, ret);
	i2c_put_adapter(bus);
	return ret;
}

static void __exit supply_stop(void)
{
	int i;

	cancel_delayed_work_sync(&poller);
	for (i = 0; i < 3 && (active_host || pending_restore); i++)
		restore_device();
	if (pending_restore)
		pr_err("TEST35W3 UNRESOLVED RESTORE ERROR\n");
	usb_role_switch_put(sw);
	power_supply_unregister(ac);
	power_supply_unregister(usb);
	i2c_unregister_device(pmic);
	i2c_unregister_device(muic);
	pr_info("TEST35W3 unloaded starts=%u restores=%u faults=%u pending=%d\n",
		starts, restores, faults, pending_restore);
}
static int __init k_start(void)
{
    int ret;
    
    if (mock_fault>255 || mock_span<1 || mock_span>3) return -EINVAL;
    mock_m.span=mock_span;
    ret=register_pm_notifier(&pm_k);
    if (ret) return ret;
    ret=register_reboot_notifier(&reboot_k);
    if (!ret) {
        ret=supply_start();
        if (!ret) return 0;
        unregister_reboot_notifier(&reboot_k);
    }
    unregister_pm_notifier(&pm_k);
    return ret;
}
module_init(k_start);
static void __exit k_exit(void)
{
    l_event(3);
    cancel_delayed_work_sync(&l_deadline);
    cancel_delayed_work_sync(&poller);
    cancel_delayed_work_sync(&s_deadline);
    unregister_reboot_notifier(&reboot_k);
    unregister_pm_notifier(&pm_k);
    supply_stop();
}
module_exit(k_exit);
MODULE_LICENSE("GPL");
MODULE_VERSION("35.23.3");
MODULE_DESCRIPTION("SM-T805 Test35W3 OTG and adaptive OTG and timed AC input limit");
