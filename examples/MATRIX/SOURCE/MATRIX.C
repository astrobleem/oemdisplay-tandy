/* MATRIX: digital-rain screen saver for Windows 3.0 on an 8088.
   Drawing is budgeted. Each timer tick may spend about 44 ms of 8088 time, so a
   stream advances only when its cells fit that budget. Changed cells are copied
   from one cached glyph atlas, one 8x8 BitBlt each, and the screen is wiped to
   black in strips. Known drivers keep their direct video path.
   No mode switch, driver patch, hook, password, or background installation. */
#define WINVER 0x0300
#ifndef MATRIX_HOST
#include <windows.h>
#endif
#define MAXCOL 80
#define ROWS 25
#define MAXCELL (MAXCOL*ROWS)
#define SIGNS 32            /* rain glyphs: invented signs and digits */
#define GLYPHS 44           /* plus the capitals and digits of the magic words */
#define TICK_MS 55          /* timer period */
#define CALL_US 8000L       /* about one GDI call on the 8088 */
#define TICK_US 44000L      /* drawing budget per tick: 4 cells in 16 colors */
#define WIPE_US 34000L      /* largest black strip cleared in one tick */
#define WORD_TICKS 70       /* a magic word stays about 4 seconds */
static unsigned char glyph[MAXCELL],level[MAXCELL];
static unsigned char stale[(MAXCELL+7)/8];     /* bit set: cell must be painted again */
static unsigned char live[MAXCOL];
static int head[MAXCOL],length[MAXCOL],period[MAXCOL],countdown[MAXCOL];
static unsigned short rng=391;
static int columns,fast,colors,screenW,screenH,kind,pxUs,streams;
static int staleCount,cellsPerTick,wipeTop,wipeRows,rotate,cursor;
static int wordCol,wordRow,wordLeft,wordWait,wordWhich;
static long cellUs,tickUs;
static unsigned long ticks;
static const unsigned char font[GLYPHS][8]={
 {48,72,132,138,146,162,66,48},
 {16,48,16,16,16,16,56,0},
 {120,132,4,8,16,32,126,0},
 {120,132,4,56,4,132,120,0},
 {8,24,40,72,254,8,8,0},
 {252,128,248,4,4,132,120,0},
 {56,64,128,248,132,132,120,0},
 {254,4,8,16,32,32,32,0},
 {120,132,132,120,132,132,120,0},
 {120,132,132,124,4,8,112,0},
 {12,24,48,126,12,24,48,96},
 {0,102,153,0,102,153,0,0},
 {170,0,170,0,170,0,170,0},
 {16,56,124,16,16,56,124,254},
 {60,66,153,165,165,153,66,60},
 {102,153,0,102,153,0,0,0},
 {128,160,254,160,254,160,160,0},
 {56,68,130,130,130,130,68,56},
 {108,68,68,68,68,68,68,108},
 {130,130,68,56,16,16,16,16},
 {16,16,16,16,124,56,16,0},
 {128,192,224,240,248,252,254,0},
 {126,66,66,66,66,66,66,126},
 {255,129,189,165,165,189,129,255},
 {146,0,73,0,146,0,73,0},
 {0,130,68,40,16,0,0,0},
 {16,40,40,68,68,130,130,254},
 {96,144,150,105,9,118,136,0},
 {128,68,40,16,40,68,128,0},
 {84,84,84,0,84,84,0,0},
 {192,128,128,128,128,128,128,192},
 {130,130,130,146,170,170,84,40},
 {130,130,130,146,170,170,84,40},
 {56,16,16,16,16,16,56,0},
 {130,194,162,146,138,134,130,0},
 {252,130,129,129,129,130,252,0},
 {56,68,130,130,130,68,56,0},
 {56,68,64,56,4,68,56,0},
 {130,68,40,16,40,68,130,0},
 {254,16,16,16,16,16,16,0},
 {56,68,68,124,68,68,68,0},
 {130,68,40,16,16,16,16,0},
 {56,68,68,56,68,68,56,0},
 {56,68,68,68,68,68,56,0}};
static const char wordText[3][11]={"WINDOWS XT","TANDY","8088"};
static const int wordSize[3]={10,5,4};
static const char wordLetters[]="WINDOSXTAY80";
static unsigned random16(void){rng=(unsigned short)((unsigned long)rng*25173UL+13849UL);return (unsigned)rng;}
static void paintCell(int c,int r);
static void wipeStrip(int y,int h);
static int isStale(int n){return ((int)stale[n>>3]>>(n&7))&1;}
static void setStale(int n){if(!isStale(n)){stale[n>>3]|=(unsigned char)(1<<(n&7));staleCount++;}}
static void clearStale(int n){if(isStale(n)){stale[n>>3]&=(unsigned char)~(1<<(n&7));staleCount--;}}
/* Set a cell of the model. Painting happens later, inside the budget. */
static void place(int c,int r,int g,int shade){
 int n;
 if(r<0||r>=ROWS)return;
 n=r*columns+c;
 if((int)glyph[n]!=g||(int)level[n]!=shade){
  glyph[n]=(unsigned char)g;
  level[n]=(unsigned char)shade;
  setStale(n);}}
/* Rain step for one cell; fresh draws a new sign for a cell that has just lit up. */
static void cell(int c,int r,int shade,int fresh){int n;
 if(r<0||r>=ROWS)return;
 n=r*columns+c;
 if(fresh)glyph[n]=(unsigned char)(random16()>>11);
 if(fresh||(int)level[n]!=shade){level[n]=(unsigned char)shade;setStale(n);}}
