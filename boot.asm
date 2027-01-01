; =====================================================================
;  MINECRAFT 3D ASM - stage1 bootloader (512 bytes)
;  Loads KERNEL_SECTORS sectors from sector 2 of the boot floppy to
;  0x10000 (CHS, 1 sector at a time with retry), then far-jumps there.
;  BIOS leaves the machine in real mode; the kernel itself switches to
;  32-bit protected mode and programs Bochs VBE.
; =====================================================================
bits 16
org 0x7C00

start:
    cli
    cld
    xor ax, ax
    mov ds, ax
    mov ss, ax
    mov sp, 0x7B00
    mov [boot_drive], dl

    mov [spt], byte 18
    mov [heads], byte 2
    mov ah, 8
    mov dl, [boot_drive]
    xor di, di
    mov es, di
    int 0x13
    jc .geom_done
    and cl, 0x3F
    test cl, cl
    jz .geom_done
    mov [spt], cl
    inc dh
    mov [heads], dh

.geom_done:
    mov word [buf_seg], 0x1000
    mov word [buf_off], 0
    mov byte [cyl], 0
    mov byte [head], 0
    mov byte [sec], 2
    mov word [remain], KERNEL_SECTORS

read_loop:
    mov byte [tries], 5
.try:
    mov ax, [buf_seg]
    mov es, ax
    mov bx, [buf_off]
    mov dl, [boot_drive]
    mov dh, [head]
    mov ch, [cyl]
    mov cl, [sec]
    mov ax, 0x0201
    int 0x13
    jnc ok
    xor ah, ah
    mov dl, [boot_drive]
    int 0x13
    dec byte [tries]
    jnz .try
    jmp $

ok:
    mov ax, [buf_off]
    add ax, 512
    jc .wrap
    mov [buf_off], ax
    jmp .adv
.wrap:
    mov word [buf_off], 0
    mov ax, [buf_seg]
    add ax, 0x1000
    mov [buf_seg], ax
.adv:
    inc byte [sec]
    mov al, [sec]
    cmp al, [spt]
    jbe .same_head
    mov byte [sec], 1
    inc byte [head]
    mov al, [head]
    cmp al, [heads]
    jb .same_head
    mov byte [head], 0
    inc byte [cyl]
.same_head:
    dec word [remain]
    jnz read_loop

    ; ---- VBE fallback mode set via BIOS ----
    ; Result block at 0x0500: [0]=magic 'VBE1', [4]=LFB phys, [8]=pitch word,
    ; [10]=bpp byte, [11]=ok byte.  Lets the kernel drive non-Bochs VGA
    ; (cirrus / vmware / qxl / virtio) through a BIOS-set VBE mode; the kernel's
    ; PCI scan for Bochs std VGA (1234:1111) overrides it with triple buffering.
    sti
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov dword [0x0500], 0
    mov dword [0x0504], 0
    mov dword [0x0508], 0
    mov si, vbe_modes
.try_mode:
    mov cx, [si]
    test cx, cx
    jz .vbe_done
    push si
    mov ax, 0x4F01
    mov di, 0x3200
    int 0x10
    pop si
    xor bx, bx
    mov ds, bx
    mov es, bx
    cmp ax, 0x004F
    jne .next_mode
    test word [0x3200], 0x0080    ; linear framebuffer available
    jz .next_mode
    mov ax, [si+2]
    cmp ax, [0x3210]              ; BytesPerScanLine
    jne .next_mode
    mov al, [si+4]
    cmp al, [0x3219]              ; BitsPerPixel
    jne .next_mode
    mov cx, [si]
    or cx, 0x4000                 ; mode | linear framebuffer
    push si
    mov ax, 0x4F02
    mov bx, cx
    int 0x10
    pop si
    xor bx, bx
    mov ds, bx
    mov es, bx
    cmp ax, 0x004F
    jne .next_mode
    mov dword [0x0500], 'VBE1'
    mov eax, [0x3228]             ; PhysBasePtr
    mov [0x0504], eax
    mov ax, [0x3210]              ; pitch
    mov [0x0508], ax
    mov al, [0x3219]              ; bpp
    mov [0x050A], al
    mov byte [0x050B], 1
    jmp .vbe_done
.next_mode:
    add si, 6
    jmp .try_mode
.vbe_done:
    xor ax, ax
    mov ds, ax
    mov es, ax
    cli
    cld

    ; ---- enter 32-bit protected mode ----
    cli
    in al, 0x92             ; fast A20 gate
    or al, 2
    and al, 0xFE
    out 0x92, al
    lgdt [gdt_desc]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp dword 0x08:0x10000  ; 32-bit code, kernel at 0x10000

boot_drive: db 0
tries:      db 5
spt:        db 18
heads:      db 2
cyl:        db 0
head:       db 0
sec:        db 2
buf_seg:    dw 0x1000
buf_off:    dw 0
remain:     dw 0
vbe_modes:
    dw 0x0144, 4096               ; 1024x768x32 (std/vmware/qxl/virtio VBE)
    db 32, 0
    dw 0x0118, 3072               ; 1024x768x24 (cirrus VBE)
    db 24, 0
    dw 0, 0
    db 0, 0

; ---- GDT ----
align 8
gdt_start:
    dq 0
    dq 0x00CF9A000000FFFF   ; 0x08: 32-bit flat code
    dq 0x00CF92000000FFFF   ; 0x10: flat data
gdt_end:
gdt_desc:
    dw gdt_end - gdt_start - 1
    dd gdt_start

times 510-($-$$) db 0
dw 0xAA55
