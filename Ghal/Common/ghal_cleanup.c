/*
 * ghal_cleanup.c -- what drivers changed in the host, given back at the
 * end (CInclude/ghal.h, ghal_cleanup).  The same on every host; the
 * backends run the list from ghal_exit and their fault paths, and the
 * C library's exit runs it through atexit.
 */
#include <stdlib.h>
#include "ghal_internal.h"

#define MAX_CLEANUP 16

static struct {
    ghal_cleanup_fn fn;
    void *ctx;
} entries[MAX_CLEANUP];
static int count;
static int registered;

static void cleanup_at_exit(void)
{
    (void) ghal_cleanup_run();
}

ghal_status ghal_cleanup_add(ghal_cleanup_fn fn, void *ctx)
{
    int i;

    if (!fn)
        return GHAL_ERR_INVAL;
    ghal_crit_enter();
    for (i = 0; i < count; i++)
        if (entries[i].fn == fn && entries[i].ctx == ctx) {
            ghal_crit_leave();
            return GHAL_OK;
        }
    if (count == MAX_CLEANUP) {
        ghal_crit_leave();
        return GHAL_ERR_NOMEM;
    }
    entries[count].fn = fn;
    entries[count].ctx = ctx;
    count++;
    ghal_crit_leave();
    if (!registered) {
        registered = 1;
        atexit(cleanup_at_exit);
    }
    return GHAL_OK;
}

void ghal_cleanup_remove(ghal_cleanup_fn fn, void *ctx)
{
    int i;

    ghal_crit_enter();
    for (i = 0; i < count; i++)
        if (entries[i].fn == fn && entries[i].ctx == ctx) {
            for (; i + 1 < count; i++)
                entries[i] = entries[i + 1];
            count--;
            break;
        }
    ghal_crit_leave();
}

int ghal_cleanup_pending(void)
{
    return count != 0;
}

int ghal_cleanup_run(void)
{
    int ran = 0;

    /* no ghal_crit here: this runs at the end, possibly in a fault while
     * another thread holds it.  Each entry comes off the list before it
     * is called: once only, even if it faults or calls ghal_exit. */
    while (count > 0) {
        int n = --count;

        entries[n].fn(entries[n].ctx);
        ran++;
    }
    return ran;
}