/* Cells above the wipe front are black or painted; cells below it are not yet trusted. */
static int drawable(int r){return fast||(r+1)*8<=wipeTop;}
/* Rows the wipe has just covered are black, so their dark cells need no paint. */
static void wipeAdvance(int oldTop,int newTop){int r,c,n;
 for(r=0;r<ROWS;r++)if((r+1)*8>oldTop&&(r+1)*8<=newTop)
  for(c=0;c<columns;c++){n=r*columns+c;if(!level[n])clearStale(n);}
 wipeTop=newTop;}
/* One timer tick of drawing: the wipe first, then stale cells in a rotating scan,
   stopping before the tick would exceed TICK_US. Cells are numbered row by row, so
   the cells above the wipe front are exactly those below drawN; the scan never
   divides except to find the row of a cell it is about to paint. Nothing waits forever. */
static void drawTick(void){int n,r,c,total,drawN,scanned,rows;
 tickUs=0;total=columns*ROWS;
 if(!fast&&wipeTop<screenH){
  rows=wipeRows;if(wipeTop+rows>screenH)rows=screenH-wipeTop;
  wipeStrip(wipeTop,rows);
  tickUs+=CALL_US+(long)rows*screenW*pxUs;
  wipeAdvance(wipeTop,wipeTop+rows);}
 drawN=(wipeTop/8)*columns;
 n=cursor;scanned=0;
 while(staleCount>0&&scanned<total){
  if(n>=drawN){scanned+=total-n;n=0;continue;}
  if((n&7)==0&&!stale[n>>3]){n+=8;scanned+=8;}
  else{
   if(isStale(n)){
    if(tickUs+cellUs>TICK_US)break;
    r=n/columns;c=n-r*columns;
    clearStale(n);paintCell(c,r);tickUs+=cellUs;}
   n++;scanned++;}
  if(n>=total)n=0;}
 cursor=n;}
static void startStream(int c){
 live[c]=1;head[c]=-(int)(random16()%ROWS);length[c]=11+(int)(random16()%14);
 period[c]=5+(int)(random16()%4);countdown[c]=1+(int)(random16()%period[c]);}
/* A stream ended: start another in a dark column, so the live count stays fixed. */
static void spawn(void){int c=(int)(random16()%columns),i;
 for(i=0;i<columns;i++){
  if(!live[c]){startStream(c);return;}
  if(++c==columns)c=0;}}
static void advance(int c){int h,len;
 h=++head[c];len=length[c];
 cell(c,h-len,0,0);cell(c,h-len/2,1,0);cell(c,h-1,2,0);cell(c,h,3,1);
 if(h-len>=ROWS){live[c]=0;spawn();}}
static int glyphFor(int ch){
 int i;
 for(i=0;wordLetters[i];i++)if((int)wordLetters[i]==ch)return SIGNS+i;
 return SIGNS;}
static void startWord(void){int i;
 wordWhich=(int)(random16()%3);
 wordCol=(int)(random16()%columns);
 wordRow=(int)(random16()%(ROWS-wordSize[wordWhich]+1));
 for(i=0;i<wordSize[wordWhich];i++)
  if(wordText[wordWhich][i]!=' ')place(wordCol,wordRow+i,glyphFor(wordText[wordWhich][i]),3);
 wordLeft=WORD_TICKS;wordWait=2600+(int)(random16()%1200);}
static void endWord(void){int i,r,n;
 for(i=0;i<wordSize[wordWhich];i++){
  if(wordText[wordWhich][i]==' ')continue;
  r=wordRow+i;n=r*columns+wordCol;
  if((int)level[n]==3)place(wordCol,r,glyph[n],0);}}
/* Now and then a lit cell of a stream takes a new sign. */
static void flicker(void){int c=(int)(random16()%columns),r,n;
 if(!live[c])return;
 r=head[c]-(int)(random16()%length[c]);
 if(r<0||r>=ROWS)return;
 n=r*columns+c;
 if(level[n])place(c,r,(int)(random16()>>11),(int)level[n]);}
/* Advance each due stream, in turn, while the backlog fits the budget. */
static void stepRain(void){int i,c;
 ticks++;
 for(i=0;i<columns;i++){
  c=rotate+i;if(c>=columns)c-=columns;
  if(!live[c])continue;
  if(countdown[c]>1){countdown[c]--;continue;}
  if(staleCount>=cellsPerTick)continue;
  countdown[c]=period[c];
  advance(c);}
 if(++rotate>=columns)rotate=0;
 if(wordLeft>0){if(--wordLeft==0)endWord();}
 else if(--wordWait<=0)startWord();
 if(random16()%16==0)flicker();}
/* Start a new picture: every cell stale, no stream lit, budget for the mode. */
static void resetRain(int cols){int c,n;
 columns=cols;rng=391;ticks=0;rotate=0;cursor=0;staleCount=0;
 wordLeft=0;wordWait=2600+(int)(random16()%1200);
 for(n=0;n<MAXCELL;n++){glyph[n]=0;level[n]=0;}
 for(n=0;n<(MAXCELL+7)/8;n++)stale[n]=0;
 for(n=0;n<columns*ROWS;n++)setStale(n);
 for(c=0;c<MAXCOL;c++)live[c]=0;
 if(!fast)kind=colors==16?0:colors==2?3:screenW==320?1:2;
 pxUs=colors==16?40:colors==2?5:12;
 cellUs=fast?0L:CALL_US+64L*pxUs;
 cellsPerTick=fast?MAXCELL:(int)(TICK_US/cellUs);
 wipeRows=(int)((WIPE_US-CALL_US)/((long)screenW*pxUs));
 if(wipeRows<1)wipeRows=1;
 wipeTop=fast?screenH:0;
 /* Long trails cost nothing extra: a step changes four cells however long the stream is. */
 streams=colors==16?13:15;
 for(c=0;c<streams;c++){
  n=(int)(random16()%columns);
  while(live[n])n=(n+1)%columns;
  startStream(n);}}
