/* Fixture only, always on the same real-mode Windows task as the shape writer.
 * Native mailbox and periodic timer, not a global hook or a production panel. */
#include "CGOWNER.H"
#define OWN_CMD (WM_USER+0x28)
#define OWN_TICK 1
static CGOWNER controller;
static unsigned moves,notices,ticks;
static HWND owner;
static int suspended, fault;
#ifdef CG_KEY_TRIAL
#include "CGKEYWIN.H"
#endif

static int ownerAvailable(void){
    return !FindWindow("CGAPan",0)&&!FindWindow("CGASlide",0)&&
        !FindWindow("XTPan",0)&&!FindWindow("XYOverviewControl",0);
}
static int ownSample(void){
    int in[2],out[6],ok;
    int w=GetDeviceCaps(screenDC,HORZRES),h=GetDeviceCaps(screenDC,VERTRES);
    in[0]=-1;in[1]=0;
    ok=Escape(screenDC,0x5860,sizeof(in),(LPSTR)in,(LPSTR)out)>0&&
        GetDeviceCaps(screenDC,NUMCOLORS)==16&&
        out[4]==w&&out[5]==h&&
        gate(1)==(WORD)w;
    return ok?cgObserve(&controller,1,w,h,out[2],out[3],out[0],out[1]):
        cgObserve(&controller,0,0,0,0,0,0,0);
}
long FAR PASCAL OwnerWnd(HWND w,UINT m,WPARAM a,LPARAM b){
    if(m==OWN_CMD){cgEnqueue(&controller,(unsigned long)b,(int)a);return 0;}
    if(m==WM_TIMER&&a==OWN_TICK){
        int work,x,y,ex=0,ey=0;
        RECT r;
        ++ticks;
        if(suspended||ownSample()!=CG_FULL){
#ifdef CG_KEY_TRIAL
            keyPoll(0,0);
#endif
            return 0;
        }
#ifdef CG_KEY_TRIAL
        keyPoll(1,cgToken(&controller));
#endif
        if(ownedInside&&IsWindow(ownedInside)){
            GetWindowRect(ownedInside,&r);
            ex=r.right-160;ey=r.bottom-100;
        }
        work=cgTake(&controller,ex,ey,&x,&y);
        if(work&CG_MOVE){
            if(!pan(1,320,200,x,y)||ownSample()!=CG_FULL||
                controller.x!=x||controller.y!=y){
                fault=1;suspended=1;cgFence(&controller);return 0;
            }
            ++moves;
        }
        if(work&CG_NOTICE)++notices;
        return 0;
    }
    if(m==WM_DESTROY){KillTimer(w,OWN_TICK);return 0;}
    return DefWindowProc(w,m,a,b);
}
static int ownQueue(int command){
    return PostMessage(owner,OWN_CMD,(WORD)command,(DWORD)cgToken(&controller));
}
static void ownDrain(void){
    unsigned n=0;
    MSG m;
    /* Dispatch only our mailbox, no unrelated application messages. */
    while(n++<64&&PeekMessage(&m,owner,OWN_CMD,OWN_CMD,PM_REMOVE))DispatchMessage(&m);
}
static int ownWait(void){
    MSG m;
    unsigned t=ticks;
    DWORD start=GetTickCount();
    /* At most one native timer callback, separate from input dispatch. */
    while(ticks==t && GetTickCount()-start<2000UL){
        if(PeekMessage(&m,owner,WM_TIMER,WM_TIMER,PM_REMOVE))DispatchMessage(&m);
    }
    return ticks!=t&&!fault;
}
static int ownSwitch(int w,int h,int x,int y,int force){
    LOCKMAP map;
    int ok,cw=controller.state==CG_FULL?320:160,ch=controller.state==CG_FULL?200:100;
    int cx=controller.x,cy=controller.y;
    if(suspended||!controller.state||admission(&map,cw,ch,w,h)!=1)return 0;
    /* No tick or fresh input until the verified shape and all geometry
     * descriptors agree. A failed commit remains fenced, not re-enabled. */
    suspended=1;
#ifdef CG_KEY_TRIAL
    keyFence(&keyboardGate);
#endif
    cgFence(&controller);
    ok=change(&map,w,h,x,y)&&validate(w,h,x,y);
    if(force){need("OWNER_FORCED_TARGET_REACHED",ok);ok=0;}
    if(!ok){
        if(!change(&map,cw,ch,cx,cy)||!validate(cw,ch,cx,cy))fault=1;
        unlock(&map);
        return 0;
    }
    unlock(&map);
    suspended=0;
    return ownSample()==(w==320?CG_FULL:CG_FIXED)&&controller.x==x&&controller.y==y;
}
static int ownPose(int w,int h,int x,int y){
    return pan(0,w,h,x,y)&&controller.x==x&&controller.y==y;
}
#ifdef CG_KEY_TRIAL
#include "CGKEYRUN.H"
#endif
static void ownedController(HINSTANCE h){
    int j;
    HWND incompatible;
    WNDCLASS wc;
    unsigned long fullEpoch;
    unsigned previousTick;
    memset(&wc,0,sizeof(wc));
    wc.lpfnWndProc=TestWnd;wc.hInstance=h;wc.lpszClassName="CGASlide";
    if(!RegisterClass(&wc))return;
    /* Stand-in for the recognized legacy window class, not a mover process. */
    incompatible=CreateWindow("CGASlide","Fixture sentinel",WS_POPUP,0,0,0,0,0,0,h,0);
    need("OWNER_REFUSES_LEGACY_CLASS",incompatible&&!ownerAvailable());
    if(incompatible)DestroyWindow(incompatible);
    if(!good||!ownerAvailable())return;
    wc.lpfnWndProc=OwnerWnd;wc.lpszClassName="CGAPan";
    if(!RegisterClass(&wc))return;
    owner=CreateWindow("CGAPan","Private viewport owner",WS_POPUP,0,0,0,0,0,0,h,0);
    if(!owner)return;
    need("OWNER_REFUSES_SECOND",!ownerAvailable());
    need("OWNER_START",ownSample()==CG_FULL&&ownPose(320,200,160,100)&&cgToken(&controller));
    fullEpoch=cgToken(&controller);
    if(!SetTimer(owner,OWN_TICK,100,0)){good=0;goto cleanup;}
    need("OWNER_NATIVE_IDLE_TIMER",ownWait()&&moves==0&&ownPose(320,200,160,100));
    need("OWNER_PRE_FENCE_POST",ownQueue(PK_HOME)&&ownQueue(PK_SETTINGS));
    ownDrain(); /* These already reached the old mode's bounded queue. */
    need("OWNER_PRE_FENCE_PENDING",controller.n==2);
    need("OWNER_UNDELIVERED_OLD",ownQueue(PK_HOME)&&ownQueue(PK_SETTINGS));
    need("OWNER_SWITCH_FIXED",ownSwitch(160,100,0,0,0)&&!cgToken(&controller)&&!controller.n);
    ownDrain(); /* Previously posted commands are discarded on receipt. */
    need("OWNER_FIXED_DRAINS",ownWait()&&controller.stale==2&&moves==0&&notices==0&&ownPose(160,100,0,0));
    for(j=0;j<4;j++){
        if(!ownQueue(j&1?PK_UP:PK_SETTINGS)){observe("FIXED_POST_REFUSED",j);good=0;goto cleanup;}
    }
    /* No fixed timer or mailbox drain between these fresh fixed posts and
     * the switch back. On resume they must not wake panning or settings. */
    need("OWNER_RESUME_FAR",ownSwitch(320,200,160,100,0)&&cgToken(&controller)&&cgToken(&controller)!=fullEpoch);
    ownDrain();
    need("OWNER_LATE_FIXED_IGNORED",ownWait()&&controller.stale==6&&moves==0&&notices==0&&ownPose(320,200,160,100));
    need("OWNER_OLD_FULL_TOKEN_NOT_REUSED",PostMessage(owner,OWN_CMD,PK_HOME,fullEpoch));
    need("OWNER_FRESH_POST",ownQueue(PK_LEFT)&&ownQueue(PK_UP)&&ownQueue(PK_SETTINGS));
    ownDrain();
    need("OWNER_INPUT_NO_RENDER",controller.n==3&&controller.stale==7&&moves==0&&notices==0&&ownPose(320,200,160,100));
    need("OWNER_FRESH_FAR_RELATIVE",ownWait()&&moves==1&&notices==1&&ownPose(320,200,120,75));
    for(j=0;j<12;j++){
        if(!ownQueue(PK_RIGHT)){observe("FULL_POST_REFUSED",j);good=0;goto cleanup;}
        if((j&3)==3)ownDrain(); /* bounded native queue; still no timer */
    }
    ownDrain();
    need("OWNER_BOUNDED_MAILBOX",controller.n==CGQMAX&&controller.overflow==4);
    need("OWNER_CLAMPED_WRITE_ONCE",ownWait()&&moves==2&&notices==1&&ownPose(320,200,160,75));
    need("OWNER_PAN_Y_RESTORE_POST",ownQueue(PK_DOWN));
    ownDrain();
    need("OWNER_PAN_Y_RESTORED",ownWait()&&moves==3&&notices==1&&ownPose(320,200,160,100));
    previousTick=ticks;
    need("OWNER_BLIND_OLD_MAIL",ownQueue(PK_HOME));
    need("OWNER_BLIND_FIXED",ownSwitch(160,100,0,0,0));
    need("OWNER_BLIND_FIXED_MAIL",ownQueue(PK_SETTINGS));
    need("OWNER_BLIND_RESUME",ownSwitch(320,200,160,100,0)&&previousTick==ticks);
    ownDrain();
    need("OWNER_NO_GEOMETRY_POLL_REQUIRED",ownWait()&&moves==3&&
        notices==1&&controller.stale==9&&ownPose(320,200,160,100));
    fullEpoch=cgToken(&controller);
    need("OWNER_ROLLBACK_OLD_MAIL",ownQueue(PK_HOME));
    need("OWNER_ROLLBACK_FENCED",!ownSwitch(160,100,0,0,1)&&!fault&&suspended&&
        !cgToken(&controller)&&pan(0,320,200,160,100));
    ownDrain();
    need("OWNER_ROLLBACK_NO_TIMER_WRITE",ownWait()&&moves==3&&notices==1&&controller.stale==10);
    /* The recovery caller, not another task or the timer, re-enables input.
     * First prove the exact prior geometry and far origin again. */
    if(!validate(320,200,160,100)||ownSample()!=CG_FULL){good=0;goto cleanup;}
    suspended=0;
    need("OWNER_ROLLBACK_REARM",cgToken(&controller)&&cgToken(&controller)!=fullEpoch&&
        ownWait()&&moves==3&&notices==1&&ownPose(320,200,160,100));
#ifdef CG_KEY_TRIAL
    if(good)keyTrial();
#endif
cleanup:
    cgFence(&controller);
    DestroyWindow(owner);owner=0;
    need("OWNER_CLEAN_TEARDOWN",ownerAvailable()&&!cgToken(&controller)&&!controller.n&&!fault);
}
