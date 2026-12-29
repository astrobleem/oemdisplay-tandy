#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "JOYCORE.H"
static unsigned checks;
#define CHECK(c) do {checks++;if(!(c)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c);exit(1);}}while(0)
static void burst(unsigned char *r,unsigned *t,unsigned b){unsigned i,a;for(i=0;i<512;i++){r[i]=(unsigned char)((~b&15)<<4);for(a=0;a<4;a++)if(i<t[a])r[i]|=(unsigned char)(1<<a);}}
int main(void){unsigned char r[512];unsigned t[4],a,i,b;JOY_SAMPLE s;JOY_CAL c;unsigned seed=12345;
 t[0]=0;t[1]=1;t[2]=511;t[3]=512;burst(r,t,0);joy_decode(r,512,&s);CHECK(s.axis[0]==0&&s.axis[1]==1&&s.axis[2]==511&&s.axis[3]==512);CHECK(s.early==1&&s.timed==6&&s.timeout==8&&s.buttons==0);
 for(b=0;b<16;b++){burst(r,t,b);joy_decode(r,512,&s);CHECK(s.buttons==b);}
 memset(r,255,sizeof(r));joy_decode(r,512,&s);CHECK(s.timeout==15&&s.timed==0&&s.early==0);CHECK(s.buttons==0);
 memset(r,0,sizeof(r));joy_decode(r,512,&s);CHECK(s.early==15&&s.timeout==0&&s.timed==0&&s.buttons==15);
 joy_decode(r,0,&s);CHECK(s.timeout==15);joy_decode(r,513,&s);CHECK(s.timeout==15);
 for(i=0;i<10000;i++){for(a=0;a<4;a++){seed=(seed*25173u+13849u)&65535u;t[a]=seed%514;}b=seed&15;burst(r,t,b);joy_decode(r,512,&s);for(a=0;a<4;a++){CHECK(s.axis[a]==(t[a]<512?t[a]:512));CHECK(!!(s.timeout&(1<<a))==(t[a]>=512));}CHECK(s.buttons==b);}
 joy_reset(&c);CHECK(c.seen==0&&c.centered==0);CHECK(joy_normal(&c,0,10)==-1);
 for(a=0;a<4;a++){t[a]=50;}burst(r,t,0);joy_decode(r,512,&s);joy_track(&c,&s);joy_center(&c,&s);CHECK(c.centered==15);CHECK(joy_normal(&c,0,50)==-1);
 for(a=0;a<4;a++){t[a]=10;}burst(r,t,0);joy_decode(r,512,&s);joy_track(&c,&s);
 for(a=0;a<4;a++){t[a]=90;}burst(r,t,0);joy_decode(r,512,&s);joy_track(&c,&s);
 for(a=0;a<4;a++){CHECK(joy_normal(&c,a,10)==0);CHECK(joy_normal(&c,a,30)==25);CHECK(joy_normal(&c,a,50)==50);CHECK(joy_normal(&c,a,70)==75);CHECK(joy_normal(&c,a,90)==100);CHECK(joy_normal(&c,a,511)==100);CHECK(joy_normal(&c,a,512)==-1);}
 CHECK(joy_normal(&c,4,50)==-1);memset(r,255,512);joy_decode(r,512,&s);joy_track(&c,&s);CHECK(c.low[0]==10&&c.high[0]==90);joy_center(&c,&s);CHECK(c.centered==0);CHECK(c.center[0]==0);
 /* First low is latched: a later noisy high does not extend the value. */
 memset(r,255,512);r[20]&=254;joy_decode(r,512,&s);CHECK(s.axis[0]==20&&s.timed==1&&s.timeout==14);
 {JOY_CAL k;JOY_TRAIL tr;JOY_SAMPLE q;int last,v;unsigned raw;
  /* joy_pos, uncalibrated: raw counts over the burst, timeout reads as the middle. */
  joy_reset(&k);CHECK(joy_pos(&k,0,0)==0);CHECK(joy_pos(&k,0,256)==50);CHECK(joy_pos(&k,0,511)==99);
  CHECK(joy_pos(&k,0,512)==50);CHECK(joy_pos(&k,0,2000)==50);
  last=-1;for(raw=0;raw<512;raw++){v=joy_pos(&k,2,raw);CHECK(v>=0&&v<=100);CHECK(v>=last);last=v;}
  /* joy_ready and joy_pos, calibrated: center 50 and range 10..90. */
  joy_reset(&k);for(a=0;a<4;a++){t[a]=50;}burst(r,t,0);joy_decode(r,512,&q);joy_track(&k,&q);joy_center(&k,&q);
  CHECK(joy_ready(&k)==0);
  for(a=0;a<4;a++){t[a]=10;}burst(r,t,0);joy_decode(r,512,&q);joy_track(&k,&q);
  for(a=0;a<4;a++){t[a]=90;}burst(r,t,0);joy_decode(r,512,&q);joy_track(&k,&q);
  CHECK(joy_ready(&k)==1);
  for(a=0;a<4;a++){CHECK(joy_pos(&k,a,10)==0);CHECK(joy_pos(&k,a,50)==50);CHECK(joy_pos(&k,a,90)==100);CHECK(joy_pos(&k,a,512)==50);CHECK(joy_pos(&k,a,10)==joy_normal(&k,a,10));}
  /* A center outside the measured range is not ready. */
  joy_reset(&k);for(a=0;a<4;a++){t[a]=95;}burst(r,t,0);joy_decode(r,512,&q);joy_track(&k,&q);joy_center(&k,&q);
  for(a=0;a<4;a++){t[a]=10;}burst(r,t,0);joy_decode(r,512,&q);joy_track(&k,&q);
  for(a=0;a<4;a++){t[a]=90;}burst(r,t,0);joy_decode(r,512,&q);joy_track(&k,&q);
  CHECK(joy_ready(&k)==0);
  joy_reset(&k);CHECK(joy_ready(&k)==0);
  /* joy_to_px and joy_span: 0 maps to 0, 100 to span-1, rounding to nearest, clamped. */
  CHECK(joy_to_px(0,92)==0);CHECK(joy_to_px(100,92)==91);CHECK(joy_to_px(100,10)==9);
  CHECK(joy_to_px(-5,10)==0);CHECK(joy_to_px(200,10)==9);CHECK(joy_to_px(50,11)==5);CHECK(joy_to_px(50,12)==6);
  last=-1;for(v=0;v<=100;v++){int px=joy_to_px(v,75);CHECK(px>=0&&px<=74);CHECK(px>=last);last=px;}
  CHECK(joy_span(0,92)==0);CHECK(joy_span(100,92)==92);CHECK(joy_span(10,92)==9);CHECK(joy_span(50,75)==38);
  /* joy_trail_add: the box grows only when a point lies outside it. */
  joy_trail_reset(&tr);CHECK(tr.any==0);
  CHECK(joy_trail_add(&tr,50,50)==1);CHECK(joy_trail_add(&tr,50,50)==0);CHECK(joy_trail_add(&tr,60,50)==1);
  CHECK(joy_trail_add(&tr,55,50)==0);CHECK(joy_trail_add(&tr,40,70)==1);
  CHECK(tr.left==40&&tr.right==60&&tr.top==50&&tr.bottom==70&&tr.any==1);
  joy_trail_reset(&tr);CHECK(tr.any==0);
 }
 printf("PASS %u checks: synthetic pulse/timeout/button/calibration, joy_pos, joy_ready, joy_to_px, joy_span, trail growth\n",checks);return 0;
}