#ifdef MATRIX_HOST
static unsigned char shown[MAXCELL],shownGlyph[MAXCELL];
static int blitCount,wipeCount;
static void paintCell(int c,int r){
 int n=r*columns+c;
 assert(c>=0&&c<columns&&r>=0&&r<ROWS);
 blitCount++;
 shown[n]=level[n];
 shownGlyph[n]=glyph[n];}
static void wipeStrip(int y,int h){int r,c,n;wipeCount++;
 for(r=0;r<ROWS;r++)if((r+1)*8>y&&(r+1)*8<=y+h)for(c=0;c<columns;c++){n=r*columns+c;shown[n]=0;}}
#endif

/* Validated fixed layouts. Kind 0=16-color packed, 1=CGA packed 2bpp,
   2=Tandy 640 pair-of-plane-bytes, 3=CGA monochrome. */
static unsigned rowOffset(int y,int banks){return (unsigned)((y&(banks-1))*8192U+(y/banks)*(banks==4?160:80));}
static void packedRow(unsigned char *out,unsigned bits,int shade,int kind,int row){
 int x,per,color;unsigned b;
 if(kind==0)color=shade==3?15:shade==2?10:shade==1?2:0;
 else if(kind==1)color=shade==3?3:shade?1:0;
 else if(kind==2)color=shade==3?3:shade?2:0;
 else color=shade?1:0;
 if(kind!=0&&shade==1)bits&=(row&1)?0xAA:0x55;
 if(kind==3&&shade==2)bits&=(row&1)?0xFF:0xDD;
 if(kind==2){out[0]=(unsigned char)((color&1)?bits:0);out[1]=(unsigned char)((color&2)?bits:0);return;}
 per=kind==0?2:kind==1?4:8;
 for(x=0;x<8;x+=per){int j;b=0;for(j=0;j<per;j++)b=(b<<(8/per))|((bits&(128U>>(x+j)))?color:0);out[x/per]=(unsigned char)b;}}
#ifndef MATRIX_HOST
static HINSTANCE instance;
static HWND saver,qa,overlay;
static HWND previousActive,previousFocus;
static int saverMode,draining,returnFocus,mouseHeld,mouseGesture;
static BYTE initialKeys[256],downKeys[256];
static DWORD armStarted,lastInput;
static char wakeReason[40];
static HCURSOR previousCursor;
static HDC screenDC,backDC;
static HBITMAP bitmap,oldBitmap;
 static int banks,bytesPerCell;
static unsigned char bios;
static int running,hidden,closing,forceGDI,testing,capture,qaMode,testStep,testFrames,activated,recovering;
static DWORD started,firstTick,drawMs,maxDraw,freeWarm,startup,restoreMs;
static unsigned long totalCells;
static POINT origin;
static char logpath[144],driver[128],why[40];
static HGLOBAL snapshot;
static unsigned char FAR *snap;
static unsigned char FAR *vram=(unsigned char FAR *)0xb8000000L;
static unsigned offsets[200];
static unsigned char packed[4][256][4];
static int qaDrainStage;

static void logtext(char *s){HFILE f=_lopen(logpath,OF_WRITE);if(f==HFILE_ERROR)f=_lcreat(logpath,0);if(f!=HFILE_ERROR){_llseek(f,0L,2);_lwrite(f,s,lstrlen(s));_lclose(f);}}
static void dump(char *name){HFILE f;char path[144];int i;if(!fast){logtext("CAPTURE skipped: unverified framebuffer\r\n");return;}lstrcpy(path,logpath);for(i=lstrlen(path)-1;i>=0&&path[i]!='\\';i--);path[i+1]=0;lstrcat(path,name);f=_lcreat(path,0);if(f!=HFILE_ERROR){_lwrite(f,(LPSTR)vram,banks==4?32768U:16384U);_lclose(f);}}
static int detect(void){HDC dc;HMODULE mod;char *base;int i;
 screenW=GetSystemMetrics(SM_CXSCREEN);screenH=GetSystemMetrics(SM_CYSCREEN);dc=GetDC(NULL);colors=GetDeviceCaps(dc,NUMCOLORS);ReleaseDC(NULL,dc);
 if(GetWinFlags()&WF_PMODE)return 0;
 mod=GetModuleHandle("DISPLAY");driver[0]=0;if(mod)GetModuleFileName(mod,driver,sizeof(driver));base=driver;for(i=0;driver[i];i++)if(driver[i]=='\\'||driver[i]==':')base=driver+i+1;
 bios=*((unsigned char FAR *)0x00400049L);banks=2;if(*((unsigned char FAR *)0x00400062L)!=0)return 0;
 if(screenH!=200)return 0;
 if(screenW==160&&colors==16&&bios==8&&!lstrcmpi(base,"TNDY160.DRV")){kind=0;return 1;}
 if(screenW==320&&colors==16&&bios==9&&!lstrcmpi(base,"TANDY88.DRV")){kind=0;banks=4;return 1;}
 if(screenW==320&&colors==4&&bios==4&&!lstrcmpi(base,"TNDY3204.DRV")){kind=1;return 1;}
 if(screenW==640&&colors==4&&bios==10&&!lstrcmpi(base,"TNDY6404.DRV")){kind=2;banks=4;return 1;}
 if(screenW==640&&colors==2&&bios==6&&!lstrcmpi(base,"TNDY6402.DRV")){kind=3;return 1;}
 return 0;}
