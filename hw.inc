; =====================================================================
;  MINECRAFT 3D ASM - hardware: VBE video, IDT/PIC/PIT, PS/2 kbd+mouse
; =====================================================================

; ---------------- debug output (port 0xE9) ----------------
debug_print:                    ; ESI = zero-terminated string
    push eax
    push edx
    push esi
.l: lodsb
    test al, al
    jz .d
    mov dx, 0xE9
    out dx, al
    jmp .l
.d: pop esi
    pop edx
    pop eax
    ret

; ---------------- Bochs VBE ----------------
vbe_write:                      ; AX=index, BX=value
    mov dx, 0x01CE
    out dx, ax
    mov dx, 0x01CF
    mov ax, bx
    out dx, ax
    ret

init_video:
    ; ---- PCI scan for Bochs/QEMU std VGA (1234:1111) ----
    mov dword [lfb0], 0xFD000000
    xor ebx, ebx
.pci_dev:
    mov eax, ebx
    shl eax, 11
    or eax, 0x80000000
    mov dx, 0x0CF8
    out dx, eax
    mov dx, 0x0CFC
    in eax, dx
    cmp ax, 0x1234
    jne .pci_next
    shr eax, 16
    cmp ax, 0x1111
    jne .pci_next
    mov eax, ebx
    shl eax, 11
    or eax, 0x80000010
    mov dx, 0x0CF8
    out dx, eax
    mov dx, 0x0CFC
    in eax, dx
    and eax, 0xFFFFFFF0
    test eax, eax
    jz .pci_next
    mov [lfb0], eax
    mov eax, ebx
    shl eax, 11
    or eax, 0x80000004
    mov dx, 0x0CF8
    out dx, eax
    mov dx, 0x0CFC
    in eax, dx
    or ax, 0x0002
    out dx, eax
    jmp .bochs
.pci_next:
    inc ebx
    cmp ebx, 32
    jb .pci_dev

    ; ---- no Bochs VGA: BIOS VBE fallback prepared by boot.asm ----
    ; Result block at 0x0500: magic 'VBE1', LFB phys, pitch, bpp, ok.
    cmp dword [0x0500], 0x31454256  ; 'VBE1'
    jne .no_vbe
    cmp byte [0x050B], 0
    je .no_vbe
    mov eax, [0x0504]
    test eax, eax
    jz .no_vbe
    mov [lfb0], eax
    mov dword [fb_page], 0
    mov dword [fb_pages], 1
    movzx eax, byte [0x050A]
    mov [fb_bpp], eax
    cmp eax, 24
    je .fb24
    cmp eax, 32
    jne .no_vbe
    mov eax, [lfb0]
    mov [lfb_base], eax
    ret
.fb24:
    mov dword [lfb_base], fb_shadow
    ret
.no_vbe:
    mov dword [fb_page], 0
    mov dword [fb_pages], 1
    mov dword [fb_bpp], 32
    mov eax, [lfb0]
    mov [lfb_base], eax
    ret

    ; ---- Bochs std VGA: program Bochs VBE registers, triple buffered ----
.bochs:
    mov ax, 4                   ; disable
    xor bx, bx
    call vbe_write
    mov ax, 1                   ; xres
    mov bx, SCREEN_W
    call vbe_write
    mov ax, 2                   ; yres
    mov bx, SCREEN_H
    call vbe_write
    mov ax, 3                   ; bpp
    mov bx, 32
    call vbe_write
    mov ax, 6                   ; virtual width
    mov bx, SCREEN_W
    call vbe_write
    mov ax, 7                   ; virtual height = 3 pages for triple buffering
    mov bx, SCREEN_H * FB_PAGES
    call vbe_write
    mov ax, 8
    xor bx, bx
    call vbe_write
    mov ax, 9
    xor bx, bx
    call vbe_write
    mov ax, 4                   ; enable | LFB
    mov bx, 0x41
    call vbe_write
    ; scanout starts at page 0; lfb_base draws into page 1
    mov dword [fb_page], 0
    mov dword [fb_pages], FB_PAGES
    mov dword [fb_bpp], 32
    mov eax, [lfb0]
    add eax, FB_PAGE_BYTES
    mov [lfb_base], eax
    ret

