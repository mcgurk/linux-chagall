/* SPDX-License-Identifier: GPL-2.0 */
struct i_track { unsigned int stable; unsigned long long last; };
static int i_transient(const struct observation *x, enum source prev)
{
    if (prev==G4_WALL)
        return x->a==63 && x->b==67 && x->b2==29 && x->b3==0 &&
               x->b4==56 && !x->byp && x->b7==4 && x->b9==45 &&
               x->c0==72 && !x->c2 && x->bd==12;
    if (prev==G4_OFF && x->a==63 && x->b==67 && x->b2==93 &&
        x->b3==96 && x->b4==72 && !x->byp && x->b7==4 &&
        x->b9==45 && x->c0==72 && !x->c2 && x->bd==12)
        return 1;
    return prev==G4_OFF && x->a==63 && (x->b==72 || x->b==0) &&
           x->b2==93 && x->b3==96 && (x->b4==56 || x->b4==72) && !x->byp &&
           x->b7==4 && x->b9==45 && x->c0==72 && !x->c2 && x->bd==12;
}
static const char *i_watch(struct i_track *p, const struct observation *x,
        const struct f2_input *i, const char *decision, int device_ok,
        unsigned long long ms)
{
    if (!device_ok || !h_known(x) || x->b!=67 || !i->valid ||
        !i->battery_ok || !i->external || i->off ||
        i->temp<200 || i->temp>350 || i->uv<3700000 || i->uv>4150000 ||
        i->ua < -10000 || i->ua > 10000 ||
        strcmp(decision,"HOLD_NEAR_ZERO")) {
        p->stable=0;
        return "BLOCKED";
    }
    if (ms<=p->last || ms-p->last>800) p->stable=0;
    p->last=ms;
    if (p->stable<12) p->stable++;
    return p->stable==12 ? "WOULD_RESUME" : "QUALIFYING";
}