static void paintCell(int c,int r){int y,n=r*columns+c,s=level[n];unsigned bits,off;unsigned char *p;int j;
 totalCells++;
 if(fast){for(y=0;y<8;y++){bits=font[glyph[n]][y];if(kind!=0&&s==1)bits&=(y&1)?0xAA:0x55;if(kind==3&&s==2)bits&=(y&1)?0xFF:0xDD;
 p=packed[s][bits];off=offsets[r*8+y]+c*bytesPerCell;for(j=0;j<bytesPerCell;j++)vram[off+j]=p[j];}}
 else BitBlt(screenDC,c*8,r*8,8,8,backDC,glyph[n]*8,s*8,SRCCOPY);}
static void wipeStrip(int y,int h){PatBlt(screenDC,0,y,screenW,h,BLACKNESS);}
/* Shade bands of the atlas, as the direct path draws them: shade 1 and 2 may be dithered. */
static int shadeBits(int s,int y,int bits){
 if(s==0)return 0;
 if(kind!=0&&s==1)bits&=(y&1)?0xAA:0x55;
 if(kind==3&&s==2)bits&=(y&1)?0xFF:0xDD;
 return bits;}
/* Ink colors by screen kind (16 colors, 320x4, 640x4, 640x2) and shade 0 to 3. */
static const COLORREF inks[4][4]={
 {RGB(0,0,0),RGB(0,128,0),RGB(0,255,0),RGB(255,255,255)},
 {RGB(0,0,0),RGB(0,255,255),RGB(0,255,255),RGB(255,255,255)},
 {RGB(0,0,0),RGB(0,255,0),RGB(0,255,0),RGB(255,255,255)},
 {RGB(0,0,0),RGB(255,255,255),RGB(255,255,255),RGB(255,255,255)}};
/* Build the glyph atlas once: 44 glyphs by 4 shades, one 8x8 cell each, in a memory
   bitmap. Each band is a one-bit picture whose ink becomes the shade color.
   On a two-color screen the bitmap is one-bit too, and which bit value is white is
   not the same on every driver, so one known ink pixel is read back and the bands
   are built again with the other polarity if it came out black. */
static int buildAtlas(void){HGLOBAL mem;unsigned char FAR *p;HDC src;HBITMAP mono,oldMono;
 int s,y,g,bits,inkBit,attempt,ok=1;
 backDC=CreateCompatibleDC(screenDC);
 bitmap=CreateCompatibleBitmap(screenDC,GLYPHS*8,32);
 if(!backDC||!bitmap)return 0;
 oldBitmap=SelectObject(backDC,bitmap);
 SetBkColor(backDC,RGB(0,0,0));
 for(attempt=0,inkBit=colors==2;attempt<2;attempt++,inkBit=!inkBit){
  mem=GlobalAlloc(GMEM_MOVEABLE,(DWORD)GLYPHS*32);
  if(!mem)return 0;
  p=(unsigned char FAR *)GlobalLock(mem);
  if(!p){GlobalFree(mem);return 0;}
  for(s=0;s<4;s++)for(y=0;y<8;y++)for(g=0;g<GLYPHS;g++){
   bits=shadeBits(s,y,font[g][y]);
   p[(s*8+y)*GLYPHS+g]=(unsigned char)(inkBit?bits:~bits);}
  mono=CreateBitmap(GLYPHS*8,32,1,1,(LPSTR)p);
  GlobalUnlock(mem);GlobalFree(mem);
  if(!mono)return 0;
  src=CreateCompatibleDC(screenDC);
  if(!src){DeleteObject(mono);return 0;}
  oldMono=SelectObject(src,mono);
  for(s=0;s<4;s++){
   SetTextColor(backDC,inks[kind][s]);
   BitBlt(backDC,0,s*8,GLYPHS*8,8,src,0,s*8,SRCCOPY);}
  SelectObject(src,oldMono);DeleteDC(src);DeleteObject(mono);
  ok=colors!=2||GetPixel(backDC,2,24)==RGB(255,255,255);
  if(ok)break;
 }
 return 1;}

static int ownsScreen(void){HWND w;RECT r;if(GetActiveWindow()!=saver)return 0;
 if(saverMode&&GetCapture()!=saver)return 0;
 if(fast&&(*((unsigned char FAR *)0x00400049L)!=bios||*((unsigned char FAR *)0x00400062L)!=0))return 0;
 for(w=GetWindow(saver,GW_HWNDPREV);w;w=GetWindow(w,GW_HWNDPREV))if(IsWindowVisible(w)&&!IsIconic(w)){GetWindowRect(w,&r);if(r.right>0&&r.bottom>0&&r.left<screenW&&r.top<screenH)return 0;}
 return 1;}
static int disrupted(void){int r,c,n,y,j,seen=0;unsigned bits,off;unsigned char *p;
 if(!fast)return 0;
 for(r=0;r<ROWS;r++)for(c=0;c<columns;c++){n=r*columns+c;if(!level[n])continue;
  for(y=0;y<8;y++){bits=font[glyph[n]][y];if(kind!=0&&level[n]==1)bits&=(y&1)?0xAA:0x55;if(kind==3&&level[n]==2)bits&=(y&1)?0xFF:0xDD;
   p=packed[level[n]][bits];off=offsets[r*8+y]+c*bytesPerCell;for(j=0;j<bytesPerCell;j++)if(vram[off+j]!=p[j])return 1;}
  if(++seen==16)return 0;
 }return 0;}
