; boot.asm - Bootloader Multiboot1 per transizione da 32-bit a 64-bit Long Mode
; Compilazione: nasm -f elf64 boot.asm -o boot.o

MAGIC    equ 0x1BADB002
FLAGS    equ 0x00000003          ; Bit 0: allinea moduli a 4KB, Bit 1: mappa memoria
CHECKSUM equ -(MAGIC + FLAGS)

section .multiboot
align 4
    dd MAGIC
    dd FLAGS
    dd CHECKSUM

section .bss
align 4096
pml4_table:
    resb 4096
pdpt_table:
    resb 4096
pd_table:
    resb 4096

align 16
stack_bottom:
    resb 16384                   ; Stack da 16 KiB
stack_top:

section .rodata
align 8
gdt64:
    dq 0                         ; 0x00: Descrittore Nullo obbligatorio
.code: equ $ - gdt64
    ; 0x08: Segmento Codice 64-bit (Exec/Read, Long Mode bit = 1, Present = 1)
    dq (1 << 43) | (1 << 44) | (1 << 47) | (1 << 53)
.data: equ $ - gdt64
    ; 0x10: Segmento Dati 64-bit (Read/Write, Present = 1)
    dq (1 << 41) | (1 << 44) | (1 << 47)
.pointer:
    dw $ - gdt64 - 1             ; Limite GDT
    dq gdt64                     ; Indirizzo base GDT

section .text
bits 32
global _start
extern kernel_main

_start:
    cli
    mov esp, stack_top

    ; 1. Collega PML4[0] -> PDPT e PDPT[0] -> PD (Flag: Present + Writable = 0x3)
    mov eax, pdpt_table
    or  eax, 0b11
    mov [pml4_table], eax

    mov eax, pd_table
    or  eax, 0b11
    mov [pdpt_table], eax

    ; 2. Mappa 512 pagine da 2 MiB nel Page Directory (512 * 2 MiB = 1 GiB identity-mapped)
    mov ecx, 0
.map_pd_table:
    mov eax, 0x200000            ; 2 MiB
    mul ecx                      ; EAX = indirizzo fisico (0, 2MB, 4MB, ..., 1022MB)
    or  eax, 0b10000011          ; Present (1) + Writable (2) + Huge Page 2MB (128)
    mov [pd_table + ecx * 8], eax
    inc ecx
    cmp ecx, 512
    jne .map_pd_table

    ; 3. Carica l'indirizzo della PML4 nel registro CR3
    mov eax, pml4_table
    mov cr3, eax

    ; 4. Abilita PAE (Physical Address Extension - Bit 5 di CR4)
    mov eax, cr4
    or  eax, 1 << 5
    mov cr4, eax

    ; 5. Imposta il bit LME (Long Mode Enable - Bit 8) nel registro MSR EFER (0xC0000080)
    mov ecx, 0xC0000080
    rdmsr
    or  eax, 1 << 8
    wrmsr

    ; 6. Abilita il Paging (Bit 31 di CR0) -> attiva la Compatibility Mode a 32-bit
    mov eax, cr0
    or  eax, 1 << 31
    mov cr0, eax

    ; 7. Carica la GDT a 64-bit ed esegue il far jump per entrare in Long Mode puro
    lgdt [gdt64.pointer]
    jmp gdt64.code:long_mode_start

bits 64
long_mode_start:
    ; Azzera i registri di segmento legacy
    mov ax, gdt64.data
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    ; Chiama il kernel C (con stack allineato a 16 byte per System V AMD64 ABI)
    and rsp, -16
    call kernel_main

    ; Blocca la CPU se kernel_main dovesse mai ritornare
    cli
.hang:
    hlt
    jmp .hang
