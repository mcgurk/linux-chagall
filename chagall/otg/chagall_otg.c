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

static enum source sample(void)
{
	int a = rd(muic, 4), b = rd(muic, 5);
	int byp = rd(pmic, 0xb5), d = rd(pmic, 0xb3);
	int mode = rd(pmic, 0xb7), boost = rd(pmic, 0xc2);

	if (a < 0 || b < 0 || byp < 0 || d < 0 || mode < 0 || boost < 0 ||
	    byp || mode != 5 || boost) {
		pr_warn_ratelimited("TEST29G4 fault S1=%d S2=%d BYP=%d B3=%d B7=%d C2=%d\n",
				    a, b, byp, d, mode, boost);
		return G4_FAULT;
	}
	if (a == 0x3f && !b && !(d & 0x60))
		return G4_OFF;
	if (a == 0x20 && !b && !(d & 0x60))
		return G4_DRY;
	if ((d & 0x60) != 0x60)
		return G4_OTHER;
	if (a == 0x20 && b == 0x41)
		return G4_POWERED;
	if (a == 0x3f && b == 0x41)
		return G4_PC;
	if (a == 0x3f && b == 0x43)
		return G4_WALL;
	return G4_OTHER;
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
		pr_err("TEST29G4 role request failed %d\n", rc);
		return false;
	}
	for (i = 0; i < 40; i++) {
		msleep(50);
		if (usb_role_switch_get_role(sw) == wanted)
			return true;
	}
	pr_err("TEST29G4 role timeout\n");
	return false;
}

static void restore_device(void)
{
	bool ok = true;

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
		pr_info("TEST29G4 device restored count=%u\n", restores);
	} else {
		faults++;
		blocked = true;
		pr_err("TEST29G4 RESTORE FAILED - unplug adapter\n");
	}
}

static void start_host(void)
{
	hits = 0;
	if (!controls(0, 0x33) || usb_role_switch_get_role(sw) != USB_ROLE_DEVICE ||
	    sample() != G4_POWERED) {
		faults++;
		blocked = true;
		pr_warn("TEST29G4 precondition failed, unplug adapter\n");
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
	pr_info("TEST29G4 host CTRL=09/36/b1 B7=05 C2=00\n");
	return;
abort:
	faults++;
	pr_warn("TEST29G4 host aborted, unplug adapter\n");
	blocked = true;
	restore_device();
}
static void poll_supply(struct work_struct *work);
static DECLARE_DELAYED_WORK(poller, poll_supply);

static void poll_supply(struct work_struct *work)
{
	enum source s = sample();

	if (s == G4_FAULT && state != G4_FAULT)
		faults++;
	if (pending_restore) {
		restore_device();
	} else if (active_host) {
		if (s != G4_POWERED || !controls(9, 0x36) ||
		    usb_role_switch_get_role(sw) != USB_ROLE_HOST) {
			pr_info("TEST29G4 host exit cable=%s\n", names[s]);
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
		pr_info("TEST29G4 cable=%s blocked=%d\n", names[s], blocked);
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
	pr_err("TEST29G4 no stable device baseline, cable=%s - disconnect and retry\n",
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

	if (!bus)
		return ret;
	if (strcmp(bus->name, "i2c-ifpmic") ||
	    !i2c_check_functionality(bus, I2C_FUNC_SMBUS_BYTE_DATA))
		goto put;
	muic = i2c_new_dummy_device(bus, 0x25);
	if (IS_ERR(muic)) {
		ret = PTR_ERR(muic);
		goto put;
	}
	ret = i2c_smbus_read_byte_data(muic, 0);
	if (ret != 0x9d) {
		if (ret >= 0)
			ret = -ENODEV;
		goto drop_muic;
	}
	pmic = i2c_new_dummy_device(bus, 0x66);
	if (IS_ERR(pmic)) {
		ret = PTR_ERR(pmic);
		goto drop_muic;
	}
	np = of_find_node_by_path("/soc/usb@12000000/usb@0");
	if (!np) {
		ret = -ENODEV;
		goto drop_clients;
	}
	sw = usb_role_switch_find_by_fwnode(of_fwnode_handle(np));
	of_node_put(np);
	if (IS_ERR_OR_NULL(sw)) {
		ret = sw ? PTR_ERR(sw) : -ENODEV;
		goto drop_clients;
	}
	ret = initial_cable();
	if (ret)
		goto drop_pmic;
	usb = power_supply_register(&pmic->dev, &usb_desc, &cfg);
	if (IS_ERR(usb)) {
		ret = PTR_ERR(usb);
		goto drop_pmic;
	}
	ac = power_supply_register(&pmic->dev, &ac_desc, &cfg);
	if (IS_ERR(ac)) {
		ret = PTR_ERR(ac);
		power_supply_unregister(usb);
		goto drop_pmic;
	}
	pr_info("TEST29G4 ready cable=%s role=device\n", names[state]);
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
		pr_err("TEST29G4 UNRESOLVED RESTORE ERROR\n");
	usb_role_switch_put(sw);
	power_supply_unregister(ac);
	power_supply_unregister(usb);
	i2c_unregister_device(pmic);
	i2c_unregister_device(muic);
	pr_info("TEST29G4 unloaded starts=%u restores=%u faults=%u pending=%d\n",
		starts, restores, faults, pending_restore);
}
module_init(supply_start);
module_exit(supply_stop);
MODULE_LICENSE("GPL");
MODULE_VERSION("29.4");
MODULE_DESCRIPTION("SM-T805 Test29G4 externally powered OTG and USB/AC detection");
