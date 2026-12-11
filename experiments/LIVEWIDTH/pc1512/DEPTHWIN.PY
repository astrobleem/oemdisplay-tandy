"""Stage separate PC1512 preserved Windows 16-ink DDB, 640-native16/320-projected4.
Consumes a disposable 640x200x4 BUILD88 tree; existing monochrome, four-ink
and fixed 16-colour installations are not touched. Requires the included XPORT stage.
"""
from pathlib import Path
from importlib.machinery import SourceFileLoader as L
import shutil
D=Path(__file__).resolve().parent
def stage(renderer,low4,base16,adapter,start=640):
    xp=L('p15x',str(D/'XPORT.PY')).load_module()
    b=L('p15base16',str(adapter)).load_module()
    xp.stage(renderer,low4,adapter,start)
    for f in b.MODECOL_FILES:shutil.copyfile(base16/f,renderer/f)
    p=renderer/'EGA/TSOFT.ASM';cur=renderer/'EGA/TCURSOR.ASM';s=p.read_text('latin1')
    s=b.restore_sixteen(s,(base16/'EGA/TSOFT.ASM').read_text('latin1')).replace('\r\n','\n')
    s=xp.once(s,'dw -1,20,0,0,4,size BITMAP','dw -1,80,0,0,16,size BITMAP')
    a=s.index(' add si,bx\n add di,bx\n cld\n cmp bp,640',s.index('p15_xspan proc near'))
    z=s.index('p15x_done:\n',a)
    s=s[:a]+''' cld
 cmp bp,640
 je p15x_hi
 call p15_project4
 jmp short p15x_done
p15x_hi:
 add si,bx
 add di,bx
 mov bx,cx
 p15_row                        ; original four-plane PC1512, R/G/B/I order
 clc
'''+s[z:]
    s=xp.once(s,'p15_xspan endp','p15_xspan endp\n'+(D/'PROJECT.INC').read_text('ascii'))
    # Depth never changes in GDI: only the number of physical display inks.
    s=xp.once(s,' mov ax,5034h',' mov ax,5043h')
    s=xp.once(s,'px_not_id:\n','''px_not_id:
 cmp ax,20
 jne px_not_logical
 mov ax,16
 jmp px_end
px_not_logical:
 cmp ax,22
 jne px_not_depth
 cmp enabled_flag,0
 je px_depth_refuse
 mov ax,16
 cmp px_width,640
 je px_end
 mov ax,4
 jmp px_end
px_depth_refuse:
 xor ax,ax
 jmp px_end
px_not_depth:
'''.replace(' je px_end',' jne px_depth_lo\n jmp px_end\npx_depth_lo:'))
    c=cur.read_text('latin1')
    c=xp.once(c,'    mov di,ax\n    push di\n    test tc_and[si],bl','    mov di,ax\n    test tc_and[si],bl')
    a=c.index('tcd_xor_done:\n');z=c.index('    inc tc_work_x',a)
    c=c[:a]+'tcd_xor_done:\n'+c[z:]
    xp.save(p,s);xp.save(cur,c)
def panel(src):
    s=src
    if s.count('0x5034')!=2:raise ValueError('wrong panel')
    s=s.replace('0x5034','0x5043')
    s=s.replace('probe(19)==0x5043 && probe(18)==expected','probe(19)==0x5043 && probe(20)==16 && probe(18)==expected && probe(22)==(expected==640?16:4)')
    s=s.replace('probe(19)!=0x5043 || !probe(18)','probe(19)!=0x5043 || probe(20)!=16 || !probe(18)')
    s=s.replace('"Now: 640 x 200"','"640x200: 16 inks"').replace('"Now: 320 x 200"','"320x200: 4 inks"')
    return s

def witness(base_with_adapter):
    """Adapt the existing native-four-ink application witness; retain its UI checks."""
    a=base_with_adapter.index('/* Private in-guest witness.')
    z=base_with_adapter.index('static int widths',a)
    s=base_with_adapter[:a]+(D/'DWIT.C').read_text()+'\n'+base_with_adapter[z:]
    def exact(a,b):
        nonlocal s
        if s.count(a)!=1:raise ValueError('wrong witness: '+a)
        s=s.replace(a,b)
    exact('demand=home;advance(1);break;',
          'if(!prepareDDB(home)){print("Held DDB setup failed\\r\\n");done(0);break;}\n        demand=home;advance(1);break;')
    exact('PC1512 four physical inks and clipped cursor inversion restored',
          'Held sixteen-ink DDB, physical scanout and reversible cursor passed')
    exact('PC1512 aperture/palette/cursor failed','PC1512 held DDB/physical scanout/cursor failed')
    return s

if __name__=='__main__':
    import argparse
    par=argparse.ArgumentParser(description=__doc__)
    sub=par.add_subparsers(dest='command',required=True)
    q=sub.add_parser('driver')
    for key in ('renderer','low4','base16','adapter'):q.add_argument(key,type=Path)
    q.add_argument('--start',type=int,choices=(320,640),default=640)
    for key in ('panel','witness'):
        q=sub.add_parser(key);q.add_argument('input',type=Path);q.add_argument('output',type=Path)
    opt=par.parse_args()
    if opt.command=='driver':stage(opt.renderer,opt.low4,opt.base16,opt.adapter,opt.start)
    else:
        trans=panel if opt.command=='panel' else witness
        opt.output.write_bytes(trans(opt.input.read_text('latin1')).replace('\n','\r\n').encode('latin1'))
