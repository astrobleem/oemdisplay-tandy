"""Stage a PCjr-only, fail-closed variant of the real-mode live width trial."""
from pathlib import Path
import re

HERE = Path(__file__).resolve().parent

def once(src, old, new):
    if src.count(old) != 1:
        raise ValueError(f"PCjr staging expected exactly one {old[:70]!r}")
    return src.replace(old, new)

def put(path, s):
    path.write_bytes(s.replace("\n", "\r\n").encode("latin1"))

def driver(src):
    src = once(src, "old_mode db 3\n", "old_mode db 3\npublic jr_video\njr_video dw 0\n")
    src = once(src, 'boot_width_section db "Tandy Width",0',
               'boot_width_section db "PCjr Width",0')
    # Keep the stock trial's 160-pixel default; an explicit profile can
    # start at 320. Test /KEYQA expects a 160-pixel initial desktop.
    src = once(src, "enable_device:\n", """enable_device:
    cmp enabled_flag,0
    je jr_start_hardware
    mov ax,live_active
    cmp ax,live_width
    je jr_descriptor
    jmp jr_init_reject
jr_start_hardware:
    call far ptr jr_guard
    or ax,ax
    jnz jr_set_hardware
    jmp jr_init_reject
jr_set_hardware:
    mov ah,0fh
    int 10h
    mov old_mode,al
    mov ax,9
    cmp live_width,320
    je jr_bios_set
    dec ax
jr_bios_set:
    int 10h
    mov ax,live_width
    call far ptr jr_page
    or ax,ax
    jnz jr_valid_page
    mov al,old_mode
    xor ah,ah
    int 10h
    jmp jr_init_reject
jr_valid_page:
    mov jr_video,ax
jr_descriptor:
    cld
""")
    start = src.index("    mov ah,0fh\n    int 10h\n    mov old_mode,al\n", src.index("jr_descriptor:"))
    end = src.index("    mov ax,seg shadow_bits\n", start)
    src = src[:start] + src[end:]
    src = once(src, "    mov ax,1\nenable_done:", "    mov ax,1\n    jmp short enable_done\njr_init_reject:\n    xor ax,ax\nenable_done:")
    src = once(src, "    inc live_disables\n    mov enabled_flag,0",
               """    inc live_disables
    cmp enabled_flag,0
    je disable_done
    mov enabled_flag,0
    mov jr_video,0""")
    src = once(src, "cProc LayoutProbe,", (HERE / "JRLIVE.INC").read_text() + "\ncProc LayoutProbe,")
    src = once(src, "    cmp ax,10\n    jb lp_width", """    cmp ax,18
    je lp_page
    cmp ax,19
    je lp_id
    cmp ax,20
    je lp_guard
    cmp ax,10
    jb lp_width""")
    src = once(src, "lp_set: mov live_width,ax\nlp_done:", """lp_set: mov live_width,ax
    jmp short lp_done
lp_id: mov ax,4a52h
    jmp short lp_done
lp_guard:
    call far ptr jr_guard
    jmp short lp_done
lp_page:
    xor ax,ax
    cmp enabled_flag,0
    je lp_done
    mov ax,live_active
    call far ptr jr_page
    cmp ax,jr_video
    je lp_done
    xor ax,ax
lp_done:""")
    return aperture(src)

def aperture(src):
    src, n = re.subn(r"    mov ax,0[bB]800h\n    mov es,ax\n",
                     "    mov ax,seg jr_video\n    mov es,ax\n    mov es,es:jr_video\n", src)
    if n != 2 or re.search("0b800h", src, re.I):
        raise ValueError("Unexpected PCjr VRAM sites")
    return src

