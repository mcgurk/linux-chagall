#include <assert.h>
#include <string.h>
#include "shadow.h"
int main(void)
{
    struct f2_state s={0};
    struct f2_input x={1,1,291,4034000,-301000,96,49,0,5,0,1,0,0};
    unsigned long long t=0;
#define CHECK(msg) assert(!strcmp(f2_step(&s,x,t++),msg))
    CHECK("NET_DISCHARGE");
    x.temp=450; CHECK("WOULD_HOLD_TEMP");
    x.temp=401; CHECK("WOULD_HOLD_TEMP");
    x.temp=400; CHECK("NET_DISCHARGE");
    x.temp=100; CHECK("WOULD_HOLD_TEMP");
    x.temp=149; CHECK("WOULD_HOLD_TEMP");
    x.temp=150; CHECK("NET_DISCHARGE");
    x.valid=0; CHECK("READ_ERROR");
    x.valid=1; x.temp=120; CHECK("TEMP_HISTORY_UNKNOWN");
    x.temp=290; x.byp=8; CHECK("PMIC_REVIEW");
    x.byp=0; x.ua=909687; x.b4=50; CHECK("NET_NONNEGATIVE");
    x.uv=4350001; CHECK("VOLTAGE_REVIEW");
    x.uv=4034000; x.high_usb=1; CHECK("HIGH_INPUT_LIMIT");
    x.high_usb=0; x.b4=51; CHECK("PMIC_FULL_INDICATION");
    x.b4=49; x.battery_ok=0; CHECK("BATTERY_ALERT");
    x.battery_ok=1; x.b3=64; CHECK("INPUT_REVIEW");
    x.b3=96;
    while(t<36000) CHECK("NET_NONNEGATIVE");
    CHECK("WOULD_HOLD_10H");
    t+=6; CHECK("SAMPLE_GAP");
    x.off=1; x.external=0; x.b3=0;
    for(int k=0;k<3;k++) CHECK("SAMPLE_GAP");
    CHECK("NO_INPUT");
    assert(!s.session && !s.elapsed);
    return 0;
}
