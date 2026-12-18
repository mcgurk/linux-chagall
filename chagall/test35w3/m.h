/* SPDX-License-Identifier: GPL-2.0 */
/* RAM-only model. No callbacks to a physical bus. Caller holds l_lock. */
#include "l.h"
struct m_bus {
    unsigned int on, starts, stops;
    unsigned int span, attempts;
    const char *phase;
};
/* Per direction: write error, discarded write, read error, wrong readback.
 * A write error can occur even after the simulated device changed state. */
static int m_io(struct m_bus *b, unsigned int on, unsigned int flags)
{
    if (!(flags & 2)) b->on=on;
    if (flags & 4) return 0;
    return !(flags & 9) && b->on==on;
}
static void m_update(struct l_ctl *c, struct m_bus *b, unsigned int flags,
                     unsigned long long ms, int event, int ok,
                     const char *decision, int timer)
{
    int was=c->run.running;
    if (event==3 && !c->run.done) {
        k_stop(&c->run,"UNLOAD");
        c->ended=ms;
        c->via="EXIT";
    } else {
        l_update(c,ms,event==3?0:event,ok,decision,timer);
    }
    if (!was && c->run.running) {
        b->starts++;
        if (m_io(b,1,flags&15)) {
            b->phase="MOCK_ON";
            return;
        }
        k_stop(&c->run,"MOCK_START_ERROR");
        c->ended=ms;
        c->via="POLL";
        /* Even an ambiguous start must enter the stop path. */
        was=1;
    }
    if (was && c->run.done) {
        b->stops++;
        /* RAM only. Zero span preserves single-attempt replay fixtures.
         * Span 3 injects the stop mask on all three attempts. */
        b->phase="MOCK_STOP_UNCERTAIN";
        do {
            unsigned int mask=(flags>>4)&15;
            if (b->span && b->attempts>=b->span) mask=0;
            b->attempts++;
            if (m_io(b,0,mask)) {
                b->phase=b->attempts==1 ? "MOCK_OFF_VERIFIED" :
                                          "MOCK_OFF_RECOVERED";
                break;
            }
        } while (b->span && b->attempts<3);
    }
}
