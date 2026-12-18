#!/bin/bash
set -Eeuo pipefail
umask 077
base=/opt/chagall
old=$base/build-test35v.jJZz6JLW
me=$(realpath "$0")
cd "$old"
sha256sum --quiet -c SHA256SUMS
echo '0e22625484a050db56284f04a3e35b4567e4c2d62da944e24bc21e90a392d74e  chagall_otg.ko' | sha256sum -c -
w=$(mktemp -d "$base/build-test35w3.XXXXXXXX")
echo "W2: $w"
cp *.h *test.c cases.c replay.c chagall_otg.c Makefile "$w/"
cd "$w"
cp "$me" chagall-35w3.sh
cat >boot.h <<'END_BOOT'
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
END_BOOT
cat >boot_test.inc <<'END_BOOT'
#include <errno.h>
#undef rd
#undef i2c_smbus_write_byte_data
#undef observe
static int mock_fault,mock_veto,move_at,reads,writes,drop;
static void capture(struct observation *x){
 *x=hw;
 if (++reads==move_at) x->b=1;
}
static int lower(int v){
 assert(v==20 && hw.c0==72);
 writes++;
 if(drop==1)return -1;
 if(!drop)hw.c0=v;
 return 0;
}
#define rd(d,r) (hw.c0)
#define i2c_smbus_write_byte_data(d,r,v) lower(v)
#define observe(x) capture(x)
#define msleep(x) ((void)0)
#define pr_info(...) ((void)0)
static int ctrl,ctrl2=51,ctrl3=177,mu_w,mu_fail;
static int check_ctrl(int a,int b){return ctrl==a && ctrl2==b && ctrl3==177;}
static int test_role(void){return u_ac_role() && check_ctrl(0,51);}
#define u_ac_role test_role
#define controls check_ctrl
static int route(int reg,int value){
 assert(reg==12 && !value && ctrl==63);
 mu_w++;
 if(mu_fail==1)return -1;
 if(!mu_fail)ctrl=value;
 return 0;
}
#undef i2c_smbus_write_byte_data
#define muic 1
#define pmic 2
#define i2c_smbus_write_byte_data(d,r,v) ((d)==muic?route(r,v):lower(v))
#include "boot.h"
#undef u_ac_role
#undef controls
static void boot_tests(void){
 for(int type=0;type<3;type++)for(int b=0;b<2;b++)for(int c=0;c<256;c++){
    ac_init(1200);
    if(type==0) hw=(struct observation){63,0,0,0,72,5,45,20,0,12,29};
    if(type==2){hw.a=32;hw.b=65;}
    hw.b9=b?12:45;hw.c0=c;writes=reads=0;
    assert((w2_boot()==0)==(c==20||c==72));
    assert(writes==(c==72));
    if(c==20||c==72)assert(hw.c0==20 && boot_b9==hw.b9);
 }
 for(int z=0;z<13;z++){
    ac_init(1200);hw.c0=72;writes=reads=move_at=drop=0;
    switch(z){
    case 0: hw.byp=8;break;
    case 1: hw.b3=0;break;
    case 2: hw.b=65;break;
    case 3: hw.b9=44;break;
    case 4: hw.b4=-1;break;
    case 5: hw.c2=1;break;
    case 6: role=1;break;
    case 7: bad_cfg=1;break;
    case 8: move_at=3;break;
    case 9: ctl_l.event=1;break;
    case 10: drop=1;break;
    case 11: drop=2;break;
    case 12: move_at=4;break;
    }
    assert(w2_boot()<0 && writes==(z>=10));
 }
 boot_b9=45;move_at=drop=0;
 for(int z=0;z<270;z++){
    ac_init(1200);hw.a=32;hw.b=65;hw.b9=12;
    ctrl=z<256?z:63;ctrl2=51;ctrl3=177;
    mu_w=mu_fail=writes=reads=drop=move_at=0;
    switch(z){
    case 256: hw.b9=45;break;
    case 257: hw.c0=72;break;
    case 258: hw.byp=8;break;
    case 259: hw.b4=50;break;
    case 260: hw.a=63;hw.b=67;break;
    case 261: ctrl2=0;break;
    case 262: ctrl3=0;break;
    case 263: role=1;break;
    case 264: bad_cfg=1;break;
    case 265: ctl_l.event=1;break;
    case 266: move_at=3;break;
    case 267: mu_fail=1;break;
    case 268: mu_fail=2;break;
    case 269: move_at=4;break;
    }
    assert((w2_boot()==0)==(z==0 || z==63));
    assert(mu_w==(z==63 || z>=267) && !writes);
 }
 boot_b9=45;move_at=0;
 puts("W3 cold OTG PASS 270 route cases");
 puts("W2 boot PASS 1536 combinations + 13 rejection cases");
}
END_BOOT
python3 - <<'PY'
from pathlib import Path
r=Path("r.h").read_text()
assert r.count("x->b9==45")==1
Path("w1.h").write_text("static int boot_b9=45;\n"+r.replace("x->b9==45","(boot_b9==12 || boot_b9==45) && x->b9==boot_b9"))
for name in ['u.h','chagall_otg.c','events.h','utest.c']:
 p=Path(name)
 s=p.read_text().replace('TEST35V','TEST35W3').replace('Test35V','Test35W3').replace('35.22.0','35.23.3')
 if name in ('chagall_otg.c','utest.c'):
    assert s.count('#include "r.h"')==1
    s=s.replace('#include "r.h"','#include "w1.h"')
 if name=='u.h':
    assert s.count('tr.ac_start>=60000')==2
    s=s.replace('tr.ac_start>=60000','tr.ac_start>=1800000ULL')
 if name=='chagall_otg.c':
    key="if (!u_params_ok() || state!=G4_OFF || !r_open(&x,20)"
    assert s.count(key)==1
    assert s.count("ret = initial_cable();")==1
    s=s.replace('#include "u.h"', '#include "u.h"\n#include "boot.h"')
    s=s.replace("ret = initial_cable();","ret = w2_boot();\n        if (!ret) ret = initial_cable();")
    s=s.replace(key,"if ((int)state!=w2_expected || !w2_ok(&x,20)")
    s=s.replace("U parameters or disconnected baseline","W2 baseline changed")
    assert 'One 60s AC' in s
    s=s.replace('One 60s AC','One 30min AC')
 if name=='utest.c':
    assert s.count(" ac_tests();")==1
    s=s.replace(" ac_tests();", """ ac_tests();
 for(int code=0;code<256;code++){
   struct observation o={63,0,0,0,72,5,code,20,0,12,29};
   boot_b9=code;
   assert(r_open(&o,20)==(code==12 || code==45));
 }
 boot_b9=12;
 ac_init(1200); hw.b9=12; poll_n(232); assert(hw.c0==48);
 hw.b9=45;poll_n(1);assert(hw.c0==20 && tr.locked);
 init(0,900);hw.b9=12;poll_n(200);assert(hw.c0==36);
 hw.b9=45;poll_n(1);assert(hw.c0==20 && tr.locked);
 boot_b9=45;
 puts("W1 B9 cold boot + AC/OTG guard PASS");""")
    assert s.count('poll_n(80);')>=1
    s=s.replace('poll_n(80);\n   assert(hw.c0==20 && tr.locked','poll_n(6968);assert(hw.c0==n/25 && !tr.locked);poll_n(1);\n   assert(hw.c0==20 && tr.locked')
    s=s.replace("int main(void){", '#include "boot_test.inc"\nint main(void){')
    s=s.replace(' ac_tests();',' boot_tests(); ac_tests();')
 p.write_text(s)
