/* SPDX-License-Identifier: GPL-2.0 */
/* Ownership must come from an independently verified action, never B7 alone.
 * Production F3 monitor always passes zero. */
static int f3_wall(const struct observation *x)
{
    return x->a == 63 && x->b == 67 && !x->byp && !x->c2 &&
           x->b3 == 96 && x->b2 >= 0 && x->b2 <= 255 &&
           (x->b2 & 64) && x->b4 >= 0 && x->b4 <= 255 &&
           (x->b4 & 112) == 48 && x->b9 == 45 &&
           (x->c0 == 20 || x->c0 == 72) && x->bd == 12;
}
static int f3_expected(const struct observation *x, int owned)
{
    return owned && x->b7 == 4 && f3_wall(x);
}
static const char *f3_baseline(const struct observation *x,
                               const struct f2_input *in,
                               const struct f2_state *s)
{
    if (!in->valid || !in->battery_ok || s->thermal != 1 || s->gap ||
        s->elapsed >= 36000 || in->temp < 150 || in->temp > 400 ||
        in->uv < 3450000 || in->uv > 4350000)
        return "REVIEW";
    if (!f3_wall(x) || x->b7 != 5 || !in->external ||
        (x->b4 != 49 && x->b4 != 50)) return "NO_AC_BASELINE";
    return in->ua > 0 ? "AC_NET_POSITIVE" : "AC_NO_NET_CHARGE";
}
