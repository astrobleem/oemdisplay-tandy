"""Stage the EX/HX packet that follows EXNEXT: automatic undo and clearer stops.

EXNEXT.PY keeps reproducing the preceding packet exactly. This recipe runs that
staging first, then applies the changes below to its private copy. No accepted
source, archive or driver byte is modified, and the six display drivers, fonts
and applications are the same files.

  * SETUP UPDATE saves SYSTEM.INI, WIN.INI, SETUP.INF and SOUND.DRV once in
    C:\\XTSAVE before the first install. C:\\UNDOXT puts them back, and removes
    our SOUND.DRV if Windows had none. Files already in C:\\XTSAVE without a
    finished record are never replaced or deleted; the install stops instead.
  * SETUP UPDATE refuses a Windows directory other than C:\\WINDOWS, which the
    later steps never supported, and checks free space before writing.
  * FIXXT keeps unrelated INI lines of 300 bytes or more instead of stopping
    and names the INI file when it does stop. It checks the WIN.INI startup
    lines before it changes SYSTEM.INI; a run= line over 290 bytes used to
    overrun a stack buffer afterwards. SETUP.INF is compared in full.
  * DISPWIN and WINXT.BAT no longer report a video reservation failure when a
    different step failed. START.TXT names the real installer.
  * The four-color 320x200 title in OEMSETUP.INF fits the DDK's 47 characters.
"""
from pathlib import Path
import argparse
import re
import runpy
import zipfile

HERE = Path(__file__).resolve().parent
EX = runpy.run_path(str(HERE/'EXNEXT.PY'))
require, once, edit = EX['require'], EX['once'], EX['edit']
PACKET = 'WXTEXR4.ZIP'
ADDED = {'WINXT/UNDOXT.BAT', 'WINXT/TROUBLE.TXT'}
# Packet file, then every place Setup copies it to.
CHANGED = {'START.TXT': ('START.TXT', 'WINXT\\START.TXT'),
           'SETUPXT.BAT': ('SETUPXT.BAT', 'WINXT\\SETUPXT.BAT'),
           'WINXT.BAT': ('WINXT\\WINXT.BAT', 'WINXT\\FILES\\WINXT.BAT'),
           'DISPWIN.BAT': ('WINXT\\DISPWIN.BAT',), 'OEMSETUP.INF': ('WINXT\\OEMSETUP.INF',)}
NEWROWS = (('UNDOXT.BAT', 'UNDOXT.BAT'), ('WINXT\\UNDOXT.BAT', 'UNDOXT.BAT'),
           ('WINXT\\TROUBLE.TXT', 'TROUBLE.TXT'))


def dos(text):
    """Consumer DOS text: ASCII, CRLF, at most 78 columns."""
    lines = text.strip('\n').split('\n')
    require(all(len(x) <= 78 for x in lines), 'DOS text line exceeds 78 columns')
    return ('\r\n'.join(lines) + '\r\n').encode('ascii')


UNDO_BAT = dos(r'''
@ECHO OFF
IF NOT EXIST C:\WINXT\FIXXT.EXE GOTO MISSING
C:\WINXT\FIXXT.EXE UNDO C:\WINDOWS
IF ERRORLEVEL 1 GOTO BAD
GOTO DONE
:MISSING
ECHO C:\WINXT\FIXXT.EXE is missing. Nothing was changed.
GOTO DONE
:BAD
ECHO Undo did not finish. Read the message above and C:\WINXT\TROUBLE.TXT.
:DONE
''')

START_TXT = dos(r'''
WINDOWS XT - QUICK START

Start each Windows session from plain DOS with C:\STARTXT.
Use C:\FIXXT from DOS to repair the current installation.
Use C:\UNDOXT from DOS to go back to your previous Windows settings.
If something stops, look up its message in C:\WINXT\TROUBLE.TXT.

The default desktop is fixed 320x200, 16 colors, without panning.
MODEXT /XR1 selects optional HPXY; MODEXT /320 returns to fixed.
For optional HPXY, XYCTL starts in Software mode. Its menu or Ctrl+Alt+H
selects Hardware. Ctrl+Alt+arrows pan; Ctrl+Alt+Home returns home.
WXTWHL supplies wheel scrolling in ordinary Windows controls.
The mouse uses COM1/IRQ4, 1200 baud, 7N1.

The current driver, original fonts/artwork, grabber and helpers are supplied.
To install or update, run SETUP.EXE from the extracted download on this DOS
computer. An installed Windows 3.0 system or its original Setup disks is
required. No separate support-file collection or host preparation is needed.

Guides: https://github.com/astrobleem/oemdisplay-tandy
''')

