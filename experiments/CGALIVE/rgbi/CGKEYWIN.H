#include "CGKEY.H"

static CGKEY keyboardGate;
static int keyIngress;
static unsigned keyMask,keyAccepted;
static int keyUsable;

/* GetAsyncKeyState bit 15 is the current Win3 state. The low transition bit
 * is not used; it is shared by readers and not an input timestamp.
 * Keypad aliases are tracked separately by USER but fold to the same
 * tracked direction. A held alias keeps that direction nonneutral. */
static unsigned asyncKeys(void){
    static int keys[]={VK_HOME,VK_END,VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,
        VK_NUMPAD7,VK_NUMPAD1,VK_NUMPAD4,VK_NUMPAD6,VK_NUMPAD8,VK_NUMPAD2,'S'};
    unsigned mask=0;
    int j;
    if(GetAsyncKeyState(VK_CONTROL)&0x8000)mask|=CK_CTRL;
    if(GetAsyncKeyState(VK_MENU)&0x8000)mask|=CK_ALT;
    if(GetAsyncKeyState(VK_SHIFT)&0x8000)mask|=CK_SHIFT;
    for(j=0;j<13;++j){
        if(GetAsyncKeyState(keys[j])&0x8000)
            mask|=CK_KEY(j==12?PK_SETTINGS:j%6+1);
    }
    return mask;
}
static void keyPoll(int active,unsigned long epoch){
    int cmd;
    if(!keyObserving)return;
    keyUsable=ownedInside&&GetFocus()==ownedInside&&GetActiveWindow()==ownedInside;
    keyMask=keyUsable?asyncKeys():0;
    cmd=keySample(&keyboardGate,active&&keyUsable&&keyIngress,keyMask);
    if(cmd&&cgEnqueue(&controller,epoch,cmd))++keyAccepted;
}
