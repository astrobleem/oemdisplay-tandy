"""Exercise production taskbar geometry on representative Win3 stock fonts."""
import os
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as td:
    out = Path(td)
    (out / "windows.h").write_text("""
#include <string.h>
#define FAR
#define SYSTEM_FONT 13
#define LOWORD(x) ((unsigned)(x)&65535)
#define lstrlen strlen
typedef int HWND,HDC,HFONT;
typedef struct { int tmHeight; } TEXTMETRIC;
int GetDC(HWND),GetTextMetrics(HDC,TEXTMETRIC*),SelectObject(HDC,int);
int GetStockObject(int),ReleaseDC(HWND,HDC);
unsigned long GetTextExtent(HDC,char*,int);
""")
    (out / "bar.c").write_text("""
#include <assert.h>
#include "TSBAR.C"
static int h=6, letter=4, digit=3, good=1, selected=0, dcs=0;
int GetDC(HWND w){++dcs;return 1;}
int GetStockObject(int f){return f;}
int SelectObject(HDC dc,int obj){int old=selected;selected=obj;return old;}
int GetTextMetrics(HDC dc,TEXTMETRIC *tm){tm->tmHeight=h;return good;}
int ReleaseDC(HWND w,HDC dc){--dcs;return 1;}
unsigned long GetTextExtent(HDC dc,char *text,int n){
  int size=0;assert(selected==SYSTEM_FONT);
  while(n--){char c=*text++;size+=c==':'?1:c=='8'?digit+1:
      c>='0'&&c<='9'?digit:letter;}
  return size;
}
int main(void){
  int w;TSBAR c,b;
  for(w=160;w<=640;w*=2){
    selected=7;h=6;letter=4;digit=6;
    TSBarMeasure(0,w,&c);
    assert(selected==7 && dcs==0);
    assert(c.height==12 && c.buttonHeight==10 && c.buttonWidth==28);
    assert(c.clockWidth-2*c.clockPad>=4*7+1);
    h=16;letter=8;digit=3;TSBarMeasure(1,w,&b);
    assert(b.height>c.height && b.buttonWidth>c.buttonWidth);
    assert(b.height-b.buttonHeight==2*b.inset);
    assert(b.clockWidth-2*b.clockPad>=5*letter);
    assert(b.clockWidth+b.buttonWidth+2*b.inset<=w);
  }
  good=0;TSBarMeasure(0,160,&b);
  assert(b.buttonWidth>0 && b.clockWidth>0 && !dcs);
  return 0;
}
""")
    exe=out/"bar"
    subprocess.run([os.environ.get("CC","cc"),"-std=c89","-I"+str(out),
                    "-I"+str(src),str(out/"bar.c"),"-o",str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
    print("PASS: 160, 320 and 640; proportional fonts, clock fit, metrics fallback")
