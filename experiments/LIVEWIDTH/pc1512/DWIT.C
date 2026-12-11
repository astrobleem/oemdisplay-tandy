/* Native Win3 witness for the distinct preserve-16 project. Allocate and
 * select a real device-dependent bitmap BEFORE any changes; retain it for
 * all transitions and compare bitmap bytes and GDI colours at each one. */
typedef int (FAR PASCAL *SETBITS)(void FAR *);
typedef void (FAR PASCAL *MOVEBITS)(WORD,WORD);
typedef WORD (FAR PASCAL *PXSTATE)(WORD);
static struct {WORD hotx,hoty,w,h,stride,color; BYTE mask[2];} pxshape={0,0,4,1,1,0,{0xff,0xf0}};
static DWORD pxrgb[16]={0,0x000080L,0x008000L,0x008080L,0x800000L,0x800080L,0x808000L,0x808080L,0x404040L,0x0000ffL,0x00ff00L,0x00ffffL,0xff0000L,0xff00ffL,0xffff00L,0xffffffL};
static unsigned char highink[16]={0,4,2,6,1,5,3,7,8,12,10,14,9,13,11,15},lowink[16]={0,0,0,0,0,13,11,15,0,0,0,15,0,13,11,15},subink[4]={0,11,13,15};
static HDC pmem;
static HBITMAP pbitmap,pold;
static BYTE pbytes[32],testbytes[32];
static int validbytes;
static int invert(int width,int ink){return width==640?(ink^15):(ink==11?13:ink==13?11:ink^15);}
static int physical(int width,int x,int y){
 volatile BYTE FAR *v=(volatile BYTE FAR *)0xb8000000L;
 unsigned off=(y&1)*8192+(y/2)*80,i,b,c=0;
 if(width==320){b=v[off+x/4];return subink[(b>>(6-2*(x&3)))&3];}
 for(i=0;i<4;i++){
  _asm {mov dx,03deh}
  _asm {mov ax,i}
  _asm {out dx,al}
  if(v[off+x/8]&(0x80>>(x&7)))c|=(1<<i);
 }
 _asm {mov dx,03deh}
 _asm {xor al,al}
 _asm {out dx,al}
 return c;
}
static int prepareDDB(int width){
 HDC d=GetDC(0);int i;
 if(!d)return 0;
 pmem=CreateCompatibleDC(d);pbitmap=CreateCompatibleBitmap(d,16,2);
 pold=pmem&&pbitmap?(HBITMAP)SelectObject(pmem,pbitmap):0;
 ReleaseDC(0,d);if(!pold)return 0;
 for(i=0;i<16;i++)if(SetPixel(pmem,i,0,pxrgb[i])!=pxrgb[i] || SetPixel(pmem,i,1,pxrgb[15-i])!=pxrgb[15-i]){print("Could not paint DDB palette\r\n");return 0;}
 validbytes=(int)GetBitmapBits(pbitmap,32L,pbytes);
 if(validbytes!=16){wsprintf(row,"DDB distinct format bytes=%d\r\n",validbytes);print(row);return 0;}
 if(GetPrivateProfileInt("Witness","Damage",0,"C:\\APPCHK.INI"))SetPixel(pmem,0,0,pxrgb[1]);
 return 1;
}
static int adapterWitness(int width){
 HMODULE m=GetModuleHandle("DISPLAY");SETBITS set=(SETBITS)GetProcAddress(m,MAKEINTRESOURCE(102));MOVEBITS move=(MOVEBITS)GetProcAddress(m,MAKEINTRESOURCE(103));PXSTATE st=(PXSTATE)GetProcAddress(m,MAKEINTRESOURCE(510));
 HDC d;DWORD old[16];int i,c,good=1,x=width-16,y=196;unsigned char *ink=width==640?highink:lowink;
 if(!set||!move||!st||st(19)!=0x5043||st(18)!=width||st(20)!=16||st(22)!=(width==640?16:4))return 0;
 d=GetDC(0);if(!d)return 0;
 if(GetDeviceCaps(d,NUMCOLORS)!=16 || GetBitmapBits(pbitmap,32L,testbytes)!=validbytes)good=0;
 for(i=0;i<validbytes;i++)if(pbytes[i]!=testbytes[i])good=0;
 for(i=0;i<16;i++)if(GetPixel(pmem,i,0)!=pxrgb[i]||GetPixel(pmem,i,1)!=pxrgb[15-i])good=0;
 if(!good)print("Held DDB changed\r\n");
 set(NULL);move(x,y);
 for(i=0;i<16;i++)old[i]=GetPixel(d,x+i,y);
 if(!BitBlt(d,x,y,16,1,pmem,0,0,SRCCOPY)){print("DDB blit failed\r\n");good=0;}
 for(i=0;i<16;i++)if(GetPixel(d,x+i,y)!=pxrgb[i] || physical(width,x+i,y)!=ink[i]){
  wsprintf(row,"Ink %d actual=%d expected=%d RGB=%lx\r\n",i,physical(width,x+i,y),ink[i],GetPixel(d,x+i,y));print(row);good=0;break;
 }
 if(good){
  move(x+12,y);if(!set(&pxshape))good=0;
  for(i=0;i<16;i++){c=ink[i];if(i>=12)c=invert(width,c);if(physical(width,x+i,y)!=c)good=0;}
  move(width-1,y);
  for(i=0;i<16;i++)if(physical(width,x+i,y)!=(i==15?invert(width,ink[i]):ink[i]))good=0;
  set(NULL);
  for(i=0;i<16;i++)if(physical(width,x+i,y)!=ink[i])good=0;
  if(!good)print("Physical cursor differed\r\n");
 }
 for(i=0;i<16;i++)SetPixel(d,x+i,y,old[i]);
 ReleaseDC(0,d);return good;
}
