#include "EHCMD.H"
#include <string.h>

static void putword(unsigned char *v,unsigned short w)
{
    v[0]=(unsigned char)w;
    v[1]=(unsigned char)(w>>8);
}

static void seed(EH_COPIED_CMD *c)
{
    memset(c,0,sizeof *c);
    c->style=4;
    c->pen_extent=EH_PEN_BYTES;
    c->mode_extent=EH_MODE_BYTES;
    c->pen[3]=0xfd;
    putword(c->mode,13);
    putword(c->mode+2,2);
}

int eh_role_probe(void)
{
    unsigned long i;
    unsigned short v,expected;
    unsigned char ink;
    EH_COPIED_CMD c,prior;
    int k,found;
    for(k=0;k<8;k++){
        for(i=0;i<65536UL;i++){
            seed(&c);
            v=(unsigned short)i;
            expected=0;
            switch(k){
            case 0: c.style=v; expected=4; break;
            case 1: c.brush_present=v; break;
            case 2: c.clip_present=v; break;
            case 3: c.pen_extent=v; expected=EH_PEN_BYTES; break;
            case 4: c.mode_extent=v; expected=EH_MODE_BYTES; break;
            case 5: putword(c.mode,v); expected=13; break;
            case 6: putword(c.mode+2,v); expected=2; break;
            default: putword(c.pen+4,v); break;
            }
            ink=0x7e;
            memcpy(&prior,&c,sizeof c);
            found=eh_solid_command(&c,&ink);
            if(found!=(v==expected) || (unsigned int)ink!=(found?13U:126U) ||
               memcmp(&prior,&c,sizeof c))
                return k+1;
        }
    }
    for(i=0;i<256UL;i++){
        seed(&c);
        c.pen[3]=(unsigned char)i;
        if(!eh_solid_command(&c,&ink) || ink!=(unsigned char)(i&15UL))
            return 9;
    }
    seed(&c);
    ink=0x7e;
    if(eh_solid_command(0,&ink) || ink!=0x7e || eh_solid_command(&c,0))
        return 10;
    return 0;
}
