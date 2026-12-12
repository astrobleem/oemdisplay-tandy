#include "EHCMD.H"
#include <stdio.h>
int main(void)
{
    int stage=eh_role_probe();
    if(stage){fprintf(stderr,"EHCMD failed stage %d\n",stage);return 1;}
    puts("EHCMD PASS 524288 scalar words + 256 inks + 2 null controls");
    return 0;
}
