/* SPDX-License-Identifier: GPL-2.0 */
#include "k.h"
/* Serialized by l_lock. Keep the first terminal reason. */
struct l_ctl {
    struct k_run run;
    int event;
    const char *via;
    unsigned long long ended;
};
static void l_update(struct l_ctl *c, unsigned long long ms, int event,
                     int eligible, const char *decision, int timer)
{
    if (event && !c->event) c->event=event;
    if (c->run.done) return;
    if (timer) {
        if (!c->run.running || ms<c->run.began || ms-c->run.began<5000) return;
        k_stop(&c->run,"TIMEOUT_5S");
    } else {
        k_tick(&c->run,ms,c->event,eligible,decision);
    }
    if (c->run.done) {
        c->ended=ms;
        c->via=event?"NOTIFIER":timer?"DELAYED_WORK":"POLL";
    }
}