def panel(src):
    src = once(src, "    unsigned char FAR *v=(unsigned char FAR *)0xb8000000L;",
        """    unsigned seg=probe(18);
    unsigned char FAR *v=(unsigned char FAR *)((DWORD)seg<<16);
    if(!seg)return 0;""")
    # Preserve the stricter stock USER/GDI signature checks, and check
    # hardware first. The Tandy build and its non-key diagnostic paths are
    # not altered; the PCjr binary accepts only the checked switch path.
    src = once(src, "    WORD userData=0;", """    WORD userData=0;
    ok=ok && (probe(19)==0x4a52) && probe(20) &&
       (probe(18)==(expected==160?0x1c00:0x1800));""")
    src = once(src, "    enableOEM();\n    logLine", """    enableOEM();
    if(probe(18)!=(width==160?0x1c00:0x1800)){
        logLine("PCJR MODE REFUSED; attempting original width\\r\\n");
        probe(old);
        disableOEM();
        enableOEM();
        if(probe(18)!=(old==160?0x1c00:0x1800)){
            logLine("PCJR RESTORE FAILED; no layout write\\r\\n");
            PostQuitMessage(1);
        }
        busy=0;
        return 0;
    }
    logLine""")
    src = once(src, "    if(!probe || !query || !enableOEM || !disableOEM ||",
        "    if(!keyMode || !probe || !query || !enableOEM || !disableOEM ||\n"
        "       probe(19)!=0x4a52 || !probe(20) || !probe(18) ||")
    # All accepted PCjr launches use the normal strict panel. Legacy
    # development modes of the Tandy binary remain unchanged.
    i = src.index("    if(prev ||")
    j = src.index("    appInst=ins;", i)
    src = src[:i] + """    if(prev || (*cmd && lstrcmpi(cmd,"/KEYQA") &&
        lstrcmpi(cmd,"/PANEL") && lstrcmpi(cmd,"/KEEP")))return 0;
    keepWidth=!lstrcmpi(cmd,"/KEEP");
    keyQA=!lstrcmpi(cmd,"/KEYQA");
    standalone=keyMode=1;
""" + src[j:]
    src = once(src, '    if(!standalone)ExitWindows(0,0);',
                 '    if(!standalone || keyQA)ExitWindows(0,0);')
    src = once(src, "    if(standalone && pass){", """    if(keyQA && pass){
        unsigned physical=probe(18), y, edge, x, previous, neighbor;
        BOOL white,black;
        DWORD saved;
        for(y=40;y<44;y++)for(edge=0;edge<2;edge++){
            x=edge ? width-3 : 10;
            previous=vcolor(width,x,y);
            neighbor=vcolor(width,x+1,y);
            saved=GetPixel(display,x,y);
            if(saved==0xffffffffUL){pass=0;continue;}
            white=PatBlt(display,x,y,1,1,WHITENESS) && vcolor(width,x,y)==15;
            black=PatBlt(display,x,y,1,1,BLACKNESS) && vcolor(width,x,y)==0;
            SetPixel(display,x,y,saved);
            if(!white || !black || vcolor(width,x,y)!=previous ||
               vcolor(width,x+1,y)!=neighbor)pass=0;
        }
        wsprintf(row,"PCJR PAGE width=%d segment=%04x pixels=%d samples=8\\r\\n",width,physical,pass);
        logLine(row);
    }
    if(standalone && pass){""")
    src = once(src, 'if(standalone)MessageBox(upper,"The current window layout',
                       'if(standalone && !keyQA)MessageBox(upper,"The current window layout')
    src = once(src, '    display=GetDC(0);',
        """    if(keyQA){
        a=WinExec("CALC.EXE",SW_SHOWNORMAL);
        b=WinExec("CLOCK.EXE",SW_SHOWNORMAL);
        calc=findNew(a,"Calculator");
        clockwin=findNew(b,"Clock");
    }
    display=GetDC(0);""")
    src = once(src, '        logLine(row);\n    }\n    if(standalone && pass){',
        """        logLine(row);
        wsprintf(row,"PCJR APPS calc=%d clock=%d\\r\\n",IsWindow(calc),IsWindow(clockwin));
        logLine(row);
    }
    if(standalone && pass){""")
    src = once(src, "Live switching needs the matching Tandy driver",
                    "Live switching needs the guarded PCjr driver")
    return src.replace('"Tandy Width"', '"PCjr Width"')

def stage(renderer, p):
    egl = renderer / "EGA"
    f = egl / "TSOFT.ASM"
    put(f, driver(f.read_text()))
    f = egl / "TCURSOR.ASM"
    put(f, aperture(once(f.read_text(), "    externW live_active\n",
                         "    externW live_active\n    externW jr_video\n")))
    f = p / "WINVIEW.C"
    put(f, panel(f.read_text()))
