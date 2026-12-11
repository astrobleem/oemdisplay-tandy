"""Stage PC1512-only native Panning in a disposable guarded TStart source.
Other adapters retain their existing resolution and separate pan-owner dispatch.
"""
from pathlib import Path
def put(p,t):p.write_bytes(t.replace('\n','\r\n').encode('latin1'))
def once(v,a,b):
 assert v.count(a)==1,a
 return v.replace(a,b)

def stage(s):
    p=s/'ADMODE.C'
    put(p,p.read_text('latin1')+'\n'+(Path(__file__).with_name('PANUI.C')).read_text())
    p=s/'TSHELL.C';v=p.read_text('latin1')
    v=once(v,'static TSBAR bar;','static TSBAR bar;\n#define P15PANLAYOUT (WM_USER+185)\nint FAR PASCAL ShellP15PanOrigin(void);')
    v=once(v,'MoveWindow(start,bar.inset,bar.inset,bar.buttonWidth,bar.buttonHeight,TRUE);',
             'MoveWindow(start,ShellP15PanOrigin()+bar.inset,bar.inset,bar.buttonWidth,bar.buttonHeight,TRUE);')
    v=once(v,' case WM_WININICHANGE:case WM_FONTCHANGE:barlayout(w);return 0;',
    ''' case P15PANLAYOUT:
  if(start)MoveWindow(start,ShellP15PanOrigin()+bar.inset,bar.inset,bar.buttonWidth,bar.buttonHeight,TRUE);
  return 0;
 case WM_WININICHANGE:case WM_FONTCHANGE:barlayout(w);return 0;''')
    v=once(v,'HWND FAR PASCAL ShellWidthPanel(void);','''HWND FAR PASCAL ShellWidthPanel(void);
int FAR PASCAL ShellP15PanState(void);
BOOL FAR PASCAL ShellP15PanCommand(HWND,HINSTANCE,BOOL);
void FAR PASCAL ShellP15MenuPane(BOOL);
static void displayTrack(HMENU m,int x,int y,HWND w) {
 ShellP15MenuPane(TRUE);
 TSMenuTrack(m,x,y,w);
 ShellP15MenuPane(FALSE);
}''')
    v=once(v,'HMENU d;char path[144];int kind,available;HWND pan;',
           'HMENU d;char path[144];int kind,available,p15;HWND pan;')
    v=once(v,' pan=PanOwnerFind(&kind);if(!pan)kind=PanOwnerDetect(NULL);\n available=displaypan(path,kind,pan!=NULL);\n AppendMenu(d,MF_STRING|(available?0:MF_GRAYED)|(pan?MF_CHECKED:0),PANTOGGLE,"&Panning");\n AppendMenu(d,MF_STRING|(available&&pan?0:MF_GRAYED),PANOPTIONS,"Panning &options...");',''' p15=ShellP15PanState();
 if(p15>=0){
  AppendMenu(d,MF_STRING|(p15?MF_CHECKED:0),PANTOGGLE,"&Panning");
  AppendMenu(d,MF_STRING|(p15?0:MF_GRAYED),PANOPTIONS,"Panning &options...");
 }else{
  pan=PanOwnerFind(&kind);if(!pan)kind=PanOwnerDetect(NULL);
  available=displaypan(path,kind,pan!=NULL);
  AppendMenu(d,MF_STRING|(available?0:MF_GRAYED)|(pan?MF_CHECKED:0),PANTOGGLE,"&Panning");
  AppendMenu(d,MF_STRING|(available&&pan?0:MF_GRAYED),PANOPTIONS,"Panning &options...");
 }''')
    v=once(v,'  if(pan){TinyNotice(w,instance,"Resolution","Turn panning off\\nfirst.");return;}',
             '  if(pan || ShellP15PanState()>0){TinyNotice(w,instance,"Resolution","Turn panning off\\nfirst.");return;}')
    v=once(v,'  if(panel){TinyNotice(w,instance,"Panning","Close Resolution\\nfirst.");return;}',
    '''  if(panel){TinyNotice(w,instance,"Panning","Close Resolution\\nfirst.");return;}
  if(ShellP15PanState()>=0){
   if(!ShellP15PanCommand(w,instance,command==PANOPTIONS))
    TinyNotice(w,instance,"Panning","Could not change\\nthe viewport.");
   return;
  }''')
    v=v.replace('TSMenuTrack(menu,0,y,w)','displayTrack(menu,ShellP15PanOrigin(),y,w)').replace('TSMenuTrack(menu,x,y,w)','displayTrack(menu,x,y,w)')
    put(p,v)
    p=s/'TSHELL.DEF';v=p.read_text('latin1')
    if ' P15PanelProc' not in v:
     v=once(v,'EXPORTS','EXPORTS\n P15PanelProc')
    put(p,v)

if __name__ == "__main__":
    import argparse
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("tstart", type=Path)
    stage(p.parse_args().tstart)
