static int s_host(const struct observation *x)
{
    struct observation t=*x;
    if (x->c0!=READ_ONCE(s_code) || READ_ONCE(s_uncertain)) return 0;
    t.c0=20;
    return r_host(&t);
}
