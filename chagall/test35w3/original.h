struct observation {
    int a,b,byp,b3,b4,b7,b9,c0,c2,bd,b2;
};
static enum source old_classify(const struct observation *x)
{
        int a=x->a, b=x->b, byp=x->byp, d=x->b3;
        int mode=x->b7, boost=x->c2;

        if (a < 0 || b < 0 || byp < 0 || d < 0 || mode < 0 || boost < 0 ||
            byp || mode != 5 || boost) {
                pr_warn_ratelimited("TEST29G4 fault S1=%d S2=%d BYP=%d B3=%d B7=%d C2=%d\n",
                                    a, b, byp, d, mode, boost);
                return G4_FAULT;
        }
        if (a == 0x3f && !b && !(d & 0x60))
                return G4_OFF;
        if (a == 0x20 && !b && !(d & 0x60))
                return G4_DRY;
        if ((d & 0x60) != 0x60)
                return G4_OTHER;
        if (a == 0x20 && b == 0x41)
                return G4_POWERED;
        if (a == 0x3f && b == 0x41)
                return G4_PC;
        if (a == 0x3f && b == 0x43)
                return G4_WALL;
        return G4_OTHER;
}

