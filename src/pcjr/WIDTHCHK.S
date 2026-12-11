.intel_syntax noprefix
.code16
.global _start
.text
/* Exercise only BIOS mode transitions. Caller must run the existing JRGUARD
   in the same DOS environment. No framebuffer read/write is done here. */
_start:
    push cs
    pop ds
    mov ax,0xf000
    mov es,ax
    cmp byte ptr es:[0xfffe],0xfd
    jne refuse
    mov ah,0x0f
    int 0x10
    mov [old_mode],al
    mov word ptr [trials],32
repeat:
    mov bx,0x36
    mov ax,9
    call checked_mode
    jc rollback
    mov bx,0x3f
    mov ax,8
    call checked_mode
    jc rollback
    mov bx,0x36
    mov ax,9
    call checked_mode
    jc rollback
    dec word ptr [trials]
    jnz repeat
    mov dx,offset ok
    xor cx,cx
    jmp restore
rollback:
    mov dx,offset failed
    mov cx,2
restore:
    push cx
    push dx
    xor ax,ax
    mov al,[old_mode]
    int 0x10
    mov ah,0x0f
    int 0x10
    pop dx
    pop cx
    cmp al,[old_mode]
    je write
    mov dx,offset unrestored
    mov cx,3
    jmp write
refuse:
    mov dx,offset wrong
    mov cx,1
write:
    push cx
    mov ah,9
    int 0x21
    pop ax
    mov ah,0x4c
    int 0x21
/* AL=BIOS mode, BL=(CPU page<<3)|CRT page expected. Reserved physical region
   is 0x18000–0x1ffff; mode 09 needs both 16 KiB banks; mode 08 uses upper. */
checked_mode:
    push ax
    push bx
    xor ah,ah
    int 0x10
    mov ah,0x0f
    int 0x10
    pop bx
    pop dx
    cmp al,dl
    jne bad
    mov ax,0x0040
    mov es,ax
    cmp byte ptr es:[0x49],dl
    jne bad
    mov al,es:[0x8a]
    and al,0x3f
    cmp al,bl
    jne bad
    clc
    ret
bad:
    stc
    ret
old_mode: .byte 0
trials: .word 0
ok: .asciz "32 guarded 09-08-09 cycles passed; DOS mode restored.$"
failed: .asciz "REFUSED: BIOS mode or PCjr page changed unexpectedly.$"
unrestored: .asciz "ERROR: original DOS mode could not be restored.$"
wrong: .asciz "REFUSED: not IBM PCjr. No mode changed.$"
