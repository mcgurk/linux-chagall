/* SPDX-License-Identifier: GPL-2.0 */
struct f2_state {
    int thermal, session, unplug, seen, gap;
    unsigned long long started, absent, last, elapsed;
};
struct f2_input {
    int valid, battery_ok, temp, uv, ua, b3, b4, byp, mode, boost;
    int external, off, high_usb;
};
static const char *f3_step(struct f2_state *s, struct f2_input x,
                           unsigned long long now, int expected_hold)
{
    if (s->seen && (now < s->last || now - s->last > 4)) {
        s->gap = 1;
        s->unplug = 0;
        s->thermal = 0;
    }
    s->seen = 1;
    s->last = now;
    if (!x.valid) {
        s->unplug = 0;
        s->thermal = 0;
        return "READ_ERROR";
    }
    if (x.temp <= 100 || x.temp >= 450)
        s->thermal = 2;
    else if (x.temp >= 150 && x.temp <= 400)
        s->thermal = 1;
    if (x.off) {
        if (!s->unplug)
            s->absent = now;
        s->unplug = 1;
        if (now - s->absent >= 3) {
            s->session = 0;
            s->gap = 0;
        }
    } else {
        s->unplug = 0;
        if (x.external && !s->session) {
            s->started = now;
            s->session = 1;
        }
    }
    s->elapsed = s->session ? now - s->started : 0;
    if (!x.battery_ok) return "BATTERY_ALERT";
    if (x.uv <= 0 || x.uv > 4350000) return "VOLTAGE_REVIEW";
    if (s->thermal == 2) return "WOULD_HOLD_TEMP";
    if (!s->thermal) return "TEMP_HISTORY_UNKNOWN";
    if (s->gap) return "SAMPLE_GAP";
    if ((x.mode != 5 && !(expected_hold && x.mode == 4)) || x.boost || x.byp) return "PMIC_REVIEW";
    if (x.off) return "NO_INPUT";
    if (!x.external || (x.b3 & 96) != 96) return "INPUT_REVIEW";
    if (s->elapsed >= 36000) return "WOULD_HOLD_10H";
    if ((x.b4 & 112) != 48) return "BATTERY_BITS_REVIEW";
    if (x.high_usb) return "HIGH_INPUT_LIMIT";
    if (expected_hold && x.mode == 4) return "HOLD_OBSERVED_CHECK_CURRENT";
    if ((x.b4 & 15) == 3 || (x.b4 & 15) == 4)
        return "PMIC_FULL_INDICATION";
    if ((x.b4 & 15) > 4) return "CHARGE_STATE_REVIEW";
    return x.ua < 0 ? "NET_DISCHARGE" : "NET_NONNEGATIVE";
}

static const char *f2_step(struct f2_state *s, struct f2_input x,
                           unsigned long long now)
{
    return f3_step(s,x,now,0);
}
