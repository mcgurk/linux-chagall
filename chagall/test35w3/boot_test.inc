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
