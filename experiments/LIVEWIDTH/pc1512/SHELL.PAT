--- a/TSHELL.C
+++ b/TSHELL.C
@@ -16,6 +16,7 @@
 #include "TSBAR.H"
 #include "LTWUI.H"
 #include "TSDLG.H"
+#include "PANOWN.H"
 #define START 1
 #define FIRSTAPP 20
 #define EXITWIN 40
@@ -128,44 +129,65 @@
  }
  return height;
 }
-static HWND panowner(void) {
- HWND h=FindWindow("XTPan",NULL);
- if(!h)h=FindWindow("XYOverviewControl",NULL);
- if(!h)h=FindWindow("CGAPan",NULL);
- if(!h)h=FindWindow("CGASlide",NULL);
- return h;
-}
-static BOOL displaytool(char *name,char *path) {
- OFSTRUCT of;int n=GetWindowsDirectory(path,120);
- if(!n||n>115)return FALSE;
- if(path[n-1]!='\\')lstrcat(path,"\\");
- lstrcat(path,name);
+/* Follow the dispatcher already supplied by the adapter packet. Prefer
+   the public PAN name, with PANCFG for older packets. The dispatcher
+   looks up its owner next to itself, then in the Windows directory. */
+static BOOL displaytool(const char *name,char *path,int besideShell) {
+ OFSTRUCT of;int n;
+ if(besideShell){
+  n=GetModuleFileName(instance,path,128);if(!n||n>=128)return FALSE;
+  while(n&&path[n-1]!='\\')--n;
+  if(!n)return FALSE;
+ }else{
+  n=GetWindowsDirectory(path,128);if(!n||n>=128)return FALSE;
+  if(path[n-1]!='\\'){path[n++]='\\';path[n]=0;}
+ }
+ if(n+lstrlen((LPSTR)name)>=128)return FALSE;
+ lstrcat(path,(LPSTR)name);
  return OpenFile(path,&of,OF_EXIST)!=HFILE_ERROR;
+}
+static BOOL displaypan(char *path,int kind,BOOL running) {
+ static const char *names[2]={"PAN.EXE","PANCFG.EXE"};
+ OFSTRUCT of;char owner[144];const char *name=PanOwnerExe(kind);int i,j,n;
+ if(!kind)return FALSE;
+ for(i=0;i<2;i++)for(j=0;j<2;j++){
+  if(!displaytool(names[i],path,j))continue;
+  if(running||displaytool(name,owner,FALSE))return TRUE;
+  lstrcpy(owner,path);n=lstrlen(owner);
+  while(n&&owner[n-1]!='\\')--n;
+  if(n&&n+lstrlen((LPSTR)name)<sizeof(owner)){
+   owner[n]=0;lstrcat(owner,(LPSTR)name);
+   if(OpenFile(owner,&of,OF_EXIST)!=HFILE_ERROR)return TRUE;
+  }
+ }
+ return FALSE;
 }
 static BOOL livewidth(void) {
  HMODULE d=GetModuleHandle("DISPLAY");
  return d&&GetProcAddress(d,"LayoutProbe")!=NULL;
 }
 static void displayitems(HMENU menu) {
- HMENU d;char path[144];int pan,available;
+ HMENU d;char path[144];int kind,available;HWND pan;
  d=CreatePopupMenu();if(!d)return;
- available=livewidth()&&displaytool("WINVIEW.EXE",path);pan=panowner()!=NULL;
+ available=livewidth()&&displaytool("WINVIEW.EXE",path,FALSE);
  AppendMenu(d,MF_STRING|(available?0:MF_GRAYED),DISPLAYWIDTH,"&Resolution...");
- available=displaytool("PANCFG.EXE",path);
+ pan=PanOwnerFind(&kind);if(!pan)kind=PanOwnerDetect(NULL);
+ available=displaypan(path,kind,pan!=NULL);
  AppendMenu(d,MF_STRING|(available?0:MF_GRAYED)|(pan?MF_CHECKED:0),PANTOGGLE,"&Panning");
  AppendMenu(d,MF_STRING|(available&&pan?0:MF_GRAYED),PANOPTIONS,"Panning &options...");
  if(!AppendMenu(menu,MF_POPUP,(UINT)d,"Displa&y"))DestroyMenu(d);
 }
 static void displaycommand(HWND w,int command) {
- char path[144];HWND panel=FindWindow("ViewQaPanel","Tandy Width"),pan=panowner();
+ char path[144];int kind;HWND panel=FindWindow("ViewQaPanel","Tandy Width"),pan=PanOwnerFind(&kind);
  if(command==DISPLAYWIDTH){
   if(panel){SetActiveWindow(panel);return;}
   if(pan){TinyNotice(w,instance,"Resolution","Turn panning off\nfirst.");return;}
-  if(!livewidth()||!displaytool("WINVIEW.EXE",path))return;
+  if(!livewidth()||!displaytool("WINVIEW.EXE",path,FALSE))return;
   lstrcat(path," /KEEP");
  }else{
   if(panel){TinyNotice(w,instance,"Panning","Close Resolution\nfirst.");return;}
-  if(!displaytool("PANCFG.EXE",path))return;
+  if(!pan)kind=PanOwnerDetect(NULL);
+  if(!displaypan(path,kind,pan!=NULL))return;
   if(command==PANOPTIONS){if(!pan)return;lstrcat(path," SETTINGS");}
   else if(pan)lstrcat(path," OFF");
   else lstrcat(path," ON");
--- a/BUILD.BAT
+++ b/BUILD.BAT
@@ -6,7 +6,7 @@
 IF ERRORLEVEL 1 GOTO FAIL
 CL /nologo /c /G0 /Gw /AS /W3 /Od LTWUI.C TSHOLD.C GRPREAD.C TSAUX.C >> BUILD.LOG
 IF ERRORLEVEL 1 GOTO FAIL
-CL /nologo /c /G0 /Gw /AS /W3 /Oas TSHELL.C TNOTICE.C >> BUILD.LOG
+CL /nologo /c /G0 /Gw /AS /W3 /Oas TSHELL.C TNOTICE.C PANOWN.C >> BUILD.LOG
 IF ERRORLEVEL 1 GOTO FAIL
 CL /nologo /c /G0 /Gw /AS /W3 /Os PROGMENU.C >> BUILD.LOG
 IF ERRORLEVEL 1 GOTO FAIL
--- a/TSHELL.RSP
+++ b/TSHELL.RSP
@@ -1,4 +1,5 @@
 LTWUI.OBJ TSMENU.OBJ TSBAR.OBJ VFAT.OBJ RAWREAD.OBJ TSNAMES.OBJ TSHELL.OBJ TSCP.OBJ TSHOLD.OBJ TSBOOT.OBJ+
+PANOWN.OBJ+
 PROGMENU.OBJ GRPREAD.OBJ TNOTICE.OBJ TSAUX.OBJ+
 TSSAVER.OBJ TSSAVCFG.OBJ TSSVOPT.OBJ SCFGCORE.OBJ SVCORE.OBJ TSDATE.OBJ DTCORE.OBJ
 TSHELL.EXE
