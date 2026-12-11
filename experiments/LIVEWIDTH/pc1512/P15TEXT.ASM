; Original Windows 3.0 OEM logo entry for Amstrad PC1512 live profiles.
; Leave the original DOS text mode and page completely untouched: the old
; EGA splash can report BIOS 10h on this machine with no EGA installed.
; Header, show @4 and hide @7 match WIN.CNF. No BIOS call or display access.
.8086
code segment para public 'CODE'
assume cs:code
org 0
db 'LOGO'
jmp near ptr show_entry
hide_entry: retf
db 16-($-hide_entry+7) dup(0)
resident_end label byte
show_entry:
 mov ax,offset resident_end
 retf
code ends
end