; ---------------- triple buffering: page flip ----------------
; Bochs std VGA cycles display pages 0 -> 1 -> 2 via VBE Y_OFFSET.
; Single-page fallback (BIOS VBE on non-Bochs VGA): 32bpp draws straight
; into the LFB; 24bpp converts fb_shadow (32bpp) -> packed LFB in place.
fb_flip:
    push eax
    push ebx
    push edx
    cmp dword [fb_pages], 1
    je .single
.multi:
    mov eax, [fb_page]
    inc eax
    cmp eax, [fb_pages]
    jb .shown_ok
    xor eax, eax
.shown_ok:
    mov [fb_page], eax
    mov ebx, eax
    imul ebx, ebx, SCREEN_H
    mov ax, 9                       ; VBE_DISPI_INDEX_Y_OFFSET
    call vbe_write
    ; draw target = page after the displayed one
    mov eax, [fb_page]
    inc eax
    cmp eax, [fb_pages]
    jb .draw_ok
    xor eax, eax
.draw_ok:
    imul eax, eax, FB_PAGE_BYTES
    add eax, [lfb0]
    mov [lfb_base], eax
    ; touch displayed page so QEMU redraws the flipped frame even when idle
    mov eax, [fb_page]
    imul eax, eax, FB_PAGE_BYTES
    add eax, [lfb0]
    mov edx, [eax]
    mov [eax], edx
    pop edx
    pop ebx
    pop eax
    ret
.single:
    cmp dword [fb_bpp], 24
    jne .sdone
    push ecx
    push esi
    push edi
    push ebp
    mov esi, fb_shadow
    mov edi, [lfb0]
    mov ecx, SCREEN_W * SCREEN_H / 4
.c24:
    ; 4 x 32bpp (00RRGGBB) -> 12 bytes packed 24bpp (B,G,R)
    mov eax, [esi]
    mov ebx, [esi+4]
    mov edx, [esi+8]
    mov ebp, [esi+12]
    and eax, 0x00FFFFFF             ; B0 G0 R0 0
    shl ebx, 24                     ; B1 0 0 0
    or eax, ebx
    mov [edi], eax                  ; B0 G0 R0 B1
    mov ebx, [esi+4]
    shr ebx, 8                      ; 0 G1 R1 0 (bytes G1,R1)
    mov eax, edx
    shl eax, 16                     ; B2 G2 0 0
    or ebx, eax
    mov [edi+4], ebx                ; G1 R1 B2 G2
    shr edx, 16                     ; R2
    shl ebp, 8                      ; B3 G3 R3 0
    or edx, ebp
    mov [edi+8], edx                ; R2 B3 G3 R3
    add esi, 16
    add edi, 12
    dec ecx
    jnz .c24
    pop ebp
    pop edi
    pop esi
    pop ecx
.sdone:
    pop edx
    pop ebx
    pop eax
    ret

; ---------------- IDT / PIC / PIT ----------------
set_gate:                       ; EAX=handler, EDI=entry
    push ecx
    push edx
    mov ecx, eax
    mov [edi], ax
    shr ecx, 16
    mov [edi+6], cx
    mov word [edi+2], 0x08
    mov word [edi+4], 0x8E00
    pop edx
    pop ecx
    ret

init_idt:
    mov edi, idt_table
    mov eax, dummy_handler
    mov ecx, 256
.f: call set_gate
    add edi, 8
    dec ecx
    jnz .f
    mov edi, idt_table + 0x20*8
    mov eax, irq0_handler
    call set_gate
    mov edi, idt_table + 0x21*8
    mov eax, irq1_handler
    call set_gate
    mov edi, idt_table + 0x2C*8
    mov eax, irq12_handler
    call set_gate
    mov word [idtp], 256*8 - 1
    mov dword [idtp+2], idt_table
    lidt [idtp]
    ret

