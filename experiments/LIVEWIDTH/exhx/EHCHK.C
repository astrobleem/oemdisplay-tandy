#include <assert.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include "EHTXN.H"

static const EH_VIEW fixed={320,200,0,0}, home={640,256,0,0}, farview={640,256,320,56};
enum {
    NO_FAIL, NO_LOCK, STALE, WRONG_LAYOUT, WINDOW_UNSAFE, DC_UNSAFE,
    PARTIAL, VERIFY_NEW, RESTORE_WRITE, RESTORE_ORIGIN, VERIFY_OLD
};
typedef struct {
    EH_VIEW actual;
    int fail, pins, begins, admits, applied, restored, ends, seenverify;
    EH_TXN *state;
} LAB;

static int begin(void *p,EH_VIEW *o)
{
    LAB *l=(LAB *)p;
    ++l->begins;
    if(l->fail==NO_LOCK) return 0;
    assert(!l->pins);
    l->pins=1;
    *o=l->actual;
    if(l->fail==STALE) o->x=o->x==0?8:0;
    return 1;
}
static int admit(void *p,const EH_VIEW *v)
{
    LAB *l=(LAB *)p;
    assert(l->pins && eh_view_valid(v));
    ++l->admits;
    return l->fail!=WINDOW_UNSAFE && l->fail!=DC_UNSAFE;
}
static int apply(void *p,const EH_VIEW *v)
{
    LAB *l=(LAB *)p;
    assert(l->pins);
    ++l->applied;
    l->actual=*v;
    /* Even a callback returning zero may already have changed dimensions. */
    return l->fail!=PARTIAL && l->fail!=RESTORE_WRITE &&
           l->fail!=RESTORE_ORIGIN && l->fail!=VERIFY_OLD;
}
static int verify(void *p,const EH_VIEW *v)
{
    LAB *l=(LAB *)p;
    assert(l->pins);
    ++l->seenverify;
    if(l->fail==WRONG_LAYOUT || (l->fail==VERIFY_NEW && !l->restored && l->applied) ||
       (l->fail==VERIFY_OLD && l->restored)) return 0;
    return l->actual.w==v->w && l->actual.h==v->h &&
           l->actual.x==v->x && l->actual.y==v->y;
}
static int restore(void *p,const EH_VIEW *v)
{
    LAB *l=(LAB *)p;
    assert(l->pins && l->applied);
    ++l->restored;
    if(l->fail==RESTORE_WRITE) return 0;
    l->actual=*v;
    if(l->fail==RESTORE_ORIGIN) l->actual.x=0;
    return 1;
}
static void end(void *);
static const EH_OPS ops={begin,admit,apply,verify,restore,end};

static void end(void *p)
{
    LAB *l=(LAB *)p;
    assert(l->pins && l->state->busy);
    if(!l->state->poisoned)
        assert(eh_switch(l->state,&ops,l,&l->actual,0)==EH_BUSY);
    l->pins=0;
    ++l->ends;
}
static void reset(LAB *l,EH_TXN *s,int mode,const EH_VIEW *start)
{
    memset(l,0,sizeof(*l));s->busy=s->poisoned=0;
    l->state=s;l->actual=*start;l->fail=mode;
}
static void transaction(void)
{
    LAB l; EH_TXN s; int i;
    reset(&l,&s,NO_FAIL,&fixed);
    assert(eh_switch(&s,&ops,&l,&fixed,0)==EH_NO_CHANGE);
    assert(!l.admits && !l.applied && !l.restored && l.ends==1);
    assert(eh_switch(&s,&ops,&l,&fixed,1)==EH_CHANGED);
    assert(l.actual.w==640 && l.actual.h==256 && l.actual.x==0 && l.actual.y==0);
    assert(eh_switch(&s,&ops,&l,&home,0)==EH_CHANGED);
    assert(l.actual.w==320 && l.actual.h==200 && l.actual.x==0 && l.actual.y==0);
    for(i=NO_LOCK;i<=DC_UNSAFE;++i) {
        reset(&l,&s,i,&farview);
        assert(eh_switch(&s,&ops,&l,&farview,0)==EH_REFUSED);
        assert(!l.applied && !l.restored && !l.pins);
        assert(l.ends==(i!=NO_LOCK));
    }
    for(i=PARTIAL;i<=VERIFY_NEW;++i) {
        reset(&l,&s,i,&farview);
        assert(eh_switch(&s,&ops,&l,&farview,0)==EH_ROLLED_BACK);
        assert(l.restored==1 && l.actual.x==320 && l.actual.y==56);
        assert(l.actual.w==640 && l.actual.h==256 && l.ends==1 && !l.pins);
    }
    for(i=RESTORE_WRITE;i<=VERIFY_OLD;++i) {
        reset(&l,&s,i,&farview);
        assert(eh_switch(&s,&ops,&l,&farview,0)==EH_ROLLBACK_FAILED && s.poisoned);
        assert(eh_switch(&s,&ops,&l,&l.actual,1)==EH_REFUSED && l.begins==1);
        assert(l.ends==1 && !l.pins);
    }
}
static void geometry(void)
{
    EH_RECT usable={10,10,310,190}, parked={350,201,525,245},
        app={288,170,482,245}, out={0,0,0,0}, extreme={INT_MIN,INT_MIN,INT_MAX,INT_MAX};
    EH_VIEW bad={320,256,0,0}, badpan={640,256,321,56}, align={640,256,159,28};
    EH_WINDOW w;
    w.kind=EH_NORMAL; w.current=usable; w.saved=parked;
    w.current_known=w.saved_known=1;
    assert(!eh_view_valid(&bad) && !eh_view_valid(&badpan));
    assert(!eh_view_valid(&align)); align.x=160; align.y=27;
    assert(!eh_view_valid(&align));
    assert(eh_window_fits(&w,&fixed));
    w.saved_known=0; w.kind=EH_ZOOMED; assert(!eh_window_fits(&w,&fixed));
    w.saved_known=1;
    for(w.kind=EH_ZOOMED;w.kind<=EH_HIDDEN;++w.kind) {
        assert(eh_window_fits(&w,&farview));
        assert(!eh_window_fits(&w,&fixed));
    }
    w.kind=EH_HIDDEN;w.saved=usable;assert(eh_window_fits(&w,&fixed));
    w.kind=77;assert(!eh_window_fits(&w,&fixed));
    assert(eh_effective_clip(&app,&fixed,&out)==1 &&
           out.left==288 && out.top==170 && out.right==320 && out.bottom==200);
    assert(eh_effective_clip(&app,&home,&out)==1 &&
           out.right==482 && out.bottom==245);
    assert(app.right==482 && app.bottom==245);
    assert(eh_effective_clip(&parked,&fixed,&out)==0 && out.right==0 && out.bottom==0);
    assert(eh_effective_clip(&extreme,&fixed,&out)==1 && out.right==320 && out.bottom==200);
    assert(eh_effective_clip(&extreme,&home,&extreme)==-1);
}
int main(void)
{
    geometry();transaction();
    puts("EX/HX C89 contract checks passed (no driver or Win16 execution).");
    return 0;
}
