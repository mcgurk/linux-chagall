/* One bounded trial. Units are register codes and boottime ms. */
static int s_next(int code,unsigned long long elapsed,unsigned long long gap,int good)
{
 if (!good || gap>800 || elapsed>=22000) return 20;
 if (code==20 && elapsed>=3000) return 24;
 if (code==24 && elapsed>=6000) return 28;
 if (code==28 && elapsed>=9000) return 32;
 if (code==32 && elapsed>=12000) return 36;
 return code;
}
