#include "EHCMD.H"

static unsigned short wordle(const unsigned char *v)
{
    return (unsigned short)((unsigned short)v[0] | ((unsigned short)v[1]<<8));
}

int eh_solid_command(const EH_COPIED_CMD *c,unsigned char *ink)
{
    if(!c || !ink || c->style!=4U || c->brush_present || c->clip_present ||
       c->pen_extent!=EH_PEN_BYTES || c->mode_extent!=EH_MODE_BYTES)
        return 0;
    /* DDK realized pen: physical C3/flags +3, LS_SOLID word at +4.
     * DrawMode: full R2_COPYPEN word at +0 and OPAQUE word at +2. */
    if(wordle(c->pen+4)!=0U || wordle(c->mode)!=13U ||
       wordle(c->mode+2)!=2U)
        return 0;
    *ink=(unsigned char)(c->pen[3]&15U);
    return 1;
}