WINXT_BAT = dos(r'''
@ECHO OFF
C:\WINXT\CPSET.EXE READY C:\WINDOWS
IF ERRORLEVEL 1 GOTO STOP
C:\WINXT\FIXXT.EXE CHECK C:\WINDOWS C:\WINXT
IF ERRORLEVEL 1 GOTO STOP
C:\WINXT\RESERVE.COM
IF ERRORLEVEL 1 GOTO MEMORY
C:
CD \WINDOWS
XTCLEAN.COM
GOTO DONE
:MEMORY
ECHO Windows was not started. Read the RESERVE message above, then look it
ECHO up in C:\WINXT\TROUBLE.TXT.
GOTO DONE
:STOP
ECHO Startup refused. Run C:\FIXXT from plain DOS to repair the named entries.
:DONE
''')

TROUBLE_TXT = dos(r'''
WINDOWS XT - IF SOMETHING STOPS

Each step checks first and says why it stops. Read the last message on the
screen before you do anything else. Do not start Windows directly to get
around it.

GO BACK TO YOUR PREVIOUS WINDOWS SETTINGS
Exit Windows. At the DOS prompt run  C:\UNDOXT
This restores the SYSTEM.INI, WIN.INI, SETUP.INF and SOUND.DRV that SETUP
UPDATE saved in C:\XTSAVE before the first install. It first copies your
Windows XT versions of the two INI files there as SYSTEM.XT and WIN.XT,
in place of the ones from an earlier undo.
If Windows had no SOUND.DRV before, the one we added is removed.
Programs and files in C:\WINXT stay on the disk. To install again, run
C:\SETUPXT.
A copy exists only if Windows XT was first installed by this version or a
later one, with SETUP UPDATE. Without it, use your own backup.

IF YOUR SAVED DISPLAY WAS ALREADY A TANDY MODE
UNDOXT says so. Start that Windows with:
  C:
  CD \WINXT
  DISPWIN
To choose stock CGA or another display, run DISPLAY there instead and pick
it from the list in Windows Setup.

MESSAGES FROM RESERVE (video memory)
"need Tandy, text mode 3, BIOS 624K and DOS 3+"
   This needs an original Tandy 1000 EX or HX with 640 KB, in 80-column color
   text mode. Run MODE CO80 and try again. Memory drivers that change the
   640 KB layout are not supported.
"top video overlap already occupied"
"program loaded too high"
   Something loaded at the top of memory. Restart with fewer programs in
   CONFIG.SYS and AUTOEXEC.BAT, then start Windows XT first.
"unsupported or corrupt DOS arena", "allocation or verification failed"
   Restart the computer. If it repeats, start with a plain CONFIG.SYS.

MESSAGES FROM SETUP
"Exit Windows completely before running SETUP"
   You are in a DOS window. Close Windows and run it from plain DOS.
"SETUP UPDATE only updates Windows in C:\WINDOWS"
   The full desktop supports only that directory. For Windows elsewhere use
   the display drivers alone: DISPLAY and DISPWIN in the WINXT folder.
"Not enough free space on C:"
   No desktop files were copied. Free the amount shown and run SETUP again.
"C:\XTSAVE already holds files, but no finished record"
   They may be your own, or a copy that was cut short. Nothing was changed.
   Move the files out of C:\XTSAVE, then run C:\SETUPXT again.
"Missing original Windows 3.0 CGA.GR2"
   Restore CGA.GR2 to C:\WINDOWS\SYSTEM from your Windows disks.
"Required Windows 3.0 input missing or different"
   English Windows 3.0 is required. The file named under the message is
   missing or belongs to another version.

MESSAGES FROM FIXXT AND CPSET
"Managed font target changed" or "Different installed font preserved"
   A file with one of our font names has other contents. It was kept. Move
   it out of C:\WINDOWS\SYSTEM if you want the supplied font.
"A line in this INI file is too long"
   Our programs do not fit on the load= or run= line in the named file, or
   another line we must edit is too long. Shorten it, then run C:\SETUPXT.
"Protected target"
   The named file is read-only, hidden or a system file. If it is yours to
   change, run  ATTRIB -R  on it and try again.
"Unknown temporary replacement" or "Unowned temporary file"
   An earlier copy was interrupted. Keep the SIMPLE.* files it names until
   you have read them; they may hold your only original.
"Setup metadata differs; run FIXXT"
   Run C:\FIXXT.
"size differs" or "identity differs"
   The extracted files are damaged or mixed with another version. Extract
   the ZIP again into an empty folder.

SCREEN AND MOUSE
No sixteen colors after an update: UPDATE keeps your display. Exit Windows
   and run  C:\MODEXT /320  then  C:\STARTXT
Desktop scrolled away: press Ctrl+Alt+Home, or run PAN OFF in Windows.
A dialog is larger than the screen: use a wider mode, or the HPXY desktop
   with  C:\MODEXT /XR1
No mouse after full Setup: it needs a serial mouse on COM1, IRQ4. To keep
   another mouse, run C:\UNDOXT and use the display drivers alone.

Full guide: docs/TROUBLE.MD and docs/UNINSTALL.MD at
https://github.com/astrobleem/oemdisplay-tandy
''')