static void render(int full){DWORD t=GetTickCount();int n;
 if(!running||!ownsScreen())return;
 if(full&&fast)for(n=0;n<columns*ROWS;n++)setStale(n);
 drawTick();
 t=GetTickCount()-t;drawMs+=t;if(t>maxDraw)maxDraw=t;}

static void repaint(RECT *r){int row,c;
 if(!running)return;
 if(fast){render(1);return;}
 if(r->top>=wipeTop)return;
 for(row=r->top/8;row<ROWS;row++)for(c=0;c<columns;c++)setStale(row*columns+c);
 wipeTop=r->top;}

static void restore(void){DWORD t;if(!screenDC)return;t=GetTickCount();
 /* Self-copy forces the known driver's canonical shadow back to VRAM.
    Never restore a stale saved bitmap over another application's output. */
 if(fast&&*((unsigned char FAR *)0x00400049L)==bios&&*((unsigned char FAR *)0x00400062L)==0)BitBlt(screenDC,0,0,1,1,screenDC,0,0,SRCCOPY);
 restoreMs=GetTickCount()-t;}
static void stop(HWND w,char *reason){char b[280];int focusBack=saverMode&&returnFocus&&GetActiveWindow()==w;DWORD elapsed=firstTick?GetTickCount()-firstTick:0UL;if(closing)return;closing=1;running=0;draining=0;lstrcpy(why,reason);KillTimer(w,1);if(saverMode&&GetCapture()==w)ReleaseCapture();restore();
 if(hidden){SetCursor(previousCursor);ShowCursor(TRUE);hidden=0;}if(testing){wsprintf(b,"END reason=%s fast=%d width=%d colors=%d bios=%d ticks=%lu cells=%lu elapsed_ms=%lu draw_ms=%lu max_draw_ms=%lu startup_ms=%lu restore_ms=%lu free_warm=%lu free_end=%lu\r\n",(LPSTR)why,fast,screenW,colors,(int)bios,ticks,totalCells,elapsed,drawMs,maxDraw,startup,restoreMs,freeWarm,GetFreeSpace(0));logtext(b);}
 DestroyWindow(w);
 if(focusBack&&IsWindow(previousActive)&&IsWindowVisible(previousActive)&&IsWindowEnabled(previousActive)){
  SetActiveWindow(previousActive);
  if(IsWindow(previousFocus)&&IsWindowEnabled(previousFocus)&&(previousFocus==previousActive||IsChild(previousActive,previousFocus)))SetFocus(previousFocus);
 }
}
/* /S owns only its own input queue. No global hook or password lock. */
static void beginWake(HWND w,char *reason){
 if(!saverMode){stop(w,reason);return;}
 if(closing)return;
 if(!draining){lstrcpy(wakeReason,reason);draining=1;running=0;returnFocus=1;if(testing)logtext("DRAIN begin\r\n");}
 lastInput=GetTickCount();
}
static int keysHeld(void){int i;for(i=3;i<256;i++)if(i!=VK_MBUTTON&&downKeys[i]){if(GetAsyncKeyState(i)&0x8000)return 1;downKeys[i]=0;}return 0;}
static void noteMouse(UINT m,WPARAM wp){
 mouseHeld=wp&(MK_LBUTTON|MK_RBUTTON|MK_MBUTTON);
 if(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK)mouseHeld|=MK_LBUTTON;
 if(m==WM_RBUTTONDOWN||m==WM_RBUTTONDBLCLK)mouseHeld|=MK_RBUTTON;
 if(m==WM_MBUTTONDOWN||m==WM_MBUTTONDBLCLK)mouseHeld|=MK_MBUTTON;
 if(m==WM_LBUTTONUP)mouseHeld&=~MK_LBUTTON;
 if(m==WM_RBUTTONUP)mouseHeld&=~MK_RBUTTON;
 if(m==WM_MBUTTONUP)mouseHeld&=~MK_MBUTTON;
}
static int saverInput(HWND w,UINT m,WPARAM wp,LPARAM lp){int dx,dy,old;
 if(!saverMode)return 0;
 if(m>=WM_KEYFIRST&&m<=WM_KEYLAST){
  if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN){if(wp<256)downKeys[wp]=1;beginWake(w,"keyboard");}
  else if(m==WM_KEYUP||m==WM_SYSKEYUP){old=wp<256?initialKeys[wp]:0;if(wp<256){downKeys[wp]=0;initialKeys[wp]=0;}
   /* Ignore only the release of a key already down when /S started,
      and only during a 250 ms startup interval. New input always wakes. */
   if(!old||GetTickCount()-armStarted>=250UL||draining)beginWake(w,"key-release");
  }else beginWake(w,"keyboard-char");
  return 1;
 }
 if(m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST){
  if(m!=WM_MOUSEMOVE)mouseGesture=1;noteMouse(m,wp);dx=(int)LOWORD(lp)-origin.x;dy=(int)HIWORD(lp)-origin.y;
  if(m!=WM_MOUSEMOVE||dx||dy)beginWake(w,m==WM_MOUSEMOVE?"mouse-move":"mouse-button");
  return 1;
 }
 return 0;
}
static void drainTick(HWND w){MSG msg;DWORD quiet=mouseGesture?(DWORD)GetDoubleClickTime():110UL;if(quiet<110UL)quiet=110UL;
 if(GetActiveWindow()!=w||GetCapture()!=w){returnFocus=0;stop(w,"drain-ownership-lost");return;}
 if(keysHeld()||mouseHeld){lastInput=GetTickCount();return;}
 /* Hardware input wins over this low-priority timer. Remove any remaining
    own-window input without generating WM_CHAR or forwarding it elsewhere. */
 while(PeekMessage(&msg,w,WM_KEYFIRST,WM_KEYLAST,PM_REMOVE))saverInput(w,msg.message,msg.wParam,msg.lParam);
 while(PeekMessage(&msg,w,WM_MOUSEFIRST,WM_MOUSELAST,PM_REMOVE))saverInput(w,msg.message,msg.wParam,msg.lParam);
 if(keysHeld()||mouseHeld||GetTickCount()-lastInput<quiet)return;
 if(testing)logtext("DRAIN released\r\n");stop(w,wakeReason);
}
static int initDraw(HWND w){int y,s,b;screenDC=GetDC(w);if(!screenDC)return 0;bytesPerCell=kind==0?4:kind==3?1:2;
 if(fast){for(y=0;y<200;y++)offsets[y]=rowOffset(y,banks);for(s=0;s<4;s++)for(b=0;b<256;b++)packedRow(packed[s][b],b,s,kind,-1);/* no fade here; applied at cell row */
  /* packedRow's dither path is bypassed by building equivalent solid levels. */
  for(s=1;s<3;s++)if(kind!=0)for(b=0;b<256;b++){
   if(kind==1){int x,j;unsigned v;for(x=0;x<2;x++){v=0;for(j=0;j<4;j++)v=(v<<2)|((b&(128>>(x*4+j)))?1:0);packed[s][b][x]=(unsigned char)v;}}
   else if(kind==2){packed[s][b][0]=0;packed[s][b][1]=(unsigned char)b;}
   else packed[s][b][0]=(unsigned char)b;
  }
 }
 else if(!buildAtlas())return 0;
 return 1;}
