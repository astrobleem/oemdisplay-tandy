/* Guest handshake isolates exact emulated key sequences from host delays. */
static int keySignal(char *file){
    HFILE f=_lcreat(file,0);
    if(f==HFILE_ERROR)return 0;
    if(_lwrite(f,"GO",2)!=2){_lclose(f);return 0;}
    return _lclose(f)==0;
}
static void keyPump(void){
    MSG m;
    int n=0;
    while(n++<32&&PeekMessage(&m,ownedInside,WM_KEYFIRST,WM_KEYLAST,PM_REMOVE))
        DispatchMessage(&m);
}
static int keyTick(void){keyPump();return ownWait();}
static int keyWait(unsigned mask,int armed){
    DWORD start=GetTickCount();
    do {
        if(!keyTick())return 0;
        if(keyUsable&&keyMask==mask&&keyboardGate.armed==armed)return 1;
    }while(GetTickCount()-start<24000UL);
    observe("KEY_LAST_MASK",keyMask);
    observe("KEY_LAST_USABLE",keyUsable);
    observe("KEY_LAST_ARMED",keyboardGate.armed);
    return 0;
}
static void keyTrial(void){
    int took,j;
    unsigned base=moves,settings=notices;
    unsigned mods=CK_CTRL|CK_ALT;
    unsigned leftKey=CK_KEY(PK_LEFT),upKey=CK_KEY(PK_UP);
    SetActiveWindow(ownedInside);
    SetFocus(ownedInside);
    keyObserving=1;keyIngress=0;
    need("KEY_READY",keyTick()&&keyUsable&&!keyMask&&keySignal("C:\\KEYRDY.SIG"));
    if(!good)goto done;
    need("KEY_HELD_BEFORE_FENCE",keyWait(mods|leftKey,0)&&!keyAccepted&&moves==base);
    if(!good)goto done;
    need("KEY_HELD_FIXED",ownSwitch(160,100,0,0,0)&&keyWait(mods|leftKey,0)&&moves==base);
    need("KEY_HELD_RESUMED",ownSwitch(320,200,160,100,0));
    if(!good)goto done;
    keyIngress=1;
    need("KEY_HELD_BLOCKED",keyWait(mods|leftKey,0)&&keyTick()&&
        !keyAccepted&&moves==base&&ownPose(320,200,160,100)&&keySignal("C:\\KEYHLD.SIG"));
    if(!good)goto done;
    need("KEY_MODIFIERS_STILL_BLOCK",keyWait(mods,0)&&moves==base&&keySignal("C:\\KEYMOD.SIG"));
    if(!good)goto done;
    need("KEY_DIRECTION_WITH_HELD_MODS_BLOCKS",keyWait(mods|upKey,0)&&keyTick()&&
        !keyAccepted&&moves==base&&keySignal("C:\\KEYALT.SIG"));
    if(!good)goto done;
    need("KEY_SHIFT_ALONE_STILL_BLOCKS",keyWait(CK_SHIFT,0)&&moves==base&&keySignal("C:\\KEYSHF.SIG"));
    if(!good)goto done;
    need("KEY_COMPLETE_RELEASE_REARMS",keyWait(0,1)&&moves==base&&keySignal("C:\\KEYNEW.SIG"));
    if(!good)goto done;
    need("KEY_NEW_MODIFIERS_NO_ACTION",keyWait(mods,1)&&!keyAccepted&&moves==base);
    keyDelayed=0;
    need("KEY_DELAYED_NATIVE_POST",
        PostMessage(ownedInside,WM_SYSKEYDOWN,VK_LEFT,0x604b0001L)&&
        PostMessage(ownedInside,WM_SYSKEYDOWN,VK_UP,0x20480001L));
    keyPump();
    took=keyTick();
    need("KEY_DELAYED_POST_CANNOT_MOVE",keyDelayed==3&&took&&
         keyMask==mods&&!keyAccepted&&moves==base&&ownPose(320,200,160,100)&&keySignal("C:\\KEYDIR.SIG"));
    if(!good){
        observe("KEY_DELAYED_FLAGS",keyDelayed);
        observe("KEY_DELAYED_MASK",keyMask);
        observe("KEY_DELAYED_ACTIONS",keyAccepted);
    }
    if(!good)goto done;
    need("KEY_GENUINE_FRESH_LEFT",keyWait(mods|leftKey,1)&&keyAccepted==1&&
        moves==base+1&&ownPose(320,200,120,100));
    took=1;
    for(j=0;j<7&&took;++j)took=keyTick()&&keyMask==(mods|leftKey)&&keyAccepted==1&&moves==base+1;
    need("KEY_HELD_DOES_NOT_REPEAT",took&&keySignal("C:\\KEYMOV.SIG"));
    if(!good)goto done;
    need("KEY_DIRECTION_RELEASE_NO_ACTION",keyWait(mods,1)&&keyAccepted==1&&moves==base+1&&keySignal("C:\\KEYNXT.SIG"));
    if(!good)goto done;
    need("KEY_GENUINE_FRESH_UP",keyWait(mods|upKey,1)&&keyAccepted==2&&
        moves==base+2&&ownPose(320,200,120,75)&&keySignal("C:\\KEYSEC.SIG"));
    if(!good)goto done;
    need("KEY_FINAL_RELEASE",keyWait(0,1)&&keyAccepted==2&&moves==base+2);
    SetFocus(0);
    need("KEY_BLUR_FAILS_CLOSED",keyTick()&&!keyUsable&&!keyboardGate.armed&&moves==base+2);
    SetFocus(ownedInside);
    need("KEY_RETURN_RECHECKS_NEUTRAL",keyWait(0,1)&&keyAccepted==2&&moves==base+2);
    need("KEY_RESTORE_ORIGIN_POST",ownQueue(PK_RIGHT)&&ownQueue(PK_DOWN));
    ownDrain();
    need("KEY_RESTORE_FAR",keyTick()&&keyAccepted==2&&moves==base+3&&
        notices==settings&&ownPose(320,200,160,100));
done:
    keyIngress=keyObserving=0;
    keyFence(&keyboardGate);
}
