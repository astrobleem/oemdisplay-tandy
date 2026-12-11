"""SL/2-only panning in a private ADAPSHELL stage, reusing PC1512 popup layout."""
from importlib.machinery import SourceFileLoader
from pathlib import Path

def stage(tree):
    module=SourceFileLoader('pc1512pan',str(Path(__file__).parent.parent/'pc1512/PANMENU.PY')).load_module()
    module.stage(tree)
    for name in ('TSHELL.C','TSHELL.DEF','ADMODE.C'):
        p=tree/name; v=p.read_text('latin1')
        if name=='ADMODE.C':
            v=module.once(v,'P15PanControl','T2PanControl')
            v=module.once(v,'q=(P15VIEW)GetProcAddress(d,"P15XControl")','q=(P15VIEW)GetProcAddress(d,"T2ModeWidth")')
            v=module.once(v,'q(19)!=0x5043||q(20)!=16||p(0)!=0x5058','q(19)!=0x5632||q(20)!=7||q(21)!=0x0100||p(0)!=0x5650')
            v=module.once(v,' if(!p)p=FindWindow("ViewQaPanel","SL/2 Width");',''' if(!p)p=FindWindow("ViewQaPanel","SL/2 Width");
 if(!p)p=FindWindow("ViewQaPanel","SL/2 Modes");
 if(!p)p=FindWindow("ViewQaPanel","SL/2 Colors");''')
            v=module.once(v,'/* PC1512-only viewport','/* SL/2-only viewport')
            # Entering from the right half must not strand the visible pointer.
            v=module.once(v,'if(settings||!p(1000)||!p(1))return FALSE;','''POINT pt;
   GetCursorPos(&pt);
   if(settings||!p(1000)||!p(1))return FALSE;
   if(pt.x>=320 && pt.x<640)SetCursorPos(pt.x-320,pt.y);''')
            # Keep the small-model shell's main segment below LINK4's
            # 65,500-byte warning threshold; use the named display module.
            v+='''\n#include "TSMENU.H"
BOOL FAR PASCAL ShellP15PanningItems(HMENU d,WORD toggle,WORD options) {
 int active=ShellP15PanState();
 if(active<0)return FALSE;
 AppendMenu(d,MF_STRING|(active?MF_CHECKED:0),toggle,"&Panning");
 AppendMenu(d,MF_STRING|(active?0:MF_GRAYED),options,"Panning &options...");
 return TRUE;
}
void FAR PASCAL displayTrack(HMENU m,int x,int y,HWND w) {
 ShellP15MenuPane(TRUE);
 TSMenuTrack(m,x,y,w);
 ShellP15MenuPane(FALSE);
}
'''
        elif name=='TSHELL.C':
            v=module.once(v,'''void FAR PASCAL ShellP15MenuPane(BOOL);
static void displayTrack(HMENU m,int x,int y,HWND w) {
 ShellP15MenuPane(TRUE);
 TSMenuTrack(m,x,y,w);
 ShellP15MenuPane(FALSE);
}''','void FAR PASCAL displayTrack(HMENU,int,int,HWND);')
            v=module.once(v,'int kind,available,p15;HWND pan;','int kind,available;HWND pan;')
            v=module.once(v,'static void displayitems(HMENU menu) {',
                 'BOOL FAR PASCAL ShellP15PanningItems(HMENU,WORD,WORD);\nstatic void displayitems(HMENU menu) {')
            v=module.once(v,''' p15=ShellP15PanState();
 if(p15>=0){
  AppendMenu(d,MF_STRING|(p15?MF_CHECKED:0),PANTOGGLE,"&Panning");
  AppendMenu(d,MF_STRING|(p15?0:MF_GRAYED),PANOPTIONS,"Panning &options...");
 }else{''',' if(!ShellP15PanningItems(d,PANTOGGLE,PANOPTIONS)){')
        module.put(p,v.replace('P15','T2V').replace('p15','t2v').replace('T2VXControl','P15XControl'))

if __name__=='__main__':
    import sys
    stage(Path(sys.argv[1]))
