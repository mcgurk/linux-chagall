// SPDX-License-Identifier: GPL-2.0
/* Only G4_OFF, G4_WALL and externally powered G4_POWERED can enter. */
static int w2_kind(const struct observation *x)
{
    if (!r_base(x) || (x->c0!=20 && x->c0!=72)) return -1;
    if (r_open(x,x->c0)) return G4_OFF;
    if (x->b2!=93 || x->b3!=96 || (x->b4!=49 && x->b4!=50)) return -1;
    if (x->a==63 && x->b==67) return G4_WALL;
    if (x->a==32 && x->b==65) return G4_POWERED;
    return -1;
}
static int w2_expected;
static bool w2_ok(const struct observation *x,int code)
{
    return !READ_ONCE(ctl_l.event) && x->c0==code && w2_kind(x)==w2_expected &&
           r_config_ok() && u_ac_role();
}
/* An observed powered OTG boot can leave CTRL1 at 3f.
 * Require the full signature. Never change the USB role here. */
static bool w3_cold(const struct observation *x)
{
    return w2_expected==G4_POWERED && w2_kind(x)==G4_POWERED &&
           x->b4==49 && x->b9==12 && x->c0==20 &&
           !ctl_l.event && !active_host && !blocked && !pending_restore &&
           !touched && usb_role_switch_get_role(sw)==USB_ROLE_DEVICE &&
           r_config_ok() && controls(0x3f,0x33);
}
static int w3_normalize(struct observation *x)
{
    int j;
    if (!w3_cold(x)) return -EAGAIN;
    for (j=0;j<2;j++) {
        msleep(125);
        observe(x);
        if (!w3_cold(x)) return -EAGAIN;
    }
    if (i2c_smbus_write_byte_data(muic,0x0c,0)) return -EIO;
    msleep(50);
    observe(x);
    if (!w2_ok(x,20) || x->b4!=49) return -EIO;
    pr_info("TEST35W3 cold OTG CTRL1 3f -> 00 verified\n");
    return 0;
}
static int w2_boot(void)
{
    struct observation x;
    int j,code,ret=-EAGAIN;
    if (!u_params_ok() || mock_fault || mock_veto) return -EINVAL;
    mutex_lock(&l_lock);
    observe(&x);
    boot_b9=x.b9;
    code=x.c0;
    w2_expected=w2_kind(&x);
    if (w2_expected==G4_POWERED && !u_ac_role()) {
        ret=w3_normalize(&x);
        if (ret) goto out;
        ret=-EAGAIN;
    }
    if (w2_expected<0 || !w2_ok(&x,code)) goto out;
    for (j=0;j<2;j++) {
        msleep(125);
        observe(&x);
        if (!w2_ok(&x,code)) goto out;
    }
    if (code==72) {
        if (rd(pmic,0xc0)!=72) goto out;
        write_count++;
        ret=-EIO;
        if (i2c_smbus_write_byte_data(pmic,0xc0,20) ||
            rd(pmic,0xc0)!=20) goto out;
        ret=-EAGAIN;
        msleep(125);
        observe(&x);
        if (!w2_ok(&x,20)) goto out;
    }
    ret=0;
out:
    if (ret)
        pr_info("TEST35W3 role=%d device=%d ctrl=%d/%d/%d\n",
                (int)usb_role_switch_get_role(sw),(int)USB_ROLE_DEVICE,
                rd(muic,0x0c),rd(muic,0x0d),rd(muic,0x16));
    pr_info("TEST35W3 init S1=%d S2=%d B2=%d B3=%d B4=%d B5=%d B7=%d B9=%d C0=%d initial=%d err=%d\n",
            x.a,x.b,x.b2,x.b3,x.b4,x.byp,x.b7,x.b9,x.c0,code,ret);
    mutex_unlock(&l_lock);
    return ret;
}
