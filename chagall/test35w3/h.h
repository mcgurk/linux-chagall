/* SPDX-License-Identifier: GPL-2.0 */
/* Match only the three measured CHGR-off signatures. Never infer ownership. */
static int h_known(const struct observation *x)
{
    if (x->b7!=4 || x->a!=63 || x->byp || x->c2 || (x->b4!=56 && !(x->b4==72 && x->b==0)) ||
        x->b9!=45 || x->c0!=72 || x->bd!=12)
        return 0;
    return (x->b==0 && x->b2==29 && x->b3==0) ||
           (x->b==67 && x->b2==93 && x->b3==96);
}
static const char *h_flow(int valid, int ua)
{
    if (!valid) return "UNKNOWN";
    if (ua < -10000) return "OUT_OF_BATTERY";
    if (ua > 10000) return "INTO_BATTERY";
    return "NEAR_ZERO";
}
static const char *h_mode(const struct observation *x)
{
    if (x->b7==5) return "CHGR_ON";
    return h_known(x) ? "CHGR_OFF_BUCK_ON" : "UNRECOGNIZED";
}
static const char *h_step(struct f2_state *s, struct f2_input in,
                          unsigned long long now, const struct observation *x)
{
    const char *d;
    if (!h_known(x)) return f2_step(s,in,now);
    d=f3_step(s,in,now,1);
    if (strcmp(d,"HOLD_OBSERVED_CHECK_CURRENT")) return d;
    if (in.ua > 10000) return "HOLD_POSITIVE_REVIEW";
    if (in.ua < -10000) return "HOLD_NET_DISCHARGE";
    return "HOLD_NEAR_ZERO";
}
