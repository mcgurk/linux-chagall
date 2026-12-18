static enum source classify_mode(const struct observation *x, int owned)
{
        int a=x->a, b=x->b, byp=x->byp, d=x->b3;
        int mode=x->b7, boost=x->c2;

	if (a < 0 || b < 0 || byp < 0 || d < 0 || mode < 0 || boost < 0 ||
	    byp || (mode != 5 && !f3_expected(x, owned)) || boost) {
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


static enum source h_classify(const struct observation *x)
{
    if (h_known(x)) return x->b ? G4_WALL : G4_OFF;
    return classify_mode(x,0);
}
