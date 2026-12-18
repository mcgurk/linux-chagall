#include <stdio.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#define pr_warn_ratelimited(...) ((void)0)
enum source {G4_OFF,G4_PC,G4_WALL,G4_FAULT,G4_OTHER,G4_POWERED,G4_DRY};
#include "original.h"
#include "shadow.h"
#include "w1.h"
struct work_struct {int dummy;};
#define DECLARE_DELAYED_WORK(a,b) int a
#define mod_delayed_work(...) ((void)0)
#define mutex_lock(...) ((void)0)
#define mutex_unlock(...) ((void)0)
#define READ_ONCE(a) (a)
#define WRITE_ONCE(a,v) ((a)=(v))
#define pr_info(...) ((void)0)
#define pr_err(...) ((void)0)
#define usb_role_switch_get_role(x) role
#define USB_ROLE_HOST 1
#define USB_ROLE_DEVICE 0
static int active_host,blocked,pending_restore,touched,calibrate,s_uncertain,s_code,role;
static unsigned int ceiling_ma,ac_ceiling_ma=500,write_count;
static unsigned long long clock_ms;
static int fail,missing,bad_cfg;
static struct {int event;} ctl_l;
static struct f2_state shadow;
static struct observation hw;
static struct f2_input in;
static int wr(int v){
 assert(v==20 || (v>hw.c0 && v<=(active_host?36:48) && (active_host || (hw.a==63 && hw.b==67 && !role && !touched)) && !ctl_l.event));
 if (fail==1) return -1;
 if (fail==2 && v>20) return 0;
 hw.c0=v;
 return fail==3?-1:0;
}
#define rd(d,r) (missing?-1:hw.c0)
#define i2c_smbus_write_byte_data(d,r,v) wr(v)
#define observe(a) (*(a)=hw)
static unsigned long long l_now(void){return clock_ms;}
static bool controls(int a,int b){return role?(a==9 && b==0x36):(a==0 && b==0x33);}
static int r_config_ok(void){return !bad_cfg;}
#include "thost.h"
#include "u.h"
static void init(int cal,int ma){
 clock_ms=1000;
 hw=(struct observation){32,65,0,96,49,5,45,20,0,12,93};
 in=(struct f2_input){.valid=1,.battery_ok=1,.temp=300,.uv=3750000};
 shadow=(struct f2_state){0};
 active_host=touched=role=1;
 calibrate=cal; ceiling_ma=ma;
 s_code=20; s_uncertain=blocked=pending_restore=fail=missing=bad_cfg=ctl_l.event=write_count=0;
 t_clear();
}
static void poll_n(int n){
 while(n-->0){
    struct observation x=hw;
    clock_ms+=250;
    s_tick(&x,&in,1);
 }
}
static void weak(void){
 hw.b3=0; hw.b2=28; poll_n(1);
 assert(hw.c0==20);
 role=touched=active_host=0;
 poll_n(4); hw.b3=96; hw.b2=93;
 role=touched=active_host=1;
}
static void ac_init(int ma){
 init(0,750);
 active_host=touched=role=0;
 hw.a=63;hw.b=67;ac_ceiling_ma=ma;
}
static void ac_tests(void){
 int n;
 for(n=0;n<2000;n++){
   ac_init(n);
   assert(u_params_ok()==(n>=500 && n<=1200 && n%25==0));
 }
 for(n=500;n<=1200;n+=25){
   ac_init(n);poll_n(232);
   assert(hw.c0==n/25 && tr.stable==hw.c0 && !strcmp(u_profile(),"AC"));
   poll_n(6968);assert(hw.c0==n/25 && !tr.locked);poll_n(1);
   assert(hw.c0==20 && tr.locked && !strcmp(tr.reason,"AC_TIMEOUT"));
   poll_n(100);assert(hw.c0==20);
 }
 for(n=37;n<=48;n++){
    ac_init(n*25);poll_n(232);assert(hw.c0==n);
    hw.byp=8;poll_n(1);assert(hw.c0==20 && tr.locked);
    ac_init(n*25);poll_n(232);s_stop();assert(hw.c0==20 && tr.locked);
    ac_init(n*25);poll_n(232);clock_ms+=900;s_deadline_fn(NULL);
    assert(hw.c0==20 && tr.locked);
 }
 for(n=0;n<256;n++){
    ac_init(900); hw.b=n;poll_n(40);
    assert((hw.c0>20)==(n==67));
    ac_init(900); hw.a=n;poll_n(40);
    assert((hw.c0>20)==(n==63));
 }
 for(n=0;n<17;n++){
    ac_init(900);poll_n(60);assert(hw.c0==32);
    switch(n){
    case 0: hw.b=65;break;
    case 1: hw.b=65;hw.a=32;role=touched=active_host=1;break;
    case 2: hw.byp=8;break;
    case 3: hw.b3=0;break;
    case 4: hw.b4=51;break;
    case 5: hw.b7=4;break;
    case 6: in.temp=360;break;
    case 7: in.uv=4200000;break;
    case 8: in.valid=0;break;
    case 9: in.battery_ok=0;break;
    case 10: shadow.gap=1;break;
    case 11: role=1;break;
    case 12: s_stop();ctl_l.event=1;break;
    case 13: clock_ms+=900;s_deadline_fn(NULL);break;
    case 14: hw.b2=29;break;
    case 15: hw.b9=44;break;
    case 16: hw.c2=1;break;
    }
    poll_n(2);assert(hw.c0==20 && tr.locked);
 }
 ac_init(900);poll_n(60);
 hw=(struct observation){63,0,0,0,72,5,45,32,0,12,29};
 poll_n(1);assert(hw.c0==20);poll_n(16);assert(!tr.locked);
 hw=(struct observation){32,65,0,96,49,5,45,20,0,12,93};
 active_host=touched=role=1;poll_n(120);
 assert(hw.c0==30 && tr.cap==30 && !strcmp(u_profile(),"OTG"));
 active_host=touched=role=0;hw.a=63;hw.b=67;poll_n(30);
 assert(hw.c0==20 && tr.locked);
 ac_init(900);poll_n(60);fail=1;s_stop();
 assert(s_uncertain && hw.c0==32);
 ac_init(900);fail=3;poll_n(20);assert(hw.c0==20 && tr.locked);
 ac_init(900);poll_n(60);fail=2;poll_n(20);
 assert(hw.c0==20 && tr.locked && !s_uncertain);
 ac_init(900);poll_n(60);hw.c0=31;poll_n(1);
 assert(hw.c0==31 && s_uncertain);
 ac_ceiling_ma=500;
 puts("TEST35W3 AC PASS: caps, timeout, 512 MUIC cases, profile transitions, guards, recovery");
}
#include "boot_test.inc"
int main(void){
 int n,j;
 boot_tests(); ac_tests();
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
 puts("W1 B9 cold boot + AC/OTG guard PASS");
 for(n=20;n<=36;n++){
   init(0,n*25); poll_n(200);
   assert(hw.c0==n && tr.stable==n && !strcmp(tr.phase,"HOLD"));
   poll_n(200); assert(hw.c0==n);
 }
 init(1,500); poll_n(200); assert(hw.c0==36 && tr.stable==36);
 weak(); poll_n(200); assert(hw.c0==34 && tr.failures==1);
 weak(); poll_n(200); assert(hw.c0==20 && tr.locked);
 hw=(struct observation){63,0,0,0,72,5,45,20,0,12,29};
 active_host=touched=role=0;
 poll_n(11);assert(tr.locked);poll_n(4);assert(!tr.locked && !tr.failures);
 for(n=24;n<=36;n++){
    if(n<32 && n%4)continue;
    init(1,500);
    for(j=0;j<180 && hw.c0<n;j++)poll_n(1);
    assert(hw.c0==n);
    int prior=tr.stable;
    weak();poll_n(200);
    assert(hw.c0==(prior>22?prior-2:20));
 }
 for(j=0;j<16;j++){
   init(1,500);poll_n(60);assert(hw.c0==32);
   switch(j){
   case 0: hw.byp=8; break;
   case 1: hw.b3=64; break;
   case 2: in.valid=0;break;
   case 3: in.temp=360;break;
   case 4: role=0;break;
   case 5: in.battery_ok=0;break;
   case 6: in.uv=4200000;break;
   case 7: blocked=1;break;
   case 8: hw.b7=4;break;
   case 9: hw.c2=1;break;
   case 10: shadow.gap=1;break;
   case 11: shadow.elapsed=36000;break;
   case 12: clock_ms+=800;s_deadline_fn(NULL);break;
   case 13: clock_ms+=800;break;
   case 14: s_stop();ctl_l.event=1;break;
   case 15: hw.b4=51;break;
   }
   poll_n(20); assert(hw.c0==20 && tr.locked);
 }
 for(j=1;j<=3;j++){
   init(1,500);fail=j;poll_n(20);assert(hw.c0==20 && tr.locked);
 }
 init(1,500);poll_n(60);fail=1;s_stop();
 assert(s_uncertain && hw.c0==32 && write_count==6);
 fail=0;s_stop();assert(!s_uncertain && hw.c0==20);
 init(1,500);poll_n(60);hw.c0=16;poll_n(2);assert(hw.c0==16 && s_uncertain);
 init(1,500);poll_n(60);missing=1;s_stop();assert(s_uncertain && write_count==3);
 puts("TEST35W3 OTG PASS: caps, hold, calibration, fallback, disconnect, guards, PM and I/O errors");
}
