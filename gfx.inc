; =====================================================================
;  MINECRAFT 3D ASM - graphics helpers: sin table, 2D rects, text, icons
; =====================================================================

; ---------------- CORDIC sine table ----------------
; sin_tab[0..1023]: angle = idx*64 (65536 = 360 deg), value 16.16
gen_sin_tab:
    mov dword [sin_a], 0
.gen:
    mov eax, [sin_a]
    shl eax, 6
    mov ebx, eax                    ; z
    mov edx, 0x9B76                 ; x = K
    xor esi, esi                    ; y
    xor ebp, ebp                    ; i
.iter:
    mov ecx, ebp
    mov eax, edx
    sar eax, cl                     ; x>>i
    mov edi, esi
    sar edi, cl                     ; y>>i
    test ebx, ebx
    js .neg
    sub edx, edi
    add esi, eax
    mov eax, [atan_tab + ebp*4]
    sub ebx, eax
    jmp .next
.neg:
    add edx, edi
    sub esi, eax
    mov eax, [atan_tab + ebp*4]
    add ebx, eax
.next:
    inc ebp
    cmp ebp, 16
    jl .iter
    mov eax, [sin_a]
    mov [sin_tab + eax*4], esi
    inc dword [sin_a]
    cmp dword [sin_a], 257
    jl .gen
    ; mirror 257..511 = tab[512-i]
    mov ecx, 257
.m1:
    mov eax, 512
    sub eax, ecx
    mov eax, [sin_tab + eax*4]
    mov [sin_tab + ecx*4], eax
    inc ecx
    cmp ecx, 512
    jl .m1
    ; mirror 512..1023 = -tab[i-512]
    mov ecx, 512
.m2:
    mov eax, [sin_tab + ecx*4 - 2048]
    neg eax
    mov [sin_tab + ecx*4], eax
    inc ecx
    cmp ecx, 1024
    jl .m2
    ret

sin16:                              ; EAX=angle -> EAX=sin (16.16)
    shr eax, 6
    and eax, 1023
    mov eax, [sin_tab + eax*4]
    ret

cos16:                              ; EAX=angle -> EAX=cos (16.16)
    add eax, 16384
    shr eax, 6
    and eax, 1023
    mov eax, [sin_tab + eax*4]
    ret

; ---------------- full screen clears ----------------
clear_sky:
    mov edi, [lfb_base]
    cmp byte [underwater], 0
    jne .under
    mov esi, sky_img                 ; precomputed gradient + cloud image
    mov ecx, RENDER_W * RENDER_H
    rep movsd
    ret
.under:
    mov eax, COL_UNDERWATER
    mov ecx, RENDER_W * RENDER_H
    rep stosd
    ret

clear_zbuf:
    mov edi, zbuf
    xor eax, eax
    mov ecx, RENDER_W * RENDER_H
    rep stosd
    ret

; ---------------- 2x upscale: fb_half (512x384) -> [lfb_base] (1024x768) ----------------
; SSE2: each 4 half-res pixels expand to 8 full-res pixels via punpck; each
; half-res row is written to two consecutive display rows. Needs CR4.OSFXSR.
upscale_half:
    pushad
    mov esi, fb_half
    mov edi, [lfb_base]
    mov ebp, RENDER_H
.row:
    mov ecx, RENDER_W / 8
    mov ebx, edi
.col:
    movdqa xmm0, [esi]
    movdqa xmm2, [esi+16]
    movdqa xmm1, xmm0
    punpckldq xmm0, xmm0          ; a a b b -> 4 output px
    punpckhdq xmm1, xmm1          ; c c d d
    movdqa xmm3, xmm2
    punpckldq xmm2, xmm2          ; e e f f
    punpckhdq xmm3, xmm3          ; g g h h
    movdqa [edi], xmm0
    movdqa [edi+16], xmm1
    movdqa [edi+32], xmm2
    movdqa [edi+48], xmm3
    movdqa [edi + SCREEN_W*4], xmm0
    movdqa [edi + SCREEN_W*4 + 16], xmm1
    movdqa [edi + SCREEN_W*4 + 32], xmm2
    movdqa [edi + SCREEN_W*4 + 48], xmm3
    add esi, 32
    add edi, 64
    dec ecx
    jnz .col
    lea edi, [ebx + SCREEN_W*8]
    dec ebp
    jnz .row
    popad
    ret