SAVE_C = r'''
/* One private copy of the four files that a first installation replaces and
 * Windows cannot rebuild. SAVED.OK is written last and pins each copy. */
#define SAVEDIR "C:\\XTSAVE"
#define SAVES 4
static const char *saveleaf[SAVES]={"SYSTEM.INI","WIN.INI","SETUP.INF","SOUND.DRV"};
static const char *savehead="WINDOWS XT ORIGINAL SETTINGS 1";
static unsigned long filecrc(const char *name){
 FILE *f;unsigned n,i,bit;unsigned long c=0xffffffffUL;
 f=fopen(name,"rb");if(!f)stop("Cannot read file",name);
 while((n=(unsigned)fread(io,1,sizeof(io),f))!=0)for(i=0;i<n;i++){
  c^=io[i];for(bit=0;bit<8;bit++)c=(c&1)?(c>>1)^0xedb88320UL:c>>1;
 }
 if(ferror(f)||fclose(f))stop("Cannot read file",name);
 return c^0xffffffffUL;
}
static void save_paths(const char *requested){
 display_route=2;not_windows();display_absolute(win,requested);path(sys,win,"SYSTEM");
 if(kind(sys)!=2)stop("Windows SYSTEM directory missing",sys);verify=1;
}
static unsigned long savebytes[SAVES],savesums[SAVES];
static int savehave[SAVES];
/* Read SAVED.OK and check every copy it names. Returns the fault, or 0. */
static const char *save_fault(void){
 static char text[400],file[PTH];char row[80],leaf[20],*p;unsigned long b,c;int i;FILE *f;unsigned k;
 path(file,SAVEDIR,"SAVED.OK");f=fopen(file,"rb");if(!f)return "Cannot read the saved-settings record";
 k=(unsigned)fread(text,1,sizeof(text)-1,f);if(ferror(f)||fclose(f))return "Cannot read the saved-settings record";text[k]=0;
 sprintf(row,"%s\r\n",savehead);p=text;
 if(strncmp(p,row,strlen(row)))return "The saved-settings record is damaged";
 p+=strlen(row);k=(unsigned)strlen(win);
 if(strncmp(p,win,k)||p[k]!='\r')return "The saved settings belong to another Windows directory";
 for(i=0;i<SAVES;i++)savehave[i]=0;
 for(p=strchr(p,'\n');p&&*++p;p=strchr(p,'\n')){
  if(sscanf(p,"%19s %lu %lx",leaf,&b,&c)!=3)return "The saved-settings record is damaged";
  for(i=0;i<SAVES;i++)if(!strcmp(leaf,saveleaf[i])){savehave[i]=1;savebytes[i]=b;savesums[i]=c;break;}
  if(i==SAVES)return "The saved-settings record is damaged";
 }
 for(i=0;i<SAVES;i++){
  if(i<3&&!savehave[i])return "The saved-settings record is incomplete";
  path(file,SAVEDIR,saveleaf[i]);
  if(savehave[i]&&!pinned_file(file,savebytes[i],savesums[i]))return "A saved file is missing or damaged";
 }
 return 0;
}
/* Any entry counts, hidden ones too: without a finished record none of it is
 * known to be ours, so nothing in the folder may be replaced or removed. */
static int save_folder_used(void){
 struct find_t f;char all[PTH];unsigned r;
 path(all,SAVEDIR,"*.*");
 for(r=_dos_findfirst(all,_A_HIDDEN|_A_SYSTEM|_A_SUBDIR,&f);!r;r=_dos_findnext(&f))
  if(strcmp(f.name,".")&&strcmp(f.name,".."))return 1;
 return r!=18&&r!=2; /* any error but "no more files" counts as used */
}
static int save_install(const char *requested,const char *support){
 char from[PTH],to[PTH],value[300],text[400],row[80];const char *fault;int i,h;
 save_paths(requested);path(to,SAVEDIR,"SAVED.OK");
 if(kind(to)==1){
  fault=save_fault();
  if(!fault){puts("Your original Windows settings are already saved in C:\\XTSAVE.");return 0;}
  printf("%s.\n",fault);
  stop("C:\\XTSAVE is not a usable copy. Nothing was changed.","Move the C:\\XTSAVE files elsewhere, then run C:\\SETUPXT again.");
 }
 recover(win);recover(sys);
 path(from,support,"SIMPLE.OK");inifile="SYSTEM.INI";loadini();
 if(kind(from)||(inivalue("shell",value)==1&&!stricmp(value,"TSHELL.EXE"))){
  puts("Windows XT is already installed. No copy of older settings can be made.");return 0;
 }
 i=kind(SAVEDIR);
 if(i==1)stop("A file named C:\\XTSAVE is in the way. Nothing was changed.",SAVEDIR);
 if(i&&save_folder_used())stop("C:\\XTSAVE already holds files, but no finished record. Nothing was changed.","Move the C:\\XTSAVE files elsewhere, then run C:\\SETUPXT again.");
 total=0;
 for(i=0;i<SAVES;i++){
  path(from,i<2?win:sys,saveleaf[i]);
  if(kind(from)==1)total+=(unsigned long)length(from);
  else if(i<3)stop("Windows file missing. Nothing was changed.",from);
 }
 space();
 if(!kind(SAVEDIR)&&mkdir(SAVEDIR))stop("Cannot create C:\\XTSAVE. Nothing was changed.",SAVEDIR);
 sprintf(text,"%s\r\n%s\r\n",savehead,win);
 for(i=0;i<SAVES;i++){
  path(from,i<2?win:sys,saveleaf[i]);path(to,SAVEDIR,saveleaf[i]);
  if(kind(from)!=1)continue;
  copy_new(from,to,0);
  sprintf(row,"%s %lu %08lx\r\n",saveleaf[i],(unsigned long)length(to),filecrc(to));strcat(text,row);
 }
 /* The record appears under its real name only after it is complete. */
 path(from,SAVEDIR,"SAVED.NEW");path(to,SAVEDIR,"SAVED.OK");
 h=create(from);writeall(h,(unsigned char *)text,(unsigned)strlen(text),from);closeout(h,from);
 if(rename(from,to))stop("Cannot finish the saved-settings record",to);
 fault=save_fault();if(fault)stop(fault,to);
 puts("Saved your original Windows settings in C:\\XTSAVE. C:\\UNDOXT restores them.");return 0;
}
static int save_undo(const char *requested){
 char from[PTH],to[PTH],n[PTH],o[PTH],j[PTH],answer[80];const char *fault;int i,ours;
 save_paths(requested);path(from,SAVEDIR,"SAVED.OK");
 if(kind(from)!=1)stop("There are no saved settings in C:\\XTSAVE. Nothing was changed.","Use your own backup. C:\\WINXT\\TROUBLE.TXT explains when a copy is made.");
 fault=save_fault();if(fault){printf("\n%s.",fault);stop("The saved settings cannot be used. Nothing was changed.",SAVEDIR);}
 for(i=0;i<2;i++){path(to,win,saveleaf[i]);regular_or_missing(to);}
 for(;i<SAVES;i++){path(to,sys,saveleaf[i]);regular_or_missing(to);}
 puts("This restores the Windows settings saved before Windows XT was installed:");
 for(i=0;i<SAVES;i++)if(savehave[i])printf("  %s\\%s\n",i<2?win:sys,saveleaf[i]);
 /* The record names SOUND.DRV only if Windows had one. Remove ours alone. */
 path(o,sys,SOUND_FILE);ours=!savehave[3]&&pinned_file(o,SOUND_BYTES,SOUND_CRC);
 if(ours)printf("  %s is removed; Windows had none before.\n",o);
 puts("Later changes to those files are replaced. Programs and C:\\WINXT are kept.");
 printf("Continue? [y/N] ");
 if(!fgets(answer,sizeof(answer),stdin)){puts("\nNothing was changed.");return 0;}
 trim(answer);if(stricmp(answer,"Y")){puts("Nothing was changed.");return 0;}
 recover(win);recover(sys);
 total=0;done=0;last=-1;for(i=0;i<SAVES;i++)if(savehave[i])total+=savebytes[i];space();
 for(i=0;i<2;i++){
  path(from,win,saveleaf[i]);path(to,SAVEDIR,i?"WIN.XT":"SYSTEM.XT");
  /* After an interrupted undo the first files are already the originals. */
  if(kind(from)!=1||pinned_file(from,savebytes[i],savesums[i]))continue;
  if(kind(to)&&remove(to))stop("Cannot replace an earlier Windows XT copy",to);
  copy_new(from,to,0);
 }
 for(i=0;i<SAVES;i++)if(savehave[i]){
  const char *dir=i<2?win:sys;
  path(from,SAVEDIR,saveleaf[i]);path(to,dir,saveleaf[i]);
  if(pinned_file(to,savebytes[i],savesums[i]))continue;
  begin(dir,saveleaf[i],n,o,j);copy_new(from,n,0);commit(dir,saveleaf[i],n,o,j);
  if(!pinned_file(to,savebytes[i],savesums[i]))stop("Restored file readback failed. Run C:\\UNDOXT again.",to);
 }
 path(to,sys,SOUND_FILE);
 if(ours&&pinned_file(to,SOUND_BYTES,SOUND_CRC)){if(remove(to)||kind(to))stop("Cannot remove the added SOUND.DRV. Run C:\\UNDOXT again.",to);}
 else if(!savehave[3]&&kind(to))printf("Kept %s. It is not the file we added.\n",to);
 puts("Your previous Windows settings are back.");
 if(grabber_selected())puts("Your saved display is a Tandy mode. Start Windows with DISPWIN from C:\\WINXT,\nor run DISPLAY there to choose another display.");
 else printf("Start Windows with WIN /R from %s.\n",win);
 return 0;
}
'''

