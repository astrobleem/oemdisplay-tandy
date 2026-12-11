#ifndef CGOWNER_H
#define CGOWNER_H
#include "PANTGT.H"

#define CGQMAX 8
#define CG_OFF 0
#define CG_FIXED 1
#define CG_FULL 2
#define CG_NOTICE 1
#define CG_MOVE 2
typedef struct {
    unsigned long generation;
    int state, x, y, stale, overflow;
    int n, queue[CGQMAX];
} CGOWNER;

/* Zero is never a valid input token. At exhaustion stay closed forever.
 * The sole geometry writer calls Fence before each actual transition; polling
 * alone cannot see a complete fixed/full round trip between two timer ticks. */
static void cgFence(CGOWNER *s){
    if(s->generation<0xffffffffUL)++s->generation;
    s->n=0;
    s->state=CG_OFF;
}
static int cgObserve(CGOWNER *s,int queried,int w,int h,int vw,int vh,int x,int y){
    int next=CG_OFF;
    if(queried&&vw==160&&vh==100){
        if(w==160&&h==100&&!x&&!y)next=CG_FIXED;
        if(w==320&&h==200&&x>=0&&x<=160&&!(x&7)&&y>=0&&y<=100)next=CG_FULL;
    }
    if(s->state!=next)cgFence(s);
    if(s->generation==0xffffffffUL)return CG_OFF;
    s->state=next;
    if(next){s->x=x;s->y=y;}
    return next;
}
static unsigned long cgToken(const CGOWNER *s){
    return s->state==CG_FULL?s->generation:0;
}
static void cgCount(int *counter){if(*counter<32767)++*counter;}
static int cgEnqueue(CGOWNER *s,unsigned long at,int action){
    if(action<PK_HOME||action>PK_SETTINGS||s->state!=CG_FULL||!at||at!=cgToken(s)){
        cgCount(&s->stale);return 0;
    }
    if(s->n==CGQMAX){cgCount(&s->overflow);return 0;}
    s->queue[s->n++]=action;
    return 1;
}
/* A bounded consumer. Actions are applied only by the owning timer, never in
 * an input handler. Settings is just a separate edge for the UI to observe. */
static int cgTake(CGOWNER *s,int endX,int endY,int *x,int *y){
    int i,result=0;
    PANTARGET target;
    if(s->state!=CG_FULL){s->n=0;return 0;}
    PanTargetInit(&target,s->x,s->y,160,100,40,25,8,1);
    for(i=0;i<s->n;i++){
        if(s->queue[i]==PK_SETTINGS)result|=CG_NOTICE;
        else PanTargetCommand(&target,s->queue[i],endX,endY);
    }
    s->n=0;
    *x=target.x;*y=target.y;
    if(*x!=s->x||*y!=s->y)result|=CG_MOVE;
    return result;
}
#endif