LONG FAR PASCAL WndProc(HWND w,UINT m,WPARAM wp,LPARAM lp){PAINTSTRUCT ps;int dx,dy,repair;
 if(saverInput(w,m,wp,lp))return 0;
 switch(m){
 case WM_CREATE:return 0;
 case WM_ACTIVATE:if(wp==WA_INACTIVE&&(running||draining)){returnFocus=0;stop(w,"deactivated");}else if(wp!=WA_INACTIVE)activated=1;return 0;
 case WM_ACTIVATEAPP:if(!wp&&(running||draining)){returnFocus=0;stop(w,"task-switch");}return 0;
 case WM_CANCELMODE:if(running||draining){returnFocus=0;stop(w,"cancel-mode");}return 0;
 case WM_ERASEBKGND:return 1;
 case WM_SETCURSOR:SetCursor(NULL);return 1;
 case WM_PAINT:BeginPaint(w,&ps);EndPaint(w,&ps);if(running)repaint(&ps.rcPaint);return 0;
 case WM_TIMER:
  if(wp!=1)return 0;
  if(draining){drainTick(w);return 0;}
  if(!running)return 0;
  if(!ownsScreen()){stop(w,"ownership-lost");return 0;}
  if(!firstTick){firstTick=GetTickCount();freeWarm=GetFreeSpace(0);}
  repair=!ticks||disrupted();stepRain();render(repair);
  if(qaMode&&recovering){logtext(disrupted()?"QA repair=FAIL\r\n":"QA repair=PASS\r\n");recovering=0;stop(w,"repaint-recovery");return 0;}
  if(qaMode&&++testFrames==4){PostMessage(qa,WM_USER+2,0,0);return 0;}
  if(capture&&ticks==40)dump("MATRIX.RAW");
  if(testing&&!qaMode&&ticks==60){stop(w,"benchmark");return 0;}return 0;
 case WM_KEYDOWN:case WM_SYSKEYDOWN:case WM_CHAR:if(running){stop(w,"keyboard");return 0;}break;
 case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:if(running){stop(w,"mouse-button");return 0;}break;
 case WM_MOUSEMOVE:if(running){dx=(int)LOWORD(lp)-origin.x;dy=(int)HIWORD(lp)-origin.y;if(dx>2||dx<-2||dy>2||dy<-2)stop(w,"mouse-move");}return 0;
 case WM_QUERYENDSESSION:returnFocus=0;stop(w,"shutdown");return 1;
 case WM_ENDSESSION:if(wp||saverMode){returnFocus=0;stop(w,wp?"shutdown":"shutdown-cancelled");}return 0;
 case WM_CLOSE:returnFocus=0;stop(w,"close");return 0;
 case WM_DESTROY:
  running=draining=0;KillTimer(w,1);if(saverMode&&GetCapture()==w)ReleaseCapture();if(hidden){SetCursor(previousCursor);ShowCursor(TRUE);hidden=0;}if(backDC){if(bitmap){SelectObject(backDC,oldBitmap);DeleteObject(bitmap);}DeleteDC(backDC);}backDC=NULL;bitmap=NULL;
  if(screenDC)ReleaseDC(w,screenDC);screenDC=NULL;saver=NULL;
  if(qaMode)PostMessage(qa,WM_USER+3,0,0);else PostQuitMessage(0);return 0;
 }return DefWindowProc(w,m,wp,lp);}
