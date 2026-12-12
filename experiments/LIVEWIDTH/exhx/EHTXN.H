#ifndef EHTXN_H
#define EHTXN_H

/* Plain C89 policy for an opt-in Tandy EX/HX geometry transaction.
 * This declares no Win16 ABI and does not write display or Windows state. */
#define EH_W_FIXED 320
#define EH_H_FIXED 200
#define EH_W_FULL  640
#define EH_H_FULL  256

typedef struct { int w,h,x,y; } EH_VIEW;
typedef struct { int left,top,right,bottom; } EH_RECT;

#define EH_NORMAL 1
#define EH_ZOOMED 2
#define EH_ICONIC 3
#define EH_HIDDEN 4

/* Must be populated for every application top-level, including hidden
 * tracked windows. Their task/handle identities are checked by the bridge. */
typedef struct {
    int kind;
    int current_known,saved_known;
    EH_RECT current,saved;
} EH_WINDOW;

typedef struct {
    /* begin: binds and pins exact display, USER/GDI and backing ownership;
     * verifies all getters against a consistent tuple. On zero, unlock all. */
    int (*begin)(void *, EH_VIEW *);
    /* admit: read-only placement/DC checks while pins are held. */
    int (*admit)(void *, const EH_VIEW *);
    /* apply: may have partially mutated on zero. Must send no task/window
     * messages during the low-level publish, with prebuilt regions. */
    int (*apply)(void *, const EH_VIEW *);
    /* verify: independently check driver/view origin, GDI, USER, desktop,
     * clips and protected state. Must not call apply or dispatch app messages. */
    int (*verify)(void *, const EH_VIEW *);
    /* restore: restore exact pinned snapshot including OLD viewport origin,
     * held records and default regions, even after a partial apply. */
    int (*restore)(void *, const EH_VIEW *);
    /* end: release every pin/owned handle exactly once, after verification. */
    void (*end)(void *);
} EH_OPS;

typedef struct { int busy, poisoned; } EH_TXN;
enum EH_RESULT {
    EH_REFUSED=0, EH_CHANGED=1, EH_NO_CHANGE=2, EH_ROLLED_BACK=3,
    EH_ROLLBACK_FAILED=4, EH_BUSY=5
};

int eh_view_valid(const EH_VIEW *);
int eh_window_fits(const EH_WINDOW *, const EH_VIEW *);
int eh_effective_clip(const EH_RECT *, const EH_VIEW *, EH_RECT *);
enum EH_RESULT eh_switch(EH_TXN *state, const EH_OPS *ops, void *context,
                         const EH_VIEW *seen, int full);

#endif
