#define MATRIX_HOST
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "MATRIX.C"
/* Host checks for the budgeted scheduler: every tick stays inside TICK_US, the wipe
   reaches the bottom, the painted screen always matches the model, every column gets
   its turn, and indexes stay in range for 20, 40 and 80 columns in all three costs. */
static int pixel(unsigned char *p,int x,int k){if(k==0)return (p[x/2]>>((1-x%2)*4))&15;if(k==1)return(p[x/4]>>((3-x%4)*2))&3;if(k==2)return((p[0]>>(7-x))&1)|(((p[1]>>(7-x))&1)<<1);return(p[0]>>(7-x))&1;}
static void checkScreen(int cols){int n,r,c,count=0;
 for(r=0;r<ROWS;r++)for(c=0;c<cols;c++){
  n=r*cols+c;
  assert(glyph[n]<GLYPHS);assert(level[n]<=3);
  if(isStale(n))count++;
  else if(drawable(r)){
   assert(shown[n]==level[n]);
   if(level[n])assert(shownGlyph[n]==glyph[n]);}}
 assert(count==staleCount);}
static void runCase(int cols,int ncolors,int width,long limit){
 int t,c,stepped[MAXCOL],prevHead[MAXCOL],sawWord=0,maxBlits=0,wiped=0;
 long worst=0;
 colors=ncolors;screenW=width;screenH=200;fast=0;
 resetRain(cols);
 memset(shown,0,sizeof(shown));memset(shownGlyph,0,sizeof(shownGlyph));
 for(c=0;c<MAXCOL;c++)stepped[c]=0;
 for(t=0;t<limit;t++){
  for(c=0;c<cols;c++)prevHead[c]=head[c];
  stepRain();
  blitCount=0;wipeCount=0;
  drawTick();
  assert(tickUs<=TICK_US);
  if(tickUs>worst)worst=tickUs;
  if(blitCount>maxBlits)maxBlits=blitCount;
  assert(blitCount<=cellsPerTick);
  if(wipeTop>=screenH&&!wiped){wiped=t+1;}
  if(wordLeft>0)sawWord=1;
  for(c=0;c<cols;c++)if(head[c]!=prevHead[c])stepped[c]=1;
  if(t%7==0||t<400)checkScreen(cols);
 }
 checkScreen(cols);
 for(c=0;c<cols;c++)assert(stepped[c]);
 assert(sawWord);
 assert(wiped>0&&wiped<=400);
 printf("  %2d columns, %2d colors: cells per tick %d, worst tick %ld us (limit %ld), most cells %d, wipe done at tick %d\n",
  cols,ncolors,cellsPerTick,worst,TICK_US,maxBlits,wiped);
}
int main(void){int expected,k,s,y,b,x,banks,w,d;unsigned off;unsigned char row[4];
 runCase(20,16,160,150000L);runCase(40,16,320,150000L);runCase(80,16,640,150000L);
 runCase(20,4,160,150000L);runCase(40,4,320,150000L);runCase(80,4,640,150000L);
 runCase(20,2,160,150000L);runCase(40,2,320,150000L);runCase(80,2,640,150000L);
 puts("PASS: budgeted scheduler: no tick over TICK_US, wipe reaches the bottom, painted cells match the model, every column gets its turn, magic words appear.");
 for(k=0;k<4;k++)for(s=0;s<4;s++)for(y=0;y<8;y++)for(b=0;b<256;b++){memset(row,0,4);packedRow(row,b,s,k,y);for(x=0;x<8;x++){expected=s==0?0:k==0?(s==3?15:s==2?10:2):k==1?(s==3?3:1):k==2?(s==3?3:2):1;d=b;if(k!=0&&s==1)d&=(y&1)?0xAA:0x55;if(k==3&&s==2)d&=(y&1)?0xFF:0xDD;if(!(d&(128>>x)))expected=0;assert(pixel(row,x,k)==expected);}}
 for(w=160;w<=640;w*=2)for(banks=2;banks<=4;banks+=2){if((banks==4&&w==160)||(banks==2&&w!=160))continue;for(y=0;y<200;y++){off=rowOffset(y,banks);assert(off+(banks==4?160:80)<=(unsigned)(banks==4?32768:16384));assert(off%8192+(banks==4?160:80)<=8000);}}
 puts("PASS: packed pixels and visible row bounds.");
 puts("Matrix rendering host checks PASS");
 return 0;}
