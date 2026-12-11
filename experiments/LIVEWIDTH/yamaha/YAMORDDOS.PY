"""Owned DOS prerequisite only: V6355D B800 true 160/16 <-> 320/4 raster."""
from pathlib import Path
import argparse
import importlib.machinery
from PIL import Image
R=Path(__file__).resolve().parent
SRC=R
def main():
 p=argparse.ArgumentParser(description=__doc__)
 for n in ("tools","dosbox","lease","out","emu","roms","seed","mtools"):
  p.add_argument("--"+n,type=lambda s:Path(s).resolve(),required=True)
 a=p.parse_args(); a.out.mkdir()
 env=a.out/"source";env.mkdir()
 module=importlib.machinery.SourceFileLoader("native",str(SRC/"YAMRUN.PY")).load_module()
 s=(SRC/"YAMPAN.ASM").read_text()
 def one(it,old,new):
  assert it.count(old)==1,old
  return it.replace(old,new)
 s=one(s,"    mov old_mode,al\n    call make_canvas",'''    mov old_mode,al
    mov ax,40h
    mov es,ax
    cmp word ptr es:[63h],03d4h
    require je,reject
    call make_canvas''')
 s=one(s,"    mov top_y,200\n    mov left_groups,20\n    call show_view",'''    call native4
    call show_320''')
 s=one(s,"    mov top_y,0\n    mov left_groups,0\n    call show_view",'''    call video_enter
    call show_view''')
 s=one(s,"video_enter proc near",'''native4 proc near
    pushf
    cli
    push ax
    push dx
    mov dx,03d8h
    mov al,0ah
    out dx,al
    inc dx
    mov al,30h
    out dx,al
    pop dx
    pop ax
    popf
    ret
native4 endp

low_byte macro
    xor dl,dl
    rept 4
        ynibble
        and al,3
        shl dl,1
        shl dl,1
        or dl,al
    endm
    mov al,dl
    stosb
endm

show_320 proc near
    push ds
    mov ax,cs:canvas_seg
    mov ds,ax
    mov ax,native_page
    mov es,ax
    mov word ptr cs:py,0
    cld
p4_row:
    mov ax,cs:py
    mov bx,160
    mul bx
    mov si,ax
    mov ax,cs:py
    mov di,ax
    and di,1
    mov cl,13
    shl di,cl
    shr ax,1
    mov bx,80
    mul bx
    add di,ax
    mov cx,40
p4_group:
    mov ah,[si]
    mov bl,[si+40]
    mov bh,[si+80]
    mov dh,[si+120]
    low_byte
    low_byte
    inc si
    dec cx
    jz p4_next
    jmp p4_group
p4_next:
    inc word ptr cs:py
    cmp word ptr cs:py,200
    jae p4_done
    jmp p4_row
p4_done:
    pop ds
    ret
show_320 endp

video_enter proc near''')
 module.dos(env/"YAMPAN.ASM",s)
 (env/"YAMAHA.CFG").write_bytes((SRC/"YAMAHA.CFG").read_bytes())
 module.HERE=env
 old=module.verify_raw
 def verify_raw(data,left,top):
  if left==0 and top==0:return old(data,left,top)
  pixels=[]
  assert len(data)==16384
  for y,off in enumerate(module.offsets()):
   for x in range(320):
    got=(data[off+x//4]>>(6-2*(x&3)))&3
    assert got==module.oracle(x,y)&3,(x,y,got,module.oracle(x,y)&3)
    pixels.append(got)
  assert set(pixels)=={0,1,2,3}
  return pixels
 def verify_screen(path,indices):
  screen=Image.open(path).convert("RGB")
  inks=[module.PALETTE[i] for i in (0,11,13,15)]
  ref=Image.new("RGB",(320,200));ref.putdata([inks[n] for n in indices])
  for sy in (1,2):
   mirror=ref.resize((640,200*sy),Image.Resampling.NEAREST)
   canonical=mirror.tobytes()
   mx=screen.width-640;my=screen.height-200*sy
   if not (0<=mx<=16 and 0<=my<=16):continue
   for y in range(my+1):
    for x in range(mx+1):
     if screen.crop((x,y,x+640,y+200*sy)).tobytes()==canonical:
      print("Verified true hardware-mode 320x200x4 screen at",path.name,"and exact 64,000 color-index footprint from same backing.")
      return x,y,sy
  raise AssertionError((screen.size,screen.getpixel((10,10)),inks))
 module.verify_raw=verify_raw;module.verify_screen=verify_screen
 # Do not reuse the existing generic runner's 160-only final status line.
 runner=(SRC/"YAMRUN.PY").read_text().split("def native(",1)[1].split("\ndef main(",1)[0]
 open_sep='    print(f"Yamaha B800: 64,000 decoded crop pixels'
 runner=runner[:runner.index(open_sep)]+'    print("Yamaha B800 native 160/16→320/4→160/16; original planar backing and all aperture padding matched; DOS mode 3 restored.")\n'
 exec("def native("+runner,module.__dict__)
 module.native(a,a.out/"vm",module.build(a,a.out/"build"))
if __name__=="__main__":main()
