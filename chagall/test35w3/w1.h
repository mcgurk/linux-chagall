static int boot_b9=45;
/* SPDX-License-Identifier: GPL-2.0 */
static int r_base(const struct observation *x)
{
 return !x->byp && x->b7==5 && (boot_b9==12 || boot_b9==45) && x->b9==boot_b9 && !x->c2 && x->bd==12;
}
static int r_open(const struct observation *x,int limit)
{
 return r_base(x) && x->a==63 && !x->b && x->b2==29 && !x->b3 &&
        (x->b4==56 || x->b4==72) && x->c0==limit;
}
static int r_host(const struct observation *x)
{
 return r_base(x) && x->a==32 && x->b==65 && x->b2>=0 &&
        (x->b2&64) && x->b3==96 && x->b4>=0 && x->c0==20;
}