PY
for t in cases replay htest itest ktest ltest mtest ntest otest ptest qtest rtest stest ttest utest; do
 gcc -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-variable -std=c11 "$t.c" -o "$t"
 ./"$t" >"$t.log"
done
cat qtest.log stest.log ttest.log utest.log
for file in chagall_otg.c events.h u.h w1.h boot.h boot_test.inc utest.c; do
 diff -uN "$old/$file" "$file" || test "$?" = 1
done >source.diff
[[ ${1:-} != --selftest ]] || exit 0
src=$base/build-test34kr.HFZ1Cw6v/src
out=$base/build-test34l.oXTSC1NN/out
img=$base/images/linux-test34l-4
cmp "$out/.config" "$img/kernel.config"
cmp "$out/arch/arm/boot/zImage" "$img/zImage"
unset KBUILD_OUTPUT LOCALVERSION KBUILD_MODPOST_WARN
make -C "$src" O="$out" M="$w" ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- -j4 modules
test "$(modinfo -F version ./chagall_otg.ko)" = 35.23.3
[[ $(modinfo -F vermagic ./chagall_otg.ko) == "6.12.121-chagalllte-v28+ "* ]]
cat >power35w3 <<'END_TABLET'
#!/bin/bash
set -Eeuo pipefail
cd /root
p=/sys/module/chagall_otg/parameters
svc=chagall-otg-g4.service
action=${1:-start}
report(){
 cat "$p/status"
 grep -E '^(version|B7|charge_setting_ma|profile|input_limit_ma|regulation_state|regulation_reason|battery_current_ua|battery_temp_decic|battery_voltage_uv|limit_verified|uncertain|read_errors)=' "$p/charger"
}
if [[ $action == status ]]; then report; exit; fi
trap 'echo "STOP rivi $LINENO. Irrota USB. Tarkista lsmod ja dmesg | tail -15."' ERR
[[ $(uname -r) == 6.12.121-chagalllte-v28+ ]]
[[ $action == start || $action == rollback ]]
if [[ -n ${SSH_CONNECTION:-} ]]; then ip route get "${SSH_CONNECTION%% *}" | grep -w wlan0; fi
grep -Fq '[none]' /sys/power/pm_test
w=chagall_otg-test35w3.ko
open(){
 grep -F 'cable=open role=device active=0 blocked=0 restoring=0' "$p/status"
}
base(){
 open
 local d
 d=$(cat "$p/charger")
 grep -Eq '^S1=63 S2=0 B2=29 B3=0 B4=(56|72) B5=0$' <<<"$d"
 grep -Eq '^B7=5 B9=(12|45) C0=20 C2=0 BD=12$' <<<"$d"
 for k in config_match=1 battery_health=1 pmic_valid=1 battery_valid=1 read_errors=0 limit_verified=1 uncertain=0; do grep -Fxq "$k" <<<"$d"; done
}
ver=absent
if [[ -d /sys/module/chagall_otg ]]; then
 ver=$(cat /sys/module/chagall_otg/version)