FOREIGN_C = r'''
/* Longer lines are legal Windows text. Keep them byte for byte unless they
 * hold the very setting that has to be read or edited. */
static int foreign_line(const char *p,unsigned n,int active,const char *key){
 unsigned i=0,k=(unsigned)strlen(key);
 while(i<n&&(p[i]==' '||p[i]=='\t'))i++;
 if(i<n&&p[i]=='[')return 0;
 if(!active||(i<n&&p[i]==';'))return 1;
 if(i+k>n||strnicmp(p+i,key,k))return 1;
 for(i+=k;i<n&&(p[i]==' '||p[i]=='\t');i++);
 return i>=n||p[i]!='=';
}
'''

ROOM_C = r'''
/* Our startup commands join the user's run= and load= lines. Find a line that
 * has no room for them before SYSTEM.INI is switched to the new desktop. */
static void startup_room(void){
 char v[512];unsigned n;
 path(v,win,"WIN.INI");regular_or_missing(v);path(v,win,"SYSTEM.INI");regular_or_missing(v);
 inifile="WIN.INI";loadini();
 sectionvalue("windows","run",v);n=(unsigned)strlen(v);strupr(v);
 if(!strstr(v,"\\WXTWHL.EXE"))n+=(unsigned)strlen(home)+14;
 if(n>290U)stop("A line in this INI file is too long",inifile);
 sectionvalue("windows","load",v);n=(unsigned)strlen(v);strupr(v);
 if(!strstr(v,"\\TGCLIP.EXE"))n+=(unsigned)strlen(win)+12;
 if(!strstr(v,"\\PAN.EXE"))n+=(unsigned)strlen(win)+9;
 if(n>276U)stop("A line in this INI file is too long",inifile);
 inifile="SYSTEM.INI";loadini();
}
'''

