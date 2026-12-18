#include <stdio.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#define pr_warn_ratelimited(...) ((void)0)
enum source {G4_OFF,G4_PC,G4_WALL,G4_FAULT,G4_OTHER,G4_POWERED,G4_DRY};
#include "original.h"
#include "shadow.h"
#include "r.h"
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
static unsigned int ceiling_ma,write_count;
static unsigned long long clock_ms;
static int fail,missing,bad_cfg;
static struct {int event;} ctl_l;
static struct f2_state shadow;
static struct observation hw;
static struct f2_input in;
static int wr(int v){
 assert(v==20 || (v>hw.c0 && v<=36 && active_host && !ctl_l.event));
 if (fail==1) return -1;
 if (fail==2 && v>20) return 0;
 hw.c0=v;
 return fail==3?-1:0;
}
#define rd(d,r) (missing?-1:hw.c0)
#define i2c_smbus_write_byte_data(d,r,v) wr(v)
#define observe(a) (*(a)=hw)
static unsigned long long l_now(void){return clock_ms;}
static bool controls(int a,int b){return a==9 && b==0x36;}
static int r_config_ok(void){return !bad_cfg;}
#include "thost.h"
#include "t.h"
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
int main(void){
 int n,j;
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
 puts("TEST35T PASS: caps, hold, calibration, fallback, disconnect, guards, PM and I/O errors");
}
