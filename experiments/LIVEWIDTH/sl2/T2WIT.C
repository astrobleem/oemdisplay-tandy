/* Private in-guest witness. Include in the application witness, not the driver.
 * Check GDI all the way to the actual B800 aperture, then call the cursor DDI
 * with an XOR shape and verify its exact save/draw/move/restore at the edge. */
typedef int (FAR PASCAL *SETBITS)(void FAR *);
typedef void (FAR PASCAL *MOVEBITS)(WORD,WORD);
typedef WORD (FAR PASCAL *PXSTATE)(WORD);
static struct {WORD hotx,hoty,w,h,stride,color; BYTE mask[2];} pxshape={0,0,4,1,1,0,{0xff,0xf0}};
static DWORD pxrgb[16]={0,0x000080L,0x008000L,0x008080L,
 0x800000L,0x800080L,0x808000L,0x808080L,0x404040L,0x0000ffL,
 0x00ff00L,0x00ffffL,0xff0000L,0xff00ffL,0xffff00L,0xffffffL};
static unsigned char pxink[16]={0,4,2,6,1,5,3,7,8,12,10,14,9,13,11,15};
static int pxphys(int width,int x,int y)
{
    volatile unsigned char FAR *v=(volatile unsigned char FAR *)(width==640?0xa0000000L:0xb8000000L);
    unsigned off,bits;
    if(width==640)off=(unsigned)y*320u;
    else if(width==320)off=((unsigned)y&3u)*8192u+((unsigned)y/4u)*160u;
    else if(width==160)off=((unsigned)y&1u)*8192u+((unsigned)y/2u)*80u;
    else return -1;
    bits=v[off+(unsigned)x/2];return (x&1)?(bits&15):(bits>>4);
}
static int adapterWitness(int width)
{
    HMODULE m=GetModuleHandle("DISPLAY");
    SETBITS set=(SETBITS)GetProcAddress(m,MAKEINTRESOURCE(102));
    MOVEBITS move=(MOVEBITS)GetProcAddress(m,MAKEINTRESOURCE(103));
    PXSTATE st=(PXSTATE)GetProcAddress(m,MAKEINTRESOURCE(510));
    HDC d;DWORD prior[16];int i,n=0,pass=1,x=width-16,y=196,rc=0;
    if(!set || !move || !st || st(19)!=0x5632 || st(18)!=width)return 0;
    d=GetDC(0);if(!d)return 0;
    if(st(20)!=7 || st(21)!=0x0100 || GetDeviceCaps(d,NUMCOLORS)!=16)pass=0;
    set(NULL);move(x,y);
    for(i=0;i<16;i++){
        prior[i]=GetPixel(d,x+i,y);
        if(prior[i]==0xffffffffUL)break;
        n++;
        if(SetPixel(d,x+i,y,pxrgb[i])!=pxrgb[i] ||
           GetPixel(d,x+i,y)!=pxrgb[i] || pxphys(width,x+i,y)!=pxink[i]){pass=0;break;}
    }
    pass=pass && (n==16);
    if(pass){
        if(!set(&pxshape))pass=0;
        for(i=0;i<16;i++)if(pxphys(width,x+i,y)!=(i<4?(pxink[i]^15):pxink[i]))pass=0;
        move(width-1,y); /* one visible pixel; do not wrap over the bank edge */
        for(i=0;i<16;i++)if(pxphys(width,x+i,y)!=(i==15?(pxink[i]^15):pxink[i]))pass=0;
        set(NULL);
        for(i=0;i<16;i++)if(pxphys(width,x+i,y)!=pxink[i])pass=0;
    }
    for(i=0;i<n;i++)SetPixel(d,x+i,y,prior[i]);
    ReleaseDC(0,d);return pass;
}