SPACE_C = r'''
/* Count only what is not already in place. A first installation also copies
 * the desktop into C:\WINDOWS after this step. */
static void need_space(int fresh)
{
 struct diskfree_t d;U32 cluster,need=131072UL,most=0,avail,size;unsigned i,a;
 if(_dos_getdiskfree(3,&d)||!d.bytes_per_sector||!d.sectors_per_cluster)stop("Cannot determine free space on C:.","");
 cluster=(U32)d.bytes_per_sector*d.sectors_per_cluster;
 for(i=0;i<NFILES;i++)if((fresh||strncmp(files[i].path,"W30\\",4))&&!checked_existing[i]){
  size=(files[i].size+cluster-1)/cluster*cluster;
  if(replace_existing[i]){if(size>most)most=size;}else need+=size;
 }
 need+=most;if(!attr("C:\\WINXT\\SIMPLE.OK",&a))need+=720896UL;
 avail=(U32)d.avail_clusters*cluster;
 printf("C: free %lu bytes; this step needs %lu bytes.\n",avail,need);
 if(avail<need)stop("Not enough free space on C:. The desktop files were not copied.","Free the space shown above, then run SETUP again.");
}
'''


def fixxt(s, winxt_bytes):
    m = re.search(r'static const char \*names\[\]=\{(.*?)\};', s)
    names = re.findall(r'"([A-Z0-9.]+)"', m[1])
    m = re.search(r'static unsigned long sizes\[\]=\{(.*?)\};', s)
    sizes = m[1].split(',')
    sizes[names.index('WINXT.BAT')] = f'{winxt_bytes}UL'
    s = once(s, m[1], ','.join(sizes))
    long_line = 'stop("A line in this INI file is too long",inifile);'
    s = once(s, 'static int inivalue(', FOREIGN_C.lstrip('\n') + 'static int inivalue(')
    s = once(s, 'if(n>=sizeof(line))stop("INI line too long","");memcpy(line,p,n);line[n]=0;trim(line);if',
             'if(n>=sizeof(line)){if(!foreign_line(p,n,boot,key))' + long_line +
             'p+=n;continue;}memcpy(line,p,n);line[n]=0;trim(line);if')
    s = once(s, '  if(n>=sizeof(line))stop("INI line too long",key);\n',
             '  if(n>=sizeof(line)){\n   if(!foreign_line(p,n,active,key))' + long_line + '\n'
             '   if(used+n>CAP)stop("INI too large",key);\n'
             '   memcpy(newini+used,p,n);used+=n;p+=n;continue;\n  }\n')
    s = once(s, '  if(n>=sizeof(line))stop("INI line too long",key);memcpy(line,p,n);',
             '  if(n>=sizeof(line)){if(!foreign_line(p,n,active,key))' + long_line +
             'p+=n;continue;}\n  memcpy(line,p,n);')
    s = once(s, ' sprintf(wanted,"%s=%s\\r\\n",key,value);\n',
             ' if(strlen(key)+strlen(value)+4>sizeof(wanted))' + long_line + '\n'
             ' sprintf(wanted,"%s=%s\\r\\n",key,value);\n')
    s = once(s, ' sound_selection();mode=profile();checkfiles(mode);\n',
             ' sound_selection();mode=profile();\n'
             ' if(!checking&&mode!=KEEP_XRSYNC&&mode!=KEEP_DISPLAY)startup_room();\n checkfiles(mode);\n')
    s = once(s, '\nint main(int argc,char **argv){', ROOM_C + '\nint main(int argc,char **argv){')
    # A sampled match let a damaged SETUP.INF pass here and then stop in CPSET.
    s = once(s, ' if(verify||!stricmp(leaf,"XTCLEAN.COM")||',
             ' if(verify||!stricmp(leaf,"SETUP.INF")||!stricmp(leaf,"XTCLEAN.COM")||')
    s = once(s, '#include "PANINT.H"\n', '#include "PANINT.H"\n' + SAVE_C)
    return once(s, ' if(argc==2&&!stricmp(argv[1],"/FAIL"))return 2;\n',
                ' if(argc==4&&!stricmp(argv[1],"SAVE"))return save_install(argv[2],argv[3]);\n'
                ' if(argc==3&&!stricmp(argv[1],"UNDO"))return save_undo(argv[2]);\n'
                ' if(argc==2&&!stricmp(argv[1],"/FAIL"))return 2;\n')


