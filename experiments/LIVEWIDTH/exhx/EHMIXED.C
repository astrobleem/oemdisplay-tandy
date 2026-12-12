/* Native Win3 real-mode lab caller only. No display APIs/imports. */
#define WINVER 0x0300
#include <windows.h>
#include <string.h>
#include "EHCMD.H"

#define LIST_BYTES 256U
#define IMAGE_BYTES 64000U
#define PAD 16U
#define SCRATCH_BYTES (IMAGE_BYTES+2U*PAD)

extern int cdecl eh_win_call(const WORD FAR *v, WORD n, WORD bytes, WORD ink, WORD segment);
extern DWORD cdecl eh_win_stack(void);
static HGLOBAL list_owner, scratch_owner;
static WORD FAR *locked_list;
static BYTE FAR *locked_scratch;
static WORD scratch_segment;
static int good=1, sealed=0;
static HFILE logf;
static WORD captures,dispatches;
enum { EH_OK, EH_BAD_ROLE, EH_BAD_SOURCE, EH_BAD_SPAN };

static const WORD valid[]={0xffffU,199,0,1,7,9,15,17,319,320};
static BYTE want[320];

static void check(LPCSTR tag,int ok)
{
    char s[84];
    int n=wsprintf(s,"%s=%u\r\n",tag,(WORD)(ok!=0));
    if(_lwrite(logf,s,(UINT)n)!=(UINT)n || !ok)good=0;
}
static DWORD base(DWORD farval)
{
    return ((DWORD)HIWORD(farval)<<4)+LOWORD(farval);
}
static int disjoint(DWORD a,DWORD an,DWORD b,DWORD bn)
{
    return a+an<=b || b+bn<=a;
}
static int safe_owners(void)
{
    DWORD a,b,s,sp;
    if(!list_owner || !scratch_owner || list_owner==scratch_owner ||
       !locked_list || !locked_scratch ||
       LOWORD((DWORD)locked_list) || LOWORD((DWORD)locked_scratch))return 0;
    if(GlobalSize(list_owner)<LIST_BYTES || GlobalSize(scratch_owner)<SCRATCH_BYTES)return 0;
    a=base((DWORD)locked_list);b=base((DWORD)locked_scratch);
    s=eh_win_stack();sp=LOWORD(s);
    if(sp<1024UL || sp>65023UL || a+LIST_BYTES>0xa0000UL ||
       b+SCRATCH_BYTES>0xa0000UL || !disjoint(a,LIST_BYTES,b,SCRATCH_BYTES))return 0;
    s=base(s)-1024UL;
    if(!disjoint(b,SCRATCH_BYTES,s,1536UL) || !disjoint(a,LIST_BYTES,s,1536UL))return 0;
    scratch_segment=(WORD)(HIWORD((DWORD)locked_scratch)+1U);
    return ((DWORD)scratch_segment<<4)==b+PAD;
}
/* The only capture path. No caller-selected far pointer is accepted.
 * Count entering this stage even if ownership checks then refuse. */