static int startSaver(void){char b[220];int n;
 if(saverMode&&(GetCapture()||GetSysModalWindow()))return 0;
 previousActive=GetActiveWindow();previousFocus=GetFocus();draining=returnFocus=mouseHeld=mouseGesture=0;
 if(saverMode){GetKeyboardState(initialKeys);for(n=0;n<256;n++){initialKeys[n]&=0x80;downKeys[n]=(BYTE)(initialKeys[n]?1:0);}
  if(initialKeys[VK_LBUTTON])mouseHeld|=MK_LBUTTON;if(initialKeys[VK_RBUTTON])mouseHeld|=MK_RBUTTON;if(initialKeys[VK_MBUTTON])mouseHeld|=MK_MBUTTON;
  GetCursorPos(&origin);armStarted=GetTickCount();
 }
 previousCursor=SetCursor(NULL);SetCursor(previousCursor);running=hidden=closing=0;activated=0;firstTick=drawMs=maxDraw=restoreMs=totalCells=0;testFrames=0;started=GetTickCount();
 resetRain(screenW/8);
 saver=CreateWindow(saverMode?"TandyMatrixSaver":"TandyMatrix","Matrix",WS_POPUP,0,0,screenW,screenH,NULL,NULL,instance,NULL);if(!saver)return 0;
 if(saverMode&&(GetCapture()||GetSysModalWindow()||GetActiveWindow()!=previousActive)){stop(saver,"startup-owner-changed");return 0;}
 ShowWindow(saver,SW_SHOW);SetActiveWindow(saver);if(saverMode){if(GetCapture()||GetSysModalWindow()||GetActiveWindow()!=saver){stop(saver,"startup-owner-changed");return 0;}SetFocus(saver);SetCapture(saver);if(GetCapture()!=saver||GetActiveWindow()!=saver){stop(saver,"activation-failed");return 0;}}UpdateWindow(saver);if(!saverMode)GetCursorPos(&origin);ScreenToClient(saver,&origin);
 if(!initDraw(saver)){stop(saver,"allocation-failed");return 0;}
 ShowCursor(FALSE);hidden=1;SetCursor(NULL);if(!draining){running=1;render(1);}startup=GetTickCount()-started;
 if(!SetTimer(saver,1,TICK_MS,NULL)){stop(saver,"timer-failed");return 0;}
 if(testing){wsprintf(b,"START driver=%s fast=%d width=%d colors=%d bios=%d\r\n",(LPSTR)driver,fast,screenW,colors,(int)bios);logtext(b);}return 1;}
static unsigned compareScreen(int save){int y,x,n=0;HDC dc;COLORREF color;DWORD FAR *samples;unsigned off,bad=0;if(!snap)return 65535U;
 if(!fast){samples=(DWORD FAR *)snap;dc=GetDC(qa);if(!dc)return 65535U;for(y=0;y<200;y+=8)for(x=0;x<screenW;x+=8){color=GetPixel(dc,x,y);if(save)samples[n]=color;else if(samples[n]!=color)bad++;n++;}ReleaseDC(qa,dc);return bad;}
 for(y=0;y<200;y++){off=rowOffset(y,banks);for(x=0;x<(banks==4?160:80);x++)if(save)snap[off+x]=vram[off+x];else if(snap[off+x]!=vram[off+x])bad++;}return bad;}
LONG FAR PASCAL QaProc(HWND w,UINT m,WPARAM wp,LPARAM lp){HDC dc;PAINTSTRUCT ps;RECT r;char b[160];unsigned bad;
 switch(m){
 case WM_ERASEBKGND:return 1;
 case WM_SETCURSOR:SetCursor(NULL);return 1;
 case WM_PAINT:dc=BeginPaint(w,&ps);GetClientRect(w,&r);FillRect(dc,&r,GetStockObject(WHITE_BRUSH));SetBkMode(dc,TRANSPARENT);TextOut(dc,4,4,"DESKTOP RESTORED",16);MoveTo(dc,0,80);LineTo(dc,screenW,160);EndPaint(w,&ps);return 0;
 case WM_USER+1:UpdateWindow(w);compareScreen(1);if(!startSaver()){logtext("QA start failed\r\n");DestroyWindow(w);}return 0;
 case WM_USER+2:
  if(testStep==0){SendMessage(saver,WM_KEYDOWN,VK_ESCAPE,0L);if(saverMode){SendMessage(saver,WM_CHAR,27,0L);SendMessage(saver,WM_KEYUP,VK_ESCAPE,0L);}}
  else if(testStep==1){SendMessage(saver,WM_LBUTTONDOWN,MK_LBUTTON,0L);if(saverMode)SendMessage(saver,WM_LBUTTONUP,0,0L);}
  else if(testStep==2)SendMessage(saver,WM_MOUSEMOVE,0,MAKELONG((origin.x+(saverMode?1:20))%screenW,(origin.y+(saverMode?0:20))%200));
  else if(testStep==3)SetActiveWindow(w);
  else if(testStep==4)SendMessage(saver,WM_CLOSE,0,0L);
  else if(testStep==5){SendMessage(saver,WM_SYSKEYDOWN,VK_MENU,0L);if(saverMode){SendMessage(saver,WM_SYSCHAR,'x',0L);SendMessage(saver,WM_SYSKEYUP,VK_MENU,0L);}}
  else if(testStep==6)SendMessage(saver,WM_CANCELMODE,0,0L);
  else if(testStep==7)SendMessage(saver,WM_QUERYENDSESSION,0,0L);
  else if(testStep==8)SendMessage(saver,WM_ACTIVATEAPP,0,0L);
  else if(testStep==9){recovering=1;dc=GetDC(NULL);BitBlt(dc,0,0,1,1,dc,0,0,SRCCOPY);ReleaseDC(NULL,dc);}
  else if(testStep==10){overlay=CreateWindow("STATIC","",WS_POPUP|SS_BLACKRECT,8,8,8,8,NULL,NULL,instance,NULL);ShowWindow(overlay,SW_SHOWNOACTIVATE);}
  else if(testStep==11){SendMessage(saver,WM_KEYDOWN,VK_RETURN,0L);SendMessage(saver,WM_ENDSESSION,FALSE,0L);}
  else if(testStep==12){qaDrainStage=0;SendMessage(saver,WM_LBUTTONDOWN,MK_LBUTTON,0L);SetTimer(w,3,440,NULL);}
  else if(testStep==13){SendMessage(saver,WM_MOUSEMOVE,0,MAKELONG(origin.x,origin.y));logtext(draining?"SYNTHETIC FAIL\r\n":"SYNTHETIC PASS\r\n");SendMessage(saver,WM_KEYUP,VK_F1,0L);}
  else if(testStep==14)SetCapture(w);
  return 0;
 case WM_TIMER:
  if(wp==3){KillTimer(w,3);logtext(IsWindow(saver)&&draining&&GetCapture()==saver?"HELD MOUSE PASS\r\n":"HELD MOUSE FAIL\r\n");
   if(!qaDrainStage++){SendMessage(saver,WM_LBUTTONUP,0,0L);SendMessage(saver,WM_LBUTTONDOWN,MK_LBUTTON,0L);SetTimer(w,3,440,NULL);}
   else SendMessage(saver,WM_LBUTTONUP,0,0L);
  }return 0;
 case WM_USER+3:if(saverMode&&testStep==14){logtext(GetCapture()==w?"CAPTURE THEFT PASS\r\n":"CAPTURE THEFT FAIL\r\n");if(GetCapture()==w)ReleaseCapture();}if(overlay){DestroyWindow(overlay);overlay=NULL;}UpdateWindow(w);bad=compareScreen(0);wsprintf(b,"QA step=%d changed_units=%u active_ok=%d raw=%d capture_released=%d\r\n",testStep,bad,GetActiveWindow()==w,fast,GetCapture()==NULL);logtext(b);
  if(++testStep<(saverMode?15:11))PostMessage(w,WM_USER+1,0,0L);else{dump("RESTORE.RAW");logtext("QA DONE\r\n");DestroyWindow(w);}return 0;
 case WM_DESTROY:if(snap)GlobalUnlock(snapshot);if(snapshot)GlobalFree(snapshot);ShowCursor(TRUE);PostQuitMessage(0);return 0;
 }return DefWindowProc(w,m,wp,lp);}
