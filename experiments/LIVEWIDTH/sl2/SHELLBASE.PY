"""Prepare exactly the bounded display dispatch in an experimental copy."""
from pathlib import Path

def one(s,a,b):
    if s.count(a)!=1:
        raise ValueError("Unexpected TStart staging anchor: "+a[:40])
    return s.replace(a,b)

def stage(shell):
    for name in ('TSHELL.C','BUILD.BAT','TSHELL.RSP'):
        p=shell/name
        s=p.read_text('latin1')
        if name=='TSHELL.C':
            a=s.index('static HWND panowner(void) {')
            b=s.index('static void settingsitems(HMENU menu) {',a)
            if s[a:b]!='static HWND panowner(void) {\n HWND h=FindWindow("XTPan",NULL);\n if(!h)h=FindWindow("XYOverviewControl",NULL);\n if(!h)h=FindWindow("CGAPan",NULL);\n if(!h)h=FindWindow("CGASlide",NULL);\n return h;\n}\nstatic BOOL displaytool(char *name,char *path) {\n OFSTRUCT of;int n=GetWindowsDirectory(path,120);\n if(!n||n>115)return FALSE;\n if(path[n-1]!=\'\\\\\')lstrcat(path,"\\\\");\n lstrcat(path,name);\n return OpenFile(path,&of,OF_EXIST)!=HFILE_ERROR;\n}\nstatic BOOL livewidth(void) {\n HMODULE d=GetModuleHandle("DISPLAY");\n return d&&GetProcAddress(d,"LayoutProbe")!=NULL;\n}\nstatic void displayitems(HMENU menu) {\n HMENU d;char path[144];int pan,available;\n d=CreatePopupMenu();if(!d)return;\n available=livewidth()&&displaytool("WINVIEW.EXE",path);pan=panowner()!=NULL;\n AppendMenu(d,MF_STRING|(available?0:MF_GRAYED),DISPLAYWIDTH,"&Resolution...");\n available=displaytool("PANCFG.EXE",path);\n AppendMenu(d,MF_STRING|(available?0:MF_GRAYED)|(pan?MF_CHECKED:0),PANTOGGLE,"&Panning");\n AppendMenu(d,MF_STRING|(available&&pan?0:MF_GRAYED),PANOPTIONS,"Panning &options...");\n if(!AppendMenu(menu,MF_POPUP,(UINT)d,"Displa&y"))DestroyMenu(d);\n}\nstatic void displaycommand(HWND w,int command) {\n char path[144];HWND panel=FindWindow("ViewQaPanel","Tandy Width"),pan=panowner();\n if(command==DISPLAYWIDTH){\n  if(panel){SetActiveWindow(panel);return;}\n  if(pan){TinyNotice(w,instance,"Resolution","Turn panning off\\nfirst.");return;}\n  if(!livewidth()||!displaytool("WINVIEW.EXE",path))return;\n  lstrcat(path," /KEEP");\n }else{\n  if(panel){TinyNotice(w,instance,"Panning","Close Resolution\\nfirst.");return;}\n  if(!displaytool("PANCFG.EXE",path))return;\n  if(command==PANOPTIONS){if(!pan)return;lstrcat(path," SETTINGS");}\n  else if(pan)lstrcat(path," OFF");\n  else lstrcat(path," ON");\n }\n if(WinExec(path,SW_SHOWNORMAL)<32)TinyNotice(w,instance,"Display","Cannot start\\ndisplay tool.");\n}\n':
                raise ValueError("Unexpected TStart display dispatch")
            s=s[:a]+Path(__file__).with_name('SHELLDSP.INC').read_text('latin1')+s[b:]
            s=one(s,'#include "TSDLG.H"','#include "TSDLG.H"\n#include "PANOWN.H"')
        elif name=='BUILD.BAT':
            s=one(s,'TSHELL.C TNOTICE.C >>','TSHELL.C TNOTICE.C PANOWN.C >>')
        else:
            s=one(s,'TSHOLD.OBJ TSBOOT.OBJ+\n','TSHOLD.OBJ TSBOOT.OBJ+\nPANOWN.OBJ+\n')
        p.write_bytes(s.replace('\n','\r\n').encode('latin1'))
