section .data

a db 0
b db 0
c db 0

section .text

global _start
_start:
    mov al, 10
    mov [a], al
    mov al, 20
    mov [b], al
    mov al, [a]
    mov bl, [b]
    add al, bl
    mov [c], al
    mov al, [c]
    mov bl, 30
    cmp al, bl
    jne endif_0
    mov al, [c]
    mov bl, 1
    add al, bl
    mov [c], al
endif_0:

    ; exit(0)
    mov eax, 60
    xor edi, edi
    syscall
