#ifndef CGKEY_H
#define CGKEY_H
#include "PANCMD.H"

#define CK_CTRL 1
#define CK_ALT 2
#define CK_SHIFT 4
#define CK_MODS (CK_CTRL|CK_ALT|CK_SHIFT)
#define CK_KEY(id) (1U<<((id)+2))
#define CK_DIRECTIONS 0x3f8U
typedef struct {unsigned previous; int neutral,armed;} CGKEY;

static void keyFence(CGKEY *g){g->previous=0;g->neutral=0;g->armed=0;}

/* Live sampled state only: a posted/queued Windows message does not provide
 * a hardware transition or a reliable time of actuation. Fail closed on an
 * unusable sample (wrong mode, focus or identity), require two all-keys-up
 * samples, then a new one-key edge with Ctrl+Alt already observed. A late
 * physical make first reaching the keyboard after rearm is indistinguishable
 * from a new press; this is not an IRQ timestamping protocol. */
static int keySample(CGKEY *g,int usable,unsigned mask){
    unsigned edge,prior=g->previous;
    int choice;
    if(!usable||(mask&~(CK_MODS|CK_DIRECTIONS))){keyFence(g);return 0;}
    g->previous=mask;
    if(!g->armed){
        if(mask)g->neutral=0;
        else if(++g->neutral==2)g->armed=1;
        return 0;
    }
    if((mask&CK_MODS)!=(CK_CTRL|CK_ALT)||(prior&CK_MODS)!=(CK_CTRL|CK_ALT))return 0;
    edge=(mask&~prior)&CK_DIRECTIONS;
    if(!edge||(edge&(edge-1)))return 0;
    for(choice=PK_HOME;choice<=PK_SETTINGS;++choice)if(edge==CK_KEY(choice))return choice;
    return 0;
}
#endif