def prep(s):
    s = once(s, ' absolute(roots[0],argv[2]);\n',
             ' absolute(roots[0],argv[2]);\n'
             ' if(!fresh&&stricmp(roots[0],"C:\\\\WINDOWS"))\n'
             '  stop("SETUP UPDATE only updates Windows in C:\\\\WINDOWS. Nothing was changed.",\n'
             '       "For Windows elsewhere use DISPLAY and DISPWIN in the WINXT folder.");\n')
    s = once(s, '\nstatic U32 expected_media(char *leaf)', SPACE_C.rstrip('\n') +
             '\nstatic U32 expected_media(char *leaf)')
    return once(s, '"Compiled preparation inventory differs.","");\n',
                '"Compiled preparation inventory differs.","");\n need_space(fresh);\n')


def batches(body):
    text = body['WINXT/DISPWIN.BAT'].decode('ascii').replace('\r\n', '\n')
    text, count = re.subn(r'(FIXXT (?:GRABBER|PANINIT) \S+\nIF ERRORLEVEL 1 GOTO )STOP', r'\1HELPER', text)
    require(count == 4, 'DISPWIN helper steps changed')
    text = once(text, 'ECHO Video reservation failed. Windows was not started.\n',
                'ECHO Video reservation failed. Windows was not started.\nGOTO DONE\n:HELPER\n'
                'ECHO Display support is not ready. Read the FIXXT message above.\n'
                'ECHO Windows was not started.\n')
    body['WINXT/DISPWIN.BAT'] = dos(text)
    text = body['WINXT/SETUPXT.BAT'].decode('ascii').replace('\r\n', '\n')
    text = once(text, ':FINISH\nIF NOT EXIST C:\\WINDOWS\\SYSTEM.INI GOTO STOP\n'
                'IF NOT EXIST C:\\WINDOWS\\SYSTEM\\KERNEL.EXE GOTO STOP\nCD \\WINXT\n',
                ':FINISH\nIF NOT EXIST C:\\WINDOWS\\SYSTEM.INI GOTO STOP\n'
                'IF NOT EXIST C:\\WINDOWS\\SYSTEM\\KERNEL.EXE GOTO STOP\nCD \\WINXT\n'
                'FIXXT SAVE C:\\WINDOWS C:\\WINXT\nIF ERRORLEVEL 1 GOTO STOP\n')
    body['WINXT/SETUPXT.BAT'] = ('\r\n'.join(text.split('\n'))).encode('ascii')
    body['WINXT/OEMSETUP.INF'] = once(body['WINXT/OEMSETUP.INF'].decode('ascii'),
        '"Tandy EX/HX 320x200 4 colors (cyan/magenta/white)"',
        '"Tandy EX/HX 320x200 4 colors (cyan/magenta)"').encode('ascii')
    body['WINXT/WINXT.BAT'] = WINXT_BAT
    body['WINXT/START.TXT'] = START_TXT
    body['WINXT/UNDOXT.BAT'] = UNDO_BAT
    body['WINXT/TROUBLE.TXT'] = TROUBLE_TXT


