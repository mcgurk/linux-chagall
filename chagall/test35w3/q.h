/* SPDX-License-Identifier: GPL-2.0 */
/* Call under l_lock. Only a PM_SUSPEND_PREPARE can be vetoed. */
struct q_stats { unsigned int checks, vetoes; int last_error; };
static int q_event(struct q_stats *q,struct l_ctl *c,struct m_bus *b,
                   unsigned int flags,unsigned long long ms,int event,
                   int suspend_prepare,int enabled)
{
    m_update(c,b,flags,ms,event,0,"",0);
    if (event!=1 || !suspend_prepare) return 0;
    q->checks++;
    q->last_error=0;
    if (enabled && (b->on || (b->starts &&
        (!b->phase || (strcmp(b->phase,"MOCK_OFF_VERIFIED") &&
                       strcmp(b->phase,"MOCK_OFF_RECOVERED")))))) {
        q->vetoes++;
        q->last_error=-EIO;
    }
    return q->last_error;
}
