bits 32
section .multiboot
    align 4
    dd 0x1BADB002             ; Numero magico Multiboot
    dd 0x00                   ; Flag
    dd - (0x1BADB002 + 0x00)  ; Checksum
    
section .text
global start
extern kernel_main
start:
cli
mov esp, stack_top
call kernel_main
.hang:
    hlt
    jmp .hang

section .bss
align 16
stack_bottom
    resb 16384 ; 16 KB di stack
stack_top