def readme(text):
    text = once(text, 'Use C:\\STARTXT on every later launch.',
                'UPDATE first saves your original settings in C:\\XTSAVE. Run\n'
                'C:\\UNDOXT from DOS to restore them. If a step stops, look up its\n'
                'message in WINXT\\TROUBLE.TXT.\n'
                'Use C:\\STARTXT on every later launch.')
    return once(text, 'Updates replace only the\nrecognized original/earlier narrow XTCSYS when already selected '
                'for HPXY or a supported fixed\nXTC-font display. Unknown/custom font bytes or shadow files are refused,\n'
                'not overwritten. Unrelated font choices and display selections survive.',
                'Updates replace only the\nrecognized original/earlier narrow XTCSYS when already selected\n'
                'for HPXY or a supported fixed XTC-font display. Unknown/custom font\n'
                'bytes or shadow files are refused, not overwritten. Unrelated font\n'
                'choices and display selections survive.')


def tables(native, body):
    """Extend the compiled inventory that EXNEXT's bindings just wrote."""
    file = native/'SETFILES.H'
    s = file.read_bytes().decode('ascii').replace('\r\n', '\n')
    for name, targets in CHANGED.items():
        size = len(body['WINXT/'+name])
        s, count = re.subn(r'(,"'+re.escape(name)+r'",)\d+UL(,0\})', lambda m: m[1]+f'{size}UL'+m[2], s)
        require(count == len(targets), 'Setup copy rows changed for '+name)
    if '"UNDOXT.BAT"' not in s:
        s = once(s, '\n};\n#define NFILES', '\n' + '\n'.join(
            '{"%s","%s",%dUL,0},' % (t.replace('\\', '\\\\'), n, len(body['WINXT/'+n]))
            for t, n in NEWROWS) + '\n};\n#define NFILES')
    file.write_bytes(s.replace('\n', '\r\n').encode('ascii'))
    file = native/'SETINPUT.H'
    s = file.read_bytes().decode('ascii').replace('\r\n', '\n')
    if 'UNDOXT.BAT' not in s:
        require(s.rstrip().endswith('};'), 'Input CRC table end changed')
        s = s.rstrip()[:-2] + ''.join(' 0x00000000UL, /* %s */\n' % t for t, n in NEWROWS) + '};\n'
    file.write_bytes(s.replace('\n', '\r\n').encode('ascii'))
    rows = re.findall(r'\{"(?:[^"\\]|\\.)*","(?:[^"\\]|\\.)*",\d+UL,\d\}',
                      (native/'SETFILES.H').read_text())
    crcs = re.findall(r'0x[0-9a-f]{8}UL,', (native/'SETINPUT.H').read_text())
    require(len(rows) == len(crcs) == 432, 'Setup inventory and CRC table differ')