int PASCAL WinMain(HINSTANCE inst,HINSTANCE prev,LPSTR cmd,int show){WNDCLASS wc;MSG msg;int i,n;HFILE f;
 instance=inst;saverMode=cmd[0]=='/'&&(cmd[1]=='S'||cmd[1]=='s'||cmd[1]=='A'||cmd[1]=='a');
 if(saverMode&&(prev||FindWindow("TandyMatrix",NULL)||FindWindow("TandyMatrixSaver",NULL)))return 8;
 testing=cmd[0]=='/'&&(cmd[1]=='T'||cmd[1]=='t'||cmd[1]=='C'||cmd[1]=='c'||cmd[1]=='Q'||cmd[1]=='q');capture=cmd[0]=='/'&&(cmd[1]=='C'||cmd[1]=='c');qaMode=cmd[0]=='/'&&(cmd[1]=='Q'||cmd[1]=='q');forceGDI=cmd[0]=='/'&&(cmd[1]=='G'||cmd[1]=='g');if(cmd[0]=='/'&&(cmd[1]=='F'||cmd[1]=='f')){testing=1;forceGDI=1;}
 if(cmd[0]=='/'&&(cmd[1]=='A'||cmd[1]=='a')){testing=qaMode=1;}
 GetModuleFileName(inst,logpath,sizeof(logpath));n=lstrlen(logpath);for(i=n-1;i>=0&&logpath[i]!='\\'&&logpath[i]!=':';i--);logpath[i+1]=0;lstrcat(logpath,"MATRIX.LOG");
 if(testing){f=_lcreat(logpath,0);if(f!=HFILE_ERROR)_lclose(f);}
 fast=detect();if(forceGDI)fast=0;
 if(screenH!=200||screenW<160||screenW>640){MessageBox(NULL,"Needs a 160, 320 or 640 by 200 display.","Matrix",MB_OK);return 1;}
 if(qaMode&&!fast&&!saverMode){logtext("QA requires verified native fast path\r\n");return 2;}
 if(!prev){wc.style=0;wc.lpfnWndProc=WndProc;wc.cbClsExtra=wc.cbWndExtra=0;wc.hInstance=inst;wc.hIcon=LoadIcon(inst,"MATRIX");wc.hCursor=NULL;wc.hbrBackground=NULL;wc.lpszMenuName=NULL;wc.lpszClassName="TandyMatrix";if(!RegisterClass(&wc))return 3;
 wc.lpszClassName="TandyMatrixSaver";if(!RegisterClass(&wc))return 4;
 wc.lpfnWndProc=QaProc;wc.lpszClassName="MatrixQA";if(!RegisterClass(&wc))return 4;}
 if(qaMode){snapshot=GlobalAlloc(GMEM_MOVEABLE,32768UL);if(!snapshot)return 5;snap=(unsigned char FAR *)GlobalLock(snapshot);if(!snap){GlobalFree(snapshot);return 5;}ShowCursor(FALSE);qa=CreateWindow("MatrixQA","Matrix QA",WS_POPUP,0,0,screenW,screenH,NULL,NULL,inst,NULL);if(!qa){ShowCursor(TRUE);GlobalUnlock(snapshot);GlobalFree(snapshot);return 6;}ShowWindow(qa,SW_SHOW);UpdateWindow(qa);PostMessage(qa,WM_USER+1,0,0L);}
 else if(!startSaver())return 7;
 while(GetMessage(&msg,NULL,0,0)){if(!saverMode)TranslateMessage(&msg);DispatchMessage(&msg);}if(testing)logtext("QUIT clean\r\n");return msg.wParam;}
#endif
