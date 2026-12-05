#ifndef TSDLG_H
#define TSDLG_H
/* Consistent native button padding, measured with the selected control font.
   Label arguments omit the mnemonic marker. */
typedef struct { HDC dc; HFONT old; int line, gap, button; } TSDLG;
static void tsdlgOpen(HWND w, TSDLG *m)
{
    TEXTMETRIC tm;
    m->line=8;m->gap=3;
    m->dc=GetDC(w);m->old=NULL;
    if(m->dc){
        m->old=(HFONT)SelectObject(m->dc,GetStockObject(SYSTEM_FIXED_FONT));
        if(GetTextMetrics(m->dc,&tm)){
            m->line=tm.tmHeight+tm.tmExternalLeading;
            if(tm.tmAveCharWidth/2>m->gap)m->gap=tm.tmAveCharWidth/2;
        }
    }
    m->button=m->line+6;
}
static int tsdlgButton(TSDLG *m, char *text)
{
    int n=lstrlen(text);
    return (m->dc?(int)LOWORD(GetTextExtent(m->dc,text,n)):n*8)+4*m->gap;
}
static void tsdlgClose(HWND w,TSDLG *m)
{
    if(m->dc){SelectObject(m->dc,m->old);ReleaseDC(w,m->dc);}
}
#endif