fi
if [[ $action == rollback ]]; then
 [[ $ver == 35.23.3 ]]
 base
 rmmod chagall_otg
 systemctl start "$svc"
 systemctl is-active "$svc"
 [[ $(cat /sys/module/chagall_otg/version) == 29.4 ]]
 echo "G4 RESTORED"
 exit
fi
echo "@WHASH@  $w" | sha256sum -c -
if [[ $ver == 35.23.3 ]]; then
 echo "W2 jo käytössä. Ajastinta ei nollattu."
 report
 exit
fi
if [[ $ver == 29.4 ]]; then
 systemctl is-active --quiet "$svc"
 prev=$(cat "$p/status")
 echo "$prev"
 case "$prev" in
 "cable=open role=device active=0 blocked=0 restoring=0 "*|"cable=ac role=device active=0 blocked=0 restoring=0 "*) ;;
 "cable=powered-otg role=host active=1 blocked=0 restoring=0 "*)
    if compgen -G '/sys/bus/usb/drivers/usb-storage/*:*' >/dev/null || compgen -G '/sys/bus/usb/drivers/uas/*:*' >/dev/null; then
        echo 'USB storage active. Stop.'; exit 1
    fi
    echo "USB host reconnect"
    ;;
 *) echo "Unsupported cable or role. G4 unchanged."; exit 1;;
 esac
 sleep 1
 [[ $(cat "$p/status") == "$prev" ]]
 systemctl stop "$svc"
elif [[ $ver == absent ]]; then
 state=$(systemctl show -p ActiveState --value "$svc")
 [[ $state == failed || $state == inactive ]]
 systemctl stop "$svc"
 [[ ! -d /sys/module/chagall_otg && ! -e /sys/bus/i2c/devices/11-0025 && ! -e /sys/bus/i2c/devices/11-0066 ]]
 echo "G4 absent, checking hardware in W3"
elif [[ $ver == 35.23.1 || $ver == 35.23.2 ]]; then
 base
 rmmod chagall_otg
else
 echo "Tuntematon versio $ver"; exit 1
fi
sleep 2
if ! insmod "./$w" ac_ceiling_ma=1200 ceiling_ma=900; then
 echo "STOP. Irrota USB. Käynnistä G4 irrotuksen jälkeen komennolla systemctl start $svc"
 dmesg | tail -12
 if [[ ${prev:-} == "cable=open "* ]]; then systemctl start "$svc"; fi
 exit 1
fi
sleep 5
report
d=$(cat "$p/charger")
for k in version=TEST35W3 ac_ceiling_ma=1200 otg_ceiling_ma=900 pm_latch=0 uncertain=0 config_match=1 battery_health=1 pmic_valid=1 battery_valid=1 read_errors=0; do grep -Fxq "$k" <<<"$d"; done
case "$(cat "$p/status")" in
 "cable=open role=device active=0 blocked=0 restoring=0 "*) base;grep -Fxq profile=BASE <<<"$d";;
 "cable=ac role=device active=0 blocked=0 restoring=0 "*) grep -Fxq profile=AC <<<"$d";;
 "cable=powered-otg role=host active=1 blocked=0 restoring=0 "*) grep -Fxq profile=OTG <<<"$d";;
 *) echo 'STOP. Irrota USB.';exit 1;;
esac
echo 'TEST35W3 READY'
END_TABLET
sed -i "s/@WHASH@/$(sha256sum chagall_otg.ko | cut -d' ' -f1)/" power35w3
sha256sum *.h *.c boot_test.inc Makefile source.diff chagall_otg.ko power35w3 chagall-35w3.sh > SHA256SUMS
sha256sum --quiet -c SHA256SUMS
: "${EXPORT_USER:?set EXPORT_USER}" "${BUILD_HOST:?set BUILD_HOST}"
dest=$(mktemp -d /home/"$EXPORT_USER"/power35w3.XXXXXXXX)
install -m600 chagall_otg.ko "$dest/chagall_otg-test35w3.ko"
install -m700 power35w3 "$dest/power35w3"
cd "$dest"
sum=$(sha256sum power35w3 | cut -d' ' -f1)
chown "$EXPORT_USER" power35w3 chagall_otg-test35w3.ko .
echo 'TABLETTI, mitattu OTG saa olla kiinni, kopioi seuraava rivi:'
echo "cd /root && scp $EXPORT_USER@$BUILD_HOST:$dest/{power35w3,chagall_otg-test35w3.ko} . && echo '$sum  power35w3' | sha256sum -c - && bash /root/power35w3 start"
