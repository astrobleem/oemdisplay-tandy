; Read-only real-mode text restoration check, no hardware writes.
.8086
fixture segment para public 'CODE'
assume cs:fixture
org 100h
entry:
    mov ah,0fh
    int 10h
    cmp al,3
    mov ax,4c00h
    je done
    inc al
done:
    int 21h
fixture ends
end entry