; ---------------- 2D rect fill ----------------
; EAX=x EBX=y ECX=w EDX=h ESI=color (0x00RRGGBB). Clobbers all.
fb_fill:
    pushad
    mov eax, [esp+28]               ; x
    mov ebx, [esp+16]               ; y
    mov ecx, [esp+24]               ; w
    mov edx, [esp+20]               ; h
    mov esi, [esp+4]                ; color
    mov edi, eax                    ; x0
    add eax, ecx                    ; x1
    mov ebp, ebx                    ; y0
    add ebx, edx                    ; y1
    test edi, edi
    jns .x0ok
    xor edi, edi
.x0ok:
    cmp eax, SCREEN_W
    jle .x1ok
    mov eax, SCREEN_W
.x1ok:
    test ebp, ebp
    jns .y0ok
    xor ebp, ebp
.y0ok:
    cmp ebx, SCREEN_H
    jle .y1ok
    mov ebx, SCREEN_H
.y1ok:
    sub eax, edi
    jle .done
    sub ebx, ebp
    jle .done
    mov ecx, ebp
    imul ecx, ecx, SCREEN_W
    add ecx, edi
    shl ecx, 2
    add ecx, [lfb_base]             ; dst
    ; eax=w, ebx=h, esi=color, ecx=row ptr
    mov edx, ecx                    ; row ptr
    mov ebp, eax                    ; width
.row:
    mov edi, edx
    mov ecx, ebp
    mov eax, esi
    rep stosd
    add edx, SCREEN_W*4
    dec ebx
    jnz .row
.done:
    popad
    ret

; ---------------- text drawing ----------------
; text_out: ESI=str, EBX=x, EDX=y, ECX=scale, EAX=color, EDI=shadow(0/1)
; returns EBX = end x. Clobbers all.
text_out:
    mov [t_str], esi
    mov [t_x], ebx
    mov [t_y], edx
    mov [t_scale], ecx
    mov [t_color], eax
    mov [t_shadow], edi
.l:
    mov esi, [t_str]
    movzx eax, byte [esi]
    test al, al
    jz .done
    inc esi
    mov [t_str], esi
    call draw_char_state
    mov eax, [t_scale]
    shl eax, 3
    add [t_x], eax
    jmp .l
.done:
    mov ebx, [t_x]
    ret

; AL = char
draw_char_state:
    cmp al, 32
    jb .ret
    cmp al, 126
    ja .ret
    sub eax, 32
    shl eax, 4
    add eax, font8x16
    mov [dcs_glyph], eax
    cmp dword [t_shadow], 0
    je .main
    ; shadow pass
    mov esi, [dcs_glyph]
    mov ebx, [t_x]
    add ebx, [t_scale]
    mov edx, [t_y]
    add edx, [t_scale]
    mov eax, 0x00202030
    mov ecx, [t_scale]
    call glyph_blit
.main:
    mov esi, [dcs_glyph]
    mov ebx, [t_x]
    mov edx, [t_y]
    mov eax, [t_color]
    mov ecx, [t_scale]
    call glyph_blit
.ret:
    ret

; glyph_blit: ESI=glyph, EBX=x, EDX=y, EAX=color, ECX=scale. Clobbers all.
; Fast unrolled paths for scale 1 and 2 (HUD/menu/inventory); generic loop
; for any other scale.
%macro GB1 2                        ; scale 1: mask, x byte offset
    test al, %1
    jz %%skip
    mov [edi + %2], ebx
%%skip:
%endmacro
%macro GB2 2                        ; scale 2: mask, x byte offset
    test al, %1
    jz %%skip
    mov [edi + %2], ebx
    mov [edi + %2 + 4], ebx
    mov [edi + SCREEN_W*4 + %2], ebx
    mov [edi + SCREEN_W*4 + %2 + 4], ebx
%%skip:
%endmacro
glyph_blit:
    test ebx, ebx
    js .done
    test edx, edx
    js .done
    mov edi, ecx
    shl edi, 3
    add edi, ebx
    cmp edi, SCREEN_W
    jg .done
    mov edi, ecx
    shl edi, 4
    add edi, edx
    cmp edi, SCREEN_H
    jg .done
    ; top-left destination pointer
    imul edi, edx, SCREEN_W
    add edi, ebx
    shl edi, 2
    add edi, [lfb_base]
    cmp ecx, 1
    je .s1
    cmp ecx, 2
    je .s2
    ; ---- generic path (scale >= 3 or 0) ----
    mov [gb_glyph], esi
    mov [gb_x], ebx
    mov [gb_y], edx
    mov [gb_color], eax
    mov [gb_scale], ecx
    xor ebp, ebp
.row:
    mov esi, [gb_glyph]
    movzx eax, byte [esi+ebp]
    mov [gb_bits], eax
    mov eax, ebp
    imul eax, [gb_scale]
    add eax, [gb_y]
    imul eax, eax, SCREEN_W
    add eax, [gb_x]
    shl eax, 2
    add eax, [lfb_base]
    mov [gb_rowptr], eax
    xor ebx, ebx