static const WORD FAR *capture(WORD n,WORD bytes)
{
    ++captures;
    if(!sealed || !locked_list || !scratch_segment || n<2U || n>64U ||
       bytes!=4U*n || bytes>LIST_BYTES)
        return 0;
    return locked_list;
}
static int invoke(const EH_COPIED_CMD *role,WORD n,WORD bytes)
{
    const WORD FAR *v;
    unsigned char ink=0xff;
    if(!eh_solid_command(role,&ink))
        return EH_BAD_ROLE;
    v=capture(n,bytes);
    if(!v)return EH_BAD_SOURCE;
    /* The only invocation that can read the FAR scan words or draw into
     * the guarded scratch; already-owned snapshots only, no external API. */
    ++dispatches;
    return eh_win_call(v,n,bytes,(WORD)ink,scratch_segment) ? EH_BAD_SPAN:EH_OK;
}
static void valid_role(EH_COPIED_CMD *c)
{
    memset(c,0,sizeof *c);
    c->style=4;
    c->pen_extent=EH_PEN_BYTES;
    c->mode_extent=EH_MODE_BYTES;
    c->mode[0]=13;
    c->mode[2]=2;
    c->pen[3]=0xfd;
}
static void seed(int badend)
{
    WORD i;
    for(i=0;i<LIST_BYTES/2U;i++)locked_list[i]=0x5aa5U;
    for(i=0;i<sizeof(valid)/sizeof(valid[0]);i++)locked_list[i]=valid[i];
    if(badend)locked_list[9]=321;
    for(i=0;i<SCRATCH_BYTES;i++)
        locked_scratch[i]=(BYTE)((i<PAD || i>=PAD+IMAGE_BYTES) ? 0x3c:0xa5);
}
static int unchanged_input(int badend)
{
    WORD i,v;
    for(i=0;i<LIST_BYTES/2U;i++){
        v=i>=10 ? 0x5aa5U : (i==9 && badend ? 321U : valid[i]);
        if(locked_list[i]!=v)return 0;
    }
    return 1;
}
static int check_scratch(int positive,WORD ink)
{
    WORD i,j,x,p,pos;
    BYTE m,expect;
    for(i=0;i<320;i++)want[i]=0xa5;
    if(positive)
        for(j=2;j<10;j+=2)
            for(x=valid[j];x<valid[j+1];x++){
                m=(BYTE)(0x80U>>(x&7));
                for(p=0;p<4;p++){
                    pos=(WORD)(80*p+x/8);
                    if(ink & (1U<<p))want[pos]|=m;
                    else want[pos]&=(BYTE)~m;
                }
            }
    for(i=0;i<SCRATCH_BYTES;i++){
        expect=0xa5;
        if(i<PAD || i>=PAD+IMAGE_BYTES)expect=0x3c;
        else if(positive && i>=PAD+199U*320U)expect=want[i-(PAD+199U*320U)];
        if(locked_scratch[i]!=expect)return 0;
    }
    return 1;
}
static void role_check(WORD i,int ok)
{
    switch(i){
    case 0: check("POLYLINE_STOPS_BEFORE_CAPTURE",ok); break;
    case 1: check("BRUSH_STOPS_BEFORE_CAPTURE",ok); break;
    case 2: check("CLIP_STOPS_BEFORE_CAPTURE",ok); break;
    case 3: check("MASKED_ROP_ALIAS_STOPS_BEFORE_CAPTURE",ok); break;
    case 4: check("HIGH_BKMODE_STOPS_BEFORE_CAPTURE",ok); break;
    case 5: check("PEN_STYLE_STOPS_BEFORE_CAPTURE",ok); break;
    case 6: check("PEN_SIZE_STOPS_BEFORE_CAPTURE",ok); break;
    default: check("MODE_SIZE_STOPS_BEFORE_CAPTURE",ok); break;
    }
}
static void reject_roles(void)
{
    EH_COPIED_CMD c,prior;
    WORD m,t,i;
    /* The buffer stays present but its final interval is intentionally bad.
     * That must not supersede rejection of a bad command role. */
    seed(1);
    for(i=0;i<8U;i++){
        valid_role(&c);
        switch(i){
        case 0: c.style=18; break;
        case 1: c.brush_present=1; break;
        case 2: c.clip_present=1; break;
        case 3: c.mode[0]=29; break;
        case 4: c.mode[3]=1; break;
        case 5: c.pen[4]=1; break;
        case 6: c.pen_extent=5; break;
        default: c.mode_extent=31; break;
        }
        memcpy(&prior,&c,sizeof c);
        m=captures;t=dispatches;
        role_check(i,invoke(&c,5,20)==EH_BAD_ROLE && captures==m &&
              dispatches==t && !memcmp(&prior,&c,sizeof c) &&
              unchanged_input(1) && check_scratch(0,0));
    }
}
int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR args,int show)
{
    EH_COPIED_CMD c;
    WORD m,t;
    int real;
    (void)h;(void)args;(void)show;
    if(old)return 1;
    logf=_lcreat("C:\\EHMIXED.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    real=LOWORD(GetVersion())==3 && !(GetWinFlags()&WF_PMODE);
    check("REAL_WIN3",real);
    if(real){
        valid_role(&c);
        c.style=18;
        check("ABSENT_SCOPE_BAD_ROLE_NO_CAPTURE",invoke(&c,5,20)==EH_BAD_ROLE &&
              captures==0U && dispatches==0U);
        list_owner=GlobalAlloc(GMEM_MOVEABLE,LIST_BYTES);
        scratch_owner=GlobalAlloc(GMEM_MOVEABLE,SCRATCH_BYTES);
        if(list_owner)locked_list=(WORD FAR *)GlobalLock(list_owner);
        if(scratch_owner)locked_scratch=(BYTE FAR *)GlobalLock(scratch_owner);
        sealed=safe_owners();
        check("OWNED_LOCKED_DISJOINT",sealed);
        if(sealed){
            seed(0); valid_role(&c);
            check("VALID_ROLE_TO_SCRATCH",invoke(&c,5,20)==EH_OK &&
                captures==1U && dispatches==1U);
            check("VALID_IMAGE_AND_CANARIES",check_scratch(1,13));
            check("VALID_INPUT_UNTOUCHED",unchanged_input(0));
            reject_roles();
            m=captures;t=dispatches;
            valid_role(&c);
            check("VALID_ROLE_LATE_SPAN_REFUSED",invoke(&c,5,20)==EH_BAD_SPAN &&
                captures==m+1U && dispatches==t+1U);
            check("LATE_IMAGE_UNTOUCHED",check_scratch(0,0));
            check("LATE_INPUT_UNTOUCHED",unchanged_input(1));
            m=captures;t=dispatches;
            check("SHORT_SCOPE_REJECTED_BEFORE_DISPATCH",invoke(&c,5,19)==EH_BAD_SOURCE &&
                captures==m+1U && dispatches==t);
            check("SHORT_IMAGE_UNTOUCHED",check_scratch(0,0));
            sealed=0;
            m=captures;t=dispatches;
            check("CLOSED_SCOPE_REJECTED_BEFORE_DISPATCH",invoke(&c,5,20)==EH_BAD_SOURCE &&
                captures==m+1U && dispatches==t);
            check("CLOSED_IMAGE_UNTOUCHED",check_scratch(0,0));
        }
        if(locked_list)GlobalUnlock(list_owner);
        if(locked_scratch)GlobalUnlock(scratch_owner);
        if(list_owner)check("LIST_FREED",GlobalFree(list_owner)==0);
        if(scratch_owner)check("SCRATCH_FREED",GlobalFree(scratch_owner)==0);
    }
    check("PASS",good);
    _lclose(logf);
    ExitWindows(0,0);
    return 0;
}
