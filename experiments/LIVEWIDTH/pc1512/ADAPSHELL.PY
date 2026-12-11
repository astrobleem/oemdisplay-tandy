"""Opt-in TStart discovery of Video II / PC1512 private resolution panels.
Only call a known named export; unrelated display drivers may own ordinal 510.
The installed matching WINVIEW.EXE still validates its exact driver and mode.
"""
from pathlib import Path
import sys
def stage(s):
    old=''' HMODULE d=GetModuleHandle("DISPLAY");
 return d&&GetProcAddress(d,"LayoutProbe")!=NULL;'''
    if s.count(old)!=1:raise ValueError('Unexpected TStart discovery')
    return s.replace(old,''' typedef WORD (FAR PASCAL *MODESTATE)(WORD);
 HMODULE d=GetModuleHandle("DISPLAY"); MODESTATE f; WORD id,w;
 if(!d)return FALSE;
 if(GetProcAddress(d,"LayoutProbe"))return TRUE; /* preserve existing Tandy/PCjr */
 f=(MODESTATE)GetProcAddress(d,"T2ModeWidth");
 if(f){
  if(f(19)!=0x5632)return FALSE;
  w=f(18);
  if(w==160)return f(20)==7 && f(21)==0x0100;
  return w==320 || w==640;
 }
 f=(MODESTATE)GetProcAddress(d,"P15XControl");
 if(!f)return FALSE;
 id=f(19);if(id!=0x5034 && id!=0x5043)return FALSE;
 w=f(18);if(w!=320 && w!=640)return FALSE;
 if(id==0x5043)return f(20)==16 && f(22)==(w==640?16:4);
 return TRUE;''')

def split(s):
    # TStart's small-model _TEXT is already near 64 KiB.
    # Put discovery in its own /NT DISP_TEXT module rather than growing it.
    t=stage(s)
    a=t.index('static BOOL livewidth(void) {');z=t.index('\n}',a)+2
    helper='#define WINVER 0x0300\n#include <windows.h>\n'+t[a:z].replace('static BOOL livewidth','BOOL FAR PASCAL ShellLiveWidth')+'\n'
    shell=t[:a]+'BOOL FAR PASCAL ShellLiveWidth(void);\n#define livewidth ShellLiveWidth'+t[z:]
    old='HWND panel=FindWindow("ViewQaPanel","Tandy Width"),'
    if shell.count(old)!=1:raise ValueError('unexpected TStart panel lookup')
    shell=shell.replace('BOOL FAR PASCAL ShellLiveWidth(void);','BOOL FAR PASCAL ShellLiveWidth(void);\nHWND FAR PASCAL ShellWidthPanel(void);')
    shell=shell.replace(old,'HWND panel=ShellWidthPanel(),')
    helper+='''HWND FAR PASCAL ShellWidthPanel(void) {
 HWND p=FindWindow("ViewQaPanel","Tandy Width");
 if(!p)p=FindWindow("ViewQaPanel","SL/2 Width");
 if(!p)p=FindWindow("ViewQaPanel","PC1512 Width");
 return p;
}
'''
    return shell,helper

def build_files(batch,response):
    line="LINK4 /MAP /NOE /NOD @TSHELL.RSP >> BUILD.LOG"
    # Far helper has only four small locals; /Gs avoids a near runtime
    # self-relative __aNchkstk reference from the named 8086 code segment.
    if batch.count(line)!=1 or response.count("PANOWN.OBJ+")!=1:
        raise ValueError("unexpected TStart build input")
    return (batch.replace(line,"CL /nologo /c /G0 /Gw /AS /W3 /Os /Gs /NT DISP_TEXT ADMODE.C >> BUILD.LOG\nIF ERRORLEVEL 1 GOTO FAIL\n"+line),
            response.replace("PANOWN.OBJ+","PANOWN.OBJ ADMODE.OBJ+"))

def stage_disposable_tree(tree):
    files=[tree/name for name in ('TSHELL.C','BUILD.BAT','TSHELL.RSP','ADMODE.C')]
    if files[3].exists():raise ValueError('already staged')
    shell,helper=split(files[0].read_text('latin1'))
    bat,rsp=build_files(files[1].read_text('latin1'),files[2].read_text('latin1'))
    for p,s in zip(files,(shell,bat,rsp,helper)):
        p.write_bytes(s.replace('\n','\r\n').encode('latin1'))
def menu_witness(s,kind):
    if kind not in ('sl2','pc1512'):raise ValueError(kind)
    old='FindWindow("ViewQaPanel","Tandy Width")'
    if s.count(old)!=1:raise ValueError('unexpected menu witness')
    s=s.replace(old,'FindWindow("ViewQaPanel","'+('SL/2' if kind=='sl2' else 'PC1512')+' Width")')
    if kind=='pc1512':
        a='(BYTE)(demand==160?8:9)'
        if s.count(a)!=1:raise ValueError('unexpected Amstrad mode witness')
        s=s.replace(a,'(BYTE)(demand==320?4:6)')
    return s
if __name__=='__main__':
    if len(sys.argv)==2:stage_disposable_tree(Path(sys.argv[1]))
    else:
        if len(sys.argv)!=4:raise SystemExit('ADAPSHELL.PY tree | kind witness output')
        Path(sys.argv[3]).write_bytes(menu_witness(Path(sys.argv[2]).read_text('latin1'),sys.argv[1]).replace('\n','\r\n').encode('latin1'))
