#include "EHTXN.H"

static int same(const EH_VIEW *a,const EH_VIEW *b)
{
    return a->w==b->w && a->h==b->h && a->x==b->x && a->y==b->y;
}

int eh_view_valid(const EH_VIEW *v)
{
    if(!v) return 0;
    if(v->w==EH_W_FIXED && v->h==EH_H_FIXED) return v->x==0 && v->y==0;
    /* HPXY's existing converter normalizes x to a multiple of eight
     * and y to a multiple of four. Verify observed, not requested, origins. */
    return v->w==EH_W_FULL && v->h==EH_H_FULL &&
           v->x>=0 && v->x<=EH_W_FULL-EH_W_FIXED &&
           v->y>=0 && v->y<=EH_H_FULL-EH_H_FIXED &&
           v->x%8==0 && v->y%4==0;
}

static int shape(const EH_RECT *r)
{
    return r && r->left<r->right && r->top<r->bottom;
}

static int fits(const EH_RECT *r,const EH_VIEW *v)
{
    return shape(r) && r->left>=0 && r->top>=0 &&
           r->right<=v->w && r->bottom<=v->h;
}

int eh_window_fits(const EH_WINDOW *w,const EH_VIEW *dest)
{
    if(!w || !eh_view_valid(dest)) return 0;
    if(w->kind==EH_NORMAL) return w->current_known==1 && fits(&w->current,dest);
    /* Maximized/current rectangle is not the normal rectangle. For hidden
     * windows, unknown saved placement is a refusal, not permission. */
    if(w->kind!=EH_ZOOMED && w->kind!=EH_ICONIC && w->kind!=EH_HIDDEN) return 0;
    return w->saved_known==1 && fits(&w->saved,dest);
}

int eh_effective_clip(const EH_RECT *app,const EH_VIEW *view,EH_RECT *out)
{
    EH_RECT q;
    if(!out || app==out || !shape(app) || !eh_view_valid(view)) return -1;
    q.left=app->left>0?app->left:0;
    q.top=app->top>0?app->top:0;
    q.right=app->right<view->w?app->right:view->w;
    q.bottom=app->bottom<view->h?app->bottom:view->h;
    if(!shape(&q)) {
        q.left=q.top=q.right=q.bottom=0;
        *out=q;
        return 0;
    }
    *out=q;
    return 1;
}

enum EH_RESULT eh_switch(EH_TXN *state,const EH_OPS *op,void *ctx,
                         const EH_VIEW *seen,int full)
{
    EH_VIEW target,old;
    enum EH_RESULT result=EH_REFUSED;
    if(!state || !op || !op->begin || !op->admit || !op->apply ||
       !op->verify || !op->restore || !op->end || !eh_view_valid(seen) ||
       (full!=0 && full!=1) || state->poisoned) return EH_REFUSED;
    if(state->busy) return EH_BUSY;
    /* Mark busy before any callback, including begin/end; no reentrancy. */
    state->busy=1;
    if(!op->begin(ctx,&old)) goto done;
    if(!eh_view_valid(&old) || !same(&old,seen) || !op->verify(ctx,&old)) goto release;
    if((old.w==EH_W_FULL)==full) {
        result=EH_NO_CHANGE;
        goto release;
    }
    target.w=full?EH_W_FULL:EH_W_FIXED;
    target.h=full?EH_H_FULL:EH_H_FIXED;
    target.x=target.y=0;
    if(!op->admit(ctx,&target)) goto release;
    if(op->apply(ctx,&target) && op->verify(ctx,&target)) result=EH_CHANGED;
    else if(op->restore(ctx,&old) && op->verify(ctx,&old)) result=EH_ROLLED_BACK;
    else {
        /* Do not permit a second switch over unverified shared state. */
        state->poisoned=1;
        result=EH_ROLLBACK_FAILED;
    }
release:
    op->end(ctx);
done:
    state->busy=0;
    return result;
}