.col:
    test dword [gb_bits], 0x80
    jz .nobit
    mov esi, ebx
    imul esi, [gb_scale]
    shl esi, 2
    add esi, [gb_rowptr]
    xor edi, edi
.dy:
    mov edx, esi
    mov ecx, [gb_scale]
.dx:
    mov eax, [gb_color]
    mov [edx], eax
    add edx, 4
    dec ecx
    jnz .dx
    add esi, SCREEN_W*4
    inc edi
    cmp edi, [gb_scale]
    jl .dy
.nobit:
    shl dword [gb_bits], 1
    inc ebx
    cmp ebx, 8
    jl .col
    inc ebp
    cmp ebp, 16
    jl .row
    ret
.s1:
    mov ebx, eax                    ; color
    mov ebp, 16
.r1:
    movzx eax, byte [esi]
    test eax, eax
    jz .r1n
    GB1 0x80, 0
    GB1 0x40, 4
    GB1 0x20, 8
    GB1 0x10, 12
    GB1 0x08, 16
    GB1 0x04, 20
    GB1 0x02, 24
    GB1 0x01, 28
.r1n:
    inc esi
    add edi, SCREEN_W*4
    dec ebp
    jnz .r1
.done:
    ret
.s2:
    mov ebx, eax                    ; color
    mov ebp, 16
.r2:
    movzx eax, byte [esi]
    test eax, eax
    jz .r2n
    GB2 0x80, 0
    GB2 0x40, 8
    GB2 0x20, 16
    GB2 0x10, 24
    GB2 0x08, 32
    GB2 0x04, 40
    GB2 0x02, 48
    GB2 0x01, 56
.r2n:
    inc esi
    add edi, SCREEN_W*8
    dec ebp
    jnz .r2
    ret

; text_int: EAX=value(unsigned), EBX=x, EDX=y, ECX=scale, ESI=color, EDI=shadow
; returns EBX=end x
text_int:
    mov [t_x], ebx
    mov [t_y], edx
    mov [t_scale], ecx
    mov [t_color], esi
    mov [t_shadow], edi
    ; convert EAX into num_buf
    mov edi, num_buf + 15
    mov byte [edi], 0
    mov ebx, 10
.conv:
    xor edx, edx
    div ebx
    add dl, '0'
    dec edi
    mov [edi], dl
    test eax, eax
    jnz .conv
    mov esi, edi
    mov ebx, [t_x]
    mov edx, [t_y]
    mov ecx, [t_scale]
    mov eax, [t_color]
    mov edi, [t_shadow]
    jmp text_out

; ---------------- hotbar block icon ----------------
; EAX=tile, EBX=x, EDX=y, ECX=scale, ESI=palette ptr (256 dwords). Clobbers all.
draw_tile_icon:
    pushad
    mov eax, [esp+28]               ; tile
    shl eax, 8
    add eax, tex_atlas
    mov [dti_tex], eax
    mov eax, [esp+16]               ; x
    mov [dti_x], eax
    mov eax, [esp+20]               ; y
    mov [dti_y], eax
    mov eax, [esp+24]               ; scale
    mov [dti_scale], eax
    mov eax, [esp+4]                ; palette
    mov [dti_pal], eax
    xor ebp, ebp                    ; ty 0..15
.ty:
    xor edi, edi                    ; tx 0..15
.tx:
    mov ecx, ebp
    shl ecx, 4
    add ecx, edi
    mov eax, [dti_tex]
    movzx eax, byte [eax + ecx]
    mov esi, [dti_pal]
    mov eax, [esi + eax*4]
    mov [dti_color], eax
    ; top-left dest addr
    mov ecx, [dti_scale]
    mov eax, ebp
    imul eax, ecx
    add eax, [dti_y]
    imul eax, eax, SCREEN_W
    mov ebx, edi
    imul ebx, ecx
    add ebx, [dti_x]
    add eax, ebx
    shl eax, 2
    add eax, [lfb_base]
    xor ebx, ebx                    ; dy
.dy:
    mov edx, eax
    mov ecx, [dti_scale]
.dx:
    mov esi, [dti_color]
    mov [edx], esi
    add edx, 4
    dec ecx
    jnz .dx
    add eax, SCREEN_W*4
    inc ebx
    cmp ebx, [dti_scale]
    jl .dy
    inc edi
    cmp edi, 16
    jl .tx
    inc ebp
    cmp ebp, 16
    jl .ty
    popad
    ret