init_pic:
    mov al, 0x11
    out 0x20, al
    jmp $+2
    mov al, 0x20
    out 0x21, al
    jmp $+2
    mov al, 0x04
    out 0x21, al
    jmp $+2
    mov al, 0x01
    out 0x21, al
    jmp $+2
    mov al, 0xF8                 ; IRQ0,1,2
    out 0x21, al

    mov al, 0x11
    out 0xA0, al
    jmp $+2
    mov al, 0x28
    out 0xA1, al
    jmp $+2
    mov al, 0x02
    out 0xA1, al
    jmp $+2
    mov al, 0x01
    out 0xA1, al
    jmp $+2
    mov al, 0xEF                 ; IRQ4 (mouse)
    out 0xA1, al
    ret

init_pit:
    mov al, 0x34                 ; ch0, lobyte/hibyte, mode 2
    out 0x43, al
    mov al, 0x9C                 ; 11932 -> 100 Hz
    out 0x40, al
    mov al, 0x2E
    out 0x40, al
    ret

dummy_handler:
    push eax
    mov al, 0x20
    out 0x20, al
    pop eax
    iret

irq0_handler:
    push eax
    push edx
    inc dword [ticks]
    cmp dword [ticks], 100
    jne .no100
    rdtsc
    mov [tsc100], eax
    mov [tsc100+4], edx
.no100:
    cmp dword [ticks], 200
    jne .no200
    rdtsc
    mov [tsc200], eax
    mov [tsc200+4], edx
.no200:
    mov al, 0x20
    out 0x20, al
    pop edx
    pop eax
    iret

; ---------------- keyboard (IRQ1) ----------------
irq1_handler:
    push eax
    push ebx
    in al, 0x60
    movzx eax, al
    cmp al, 0xE0
    jne .not_e0
    mov byte [e0_flag], 1
    jmp .eoi
.not_e0:
    cmp byte [e0_flag], 0
    je .normal
    mov byte [e0_flag], 0
    test eax, 0x80
    jnz .ext_up
    mov byte [keys_ext + eax], 1
    mov byte [keys_ext_press + eax], 1
    jmp .eoi
.ext_up:
    and eax, 0x7F
    mov byte [keys_ext + eax], 0
    jmp .eoi
.normal:
    mov ebx, eax
    and ebx, 0x7F
    test eax, 0x80
    jnz .up
    mov byte [keys + ebx], 1
    mov byte [keys_press + ebx], 1
    jmp .eoi
.up:
    mov byte [keys + ebx], 0
.eoi:
    mov al, 0x20
    out 0x20, al
    pop ebx
    pop eax
    iret

; ---------------- PS/2 mouse (IRQ12) ----------------
ps2_wait_in:
    push ecx
    mov ecx, 200000
.w: in al, 0x64
    test al, 0x02
    jz .d
    loop .w
.d: pop ecx
    ret

ps2_wait_out:
    push ecx
    mov ecx, 200000
.w: in al, 0x64
    test al, 0x01
    jnz .d
    loop .w
.d: pop ecx
    ret

ps2_flush:
    push ecx
    mov ecx, 32
.f: in al, 0x64
    test al, 0x01
    jz .done
    in al, 0x60
    dec ecx
    jnz .f
.done:
    pop ecx
    ret

; read one byte from the PS/2 data port; CF=1 on timeout
ps2_read_byte:
    push ecx
    mov ecx, 200000
.w: in al, 0x64
    test al, 0x01
    jnz .got
    loop .w
    pop ecx
    stc
    ret
.got:
    in al, 0x60
    pop ecx
    clc
    ret

; send one byte to the mouse (0xD4 prefix) and wait for ACK 0xFA.
; AL = command / argument byte. Clobbers eax, ecx, edx.
ps2_mouse_write:
    mov ah, al
    call ps2_wait_in
    mov al, 0xD4
    out 0x64, al
    call ps2_wait_in
    mov al, ah
    out 0x60, al
    mov ecx, 20000
.ack:
    call ps2_read_byte
    jc .done
    cmp al, 0xFA
    je .done
    dec ecx
    jnz .ack
.done:
    ret

; AL = sample rate value; sends 0xF3 + rate
ps2_set_rate:
    push eax
    mov al, 0xF3
    call ps2_mouse_write
    pop eax
    call ps2_mouse_write
    ret