def load(out):
    root = out/'expanded'
    return {p.relative_to(root).as_posix(): p.read_bytes() for p in root.rglob('*') if p.is_file()}


def stage(out, source):
    EX['stage'](out, source)
    native, body = out/'native', load(out)
    batches(body)
    body['README.TXT'] = readme(body['README.TXT'].decode('ascii').replace('\r\n', '\n')
                                ).replace('\n', '\r\n').encode('ascii')
    edit(native/'FIXXT.C', lambda s: fixxt(s, len(WINXT_BAT)))
    edit(native/'XRPREP.C', prep)
    s = (native/'DOSCORE.H').read_bytes()
    require(s.count(b'before running XSETUP.') == 2, 'Shared stop text changed')
    (native/'DOSCORE.H').write_bytes(s.replace(b'before running XSETUP.', b'before running SETUP.'))
    edit(native/'SETUP.C', lambda s: once(once(s, '#define FRESH_COUNT 429', '#define FRESH_COUNT 432'),
                                         '#define UPDATE_COUNT 140', '#define UPDATE_COUNT 143'))
    for name, data in body.items():
        (out/'expanded'/name).write_bytes(data)
    tables(native, body)


def bind(out):
    native = out/'native'
    f = (native/'FIXXT.EXE').read_bytes()
    require(f[:2] == b'MZ', 'First-party FIXXT not built')
    (out/'expanded/WINXT/FIXXT.EXE').write_bytes(f)
    body = load(out)
    pinrow = runpy.run_path(str(HERE/'PREPARE.PY'))['pinrow']
    (native/'SETPINS.H').write_bytes(('static struct pin pins[]={\r\n' + ''.join(
        pinrow(n[6:].replace('/', '\\'), b) + '\r\n'
        for n, b in sorted(body.items()) if n.startswith('WINXT/')) + '};\r\n').encode('ascii'))
    file = native/'SETFILES.H'
    s, count = re.subn(r'(,"FIXXT\.EXE",)\d+UL(,0\})', lambda m: m[1]+f'{len(f)}UL'+m[2], file.read_text())
    require(count == 2, 'Setup copy rows changed for FIXXT.EXE')
    file.write_bytes(s.replace('\n', '\r\n').encode('ascii'))
    tables(native, body)


def pack(out):
    f = (out/'native/SETUP.EXE').read_bytes()
    require(f[:2] == b'MZ', 'First-party SETUP not built')
    (out/'expanded/SETUP.EXE').write_bytes(f)
    body, expected = load(out), EX['baseline']()
    EX['system_audit'](body, expected[EX['DEFAULT_FONT']])
    require(set(body) == set(expected)-{'WINXT/CGA.GR2'} | ADDED, 'Unexpected full packet inventory')
    allowed = ({'README.TXT', 'WINXT/HPXY.INF', 'SETUP.EXE', 'WINXT/FIXXT.EXE', EX['DEFAULT_FONT']} |
               {'WINXT/'+n for n in EX['DRIVERS']} | {'WINXT/'+n for n in CHANGED})
    require({k for k in set(body)-ADDED if body[k] != expected[k]} == allowed, 'Scope differs from this recipe')
    for name, data in body.items():
        require(re.fullmatch(r'[A-Z0-9_]{1,8}(\.[A-Z0-9]{1,3})?', name.rsplit('/', 1)[-1]), 'Not an 8.3 name: '+name)
        if name.endswith('.BAT') or name in ('README.TXT', 'WINXT/START.TXT', 'WINXT/TROUBLE.TXT'):
            require(data.endswith(b'\n') and data.count(b'\n') == data.count(b'\r\n'), 'Not CRLF text: '+name)
    dest = out/PACKET
    require(not dest.exists(), 'Candidate archive already exists')
    with zipfile.ZipFile(dest, 'w', compression=zipfile.ZIP_STORED) as z:
        for name, data in sorted(body.items()):
            item = zipfile.ZipInfo(name, (1980, 1, 1, 0, 0, 0))
            item.create_system = 0
            item.external_attr = 32
            z.writestr(item, data)
    require(EX['archive_bytes'](dest) == body, 'Final archive readback differs')
    print(f'{dest}: {dest.stat().st_size:,} bytes, {len(body)} members')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('phase', choices=('stage', 'bind', 'pack'))
    p.add_argument('--out', type=Path, required=True)
    p.add_argument('--drivers', type=Path)
    a = p.parse_args()
    if a.phase == 'stage':
        require(a.drivers is not None, 'Supply six qualified driver inputs')
        stage(a.out, a.drivers)
    else:
        globals()[a.phase](a.out)
