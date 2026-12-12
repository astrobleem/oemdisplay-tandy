/* Native Win3 real-mode lab caller only. No display APIs/imports. */
#define WINVER 0x0300
#include <windows.h>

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
static int invoke(WORD n,WORD bytes,WORD ink)
{
    if(!sealed || !locked_list || !scratch_segment || n<2 || n>64 ||
       bytes!=4U*n || bytes>LIST_BYTES || ink>15)return 1;
    /* Windows allocated these blocks here, both still locked. No callbacks
     * or message yields between the captured pointers and near assembly. */
    return eh_win_call(locked_list,n,bytes,ink,scratch_segment);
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
int PASCAL WinMain(HINSTANCE h,HINSTANCE old,LPSTR args,int show)
{
    (void)h;(void)args;(void)show;
    if(old)return 1;
    logf=_lcreat("C:\\EHOWNED.LOG",0);
    if(logf==HFILE_ERROR)return 2;
    sealed=LOWORD(GetVersion())==3 && !(GetWinFlags()&WF_PMODE);
    check("REAL_WIN3",sealed);
    if(sealed){
        list_owner=GlobalAlloc(GMEM_MOVEABLE,LIST_BYTES);
        scratch_owner=GlobalAlloc(GMEM_MOVEABLE,SCRATCH_BYTES);
        if(list_owner)locked_list=(WORD FAR *)GlobalLock(list_owner);
        if(scratch_owner)locked_scratch=(BYTE FAR *)GlobalLock(scratch_owner);
        sealed=safe_owners();
        check("OWNED_LOCKED_DISJOINT",sealed);
        if(sealed){
            seed(0);
            check("GOOD_CALL",invoke(5,20,13)==0);
            check("GOOD_IMAGE_AND_CANARIES",check_scratch(1,13));
            check("GOOD_INPUT_UNTOUCHED",unchanged_input(0));
            seed(1);
            check("LATE_LAST_REFUSED",invoke(5,20,15)!=0);
            check("LATE_IMAGE_UNTOUCHED",check_scratch(0,0));
            check("LATE_INPUT_UNTOUCHED",unchanged_input(1));
            seed(0);
            check("SHORT_ABI_REFUSED",invoke(5,19,15)!=0);
            check("SHORT_IMAGE_UNTOUCHED",check_scratch(0,0));
            sealed=0;
            check("CLOSED_SCOPE_REFUSED",invoke(5,20,15)!=0);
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