init_mouse:
    call ps2_flush              ; drop power-on self-test bytes
    call ps2_wait_in
    mov al, 0xA8                 ; enable aux port
    out 0x64, al
    call ps2_wait_in
    mov al, 0x20                 ; read config
    out 0x64, al
    call ps2_wait_out
    in al, 0x60
    and al, 0xDF                 ; enable aux clock
    or al, 0x03                  ; IRQ1 + IRQ12
    mov [ps2_conf], al
    call ps2_wait_in
    mov al, 0x60                 ; write config
    out 0x64, al
    call ps2_wait_in
    mov al, [ps2_conf]
    out 0x60, al
    call ps2_flush

    ; IntelliMouse magic: sample rates 200, 100, 80 -> device id 3/4 (4-byte packets)
    mov dword [mouse_len], 3
    mov dword [mouse_id], 0
    mov al, 200
    call ps2_set_rate
    mov al, 100
    call ps2_set_rate
    mov al, 80
    call ps2_set_rate
    mov al, 0xF2                 ; get device id (write consumes the ACK, next byte = id)
    call ps2_mouse_write
    call ps2_read_byte
    jc .no_wheel
    movzx eax, al
    mov [mouse_id], eax
    cmp eax, 3
    je .wheel_ok
    cmp eax, 4
    jne .no_wheel
.wheel_ok:
    mov dword [mouse_len], 4
.no_wheel:
    ; enable reporting
    mov al, 0xF4
    call ps2_mouse_write
    call ps2_flush
    mov byte [mouse_state], 0
    mov dword [mouse_wheel], 0
    ret

irq12_handler:
    push eax
    push ebx
    push ecx
    in al, 0x60
    movzx eax, al
    mov bl, [mouse_state]
    cmp bl, 0
    jne .not0
    mov bl, al
    and bl, 0xC8
    cmp bl, 0x08
    jne .eoi                     ; not a valid first byte -> discard
    mov [mouse_pkt], al
    mov byte [mouse_state], 1
    jmp .eoi
.not0:
    cmp bl, 1
    jne .not1
    mov [mouse_pkt+1], al
    mov byte [mouse_state], 2
    jmp .eoi
.not1:
    cmp bl, 2
    jne .b3
    mov [mouse_pkt+2], al
    cmp dword [mouse_len], 4
    jne .packet_done
    mov byte [mouse_state], 3
    jmp .eoi
.b3:
    mov [mouse_pkt+3], al
.packet_done:
    mov byte [mouse_state], 0
    movzx eax, byte [mouse_pkt]
    ; 9-bit signed deltas: magnitude byte + sign bit from packet byte 0
    movzx ebx, byte [mouse_pkt+1]
    test al, 0x10
    jz .x_pos
    sub ebx, 256
.x_pos:
    add [mouse_dx], ebx
    movzx ebx, byte [mouse_pkt+2]
    test al, 0x20
    jz .y_pos
    sub ebx, 256
.y_pos:
    add [mouse_dy], ebx
    ; wheel: byte 3 low nibble, signed 4-bit (-8..7); QEMU sends -1 for wheel-up,
    ; negate so that positive = up (matches player.inc / inventory.inc)
    cmp dword [mouse_len], 4
    jne .no_wheel_pkt
    movzx ebx, byte [mouse_pkt+3]
    and ebx, 0x0F
    cmp ebx, 8
    jl .wh_pos
    sub ebx, 16
.wh_pos:
    neg ebx
    add [mouse_wheel], ebx
.no_wheel_pkt:
    mov cl, [mouse_lbtn]
    test al, 0x01
    jz .lup
    mov byte [mouse_lbtn], 1
    test cl, cl
    jnz .l1
    mov byte [mouse_lpress], 1
    jmp .l1
.lup:
    mov byte [mouse_lbtn], 0
.l1:
    mov cl, [mouse_rbtn]
    test al, 0x02
    jz .rup
    mov byte [mouse_rbtn], 1
    test cl, cl
    jnz .eoi
    mov byte [mouse_rpress], 1
    jmp .eoi
.rup:
    mov byte [mouse_rbtn], 0
.eoi:
    mov al, 0x20
    out 0xA0, al
    out 0x20, al
    pop ecx
    pop ebx
    pop eax
    iret

; ---------------- exit QEMU (isa-debug-exit) ----------------
qemu_exit:
    mov dx, EXIT_PORT
    xor al, al
    out dx, al
    jmp $
