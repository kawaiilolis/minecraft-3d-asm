; =====================================================================
;  MINECRAFT 3D ASM - procedural textures, palettes, sky gradient
; =====================================================================

; ---------------- base palette: 24 materials x 10 compact shades ----------------
; Pattern functions still return (mat*16 + shade) for readability; build_atlas
; remaps them to compact index (mat*10 + shade*10>>4) < 240.
build_base_pal:
    pushad
    xor ebx, ebx                    ; m 0..NMATS-1
.m:
    movzx eax, byte [mat_rgb + ebx*3]
    mov [bp_r], eax
    movzx eax, byte [mat_rgb + ebx*3 + 1]
    mov [bp_g], eax
    movzx eax, byte [mat_rgb + ebx*3 + 2]
    mov [bp_b], eax
    xor ecx, ecx                    ; s 0..NMAT_SHADES-1
.s:
    mov edi, 0x8000
    imul edi, ecx, 0x13B7
    add edi, 0x8000                 ; factor 0.5..1.22
    mov eax, [bp_r]
    imul eax, edi
    shr eax, 16
    cmp eax, 255
    jbe .r_ok
    mov eax, 255
.r_ok:
    mov esi, eax
    shl esi, 16
    mov eax, [bp_g]
    imul eax, edi
    shr eax, 16
    cmp eax, 255
    jbe .g_ok
    mov eax, 255
.g_ok:
    shl eax, 8
    or esi, eax
    mov eax, [bp_b]
    imul eax, edi
    shr eax, 16
    cmp eax, 255
    jbe .b_ok
    mov eax, 255
.b_ok:
    or esi, eax
    mov eax, ebx
    imul eax, eax, NMAT_SHADES
    add eax, ecx
    mov [base_pal + eax*4], esi
    inc ecx
    cmp ecx, NMAT_SHADES
    jl .s
    inc ebx
    cmp ebx, NMATS
    jl .m
    popad
    ret

; ---------------- fog / shade palettes ----------------
; EAX = fog color 0x00RRGGBB. Builds 6 dirs x 8 fog levels x 256 entries.
build_fog_pal:
    pushad
    mov [fp_fog], eax
    mov [cur_fog], eax
    xor ebx, ebx                    ; dir 0..5
.dir:
    xor ebp, ebp                    ; level 0..7
.lvl:
    mov eax, [fp_fog]
    shr eax, 16
    and eax, 255
    mov [fp_fr], eax
    mov eax, [fp_fog]
    shr eax, 8
    and eax, 255
    mov [fp_fg], eax
    mov eax, [fp_fog]
    and eax, 255
    mov [fp_fb], eax
    ; dest = fog_pal + (dir*8 + level)*1024
    mov edi, ebx
    shl edi, 3
    add edi, ebp
    shl edi, 10
    add edi, fog_pal
    ; shade factor
    mov esi, [face_shade32 + ebx*4]
    mov [fp_bs], esi
    mov ecx, [fog_w + ebp*4]
    mov [fp_w], ecx
    xor ecx, ecx                    ; idx 0..255
.idx:
    mov eax, [base_pal + ecx*4]
    ; r
    mov edx, eax
    shr edx, 16
    and edx, 255
    imul edx, [fp_bs]
    shr edx, 16                     ; shaded r
    mov eax, [fp_fr]
    sub eax, edx
    imul eax, [fp_w]
    sar eax, 16
    add edx, eax
    cmp edx, 255
    jbe .r_ok
    mov edx, 255
.r_ok:
    shl edx, 16
    mov [fp_out], edx
    ; g
    mov eax, [base_pal + ecx*4]
    shr eax, 8
    and eax, 255
    imul eax, [fp_bs]
    shr eax, 16
    mov edx, [fp_fg]
    sub edx, eax
    imul edx, [fp_w]
    sar edx, 16
    add eax, edx
    cmp eax, 255
    jbe .g_ok
    mov eax, 255
.g_ok:
    shl eax, 8
    or [fp_out], eax
    ; b
    mov eax, [base_pal + ecx*4]
    and eax, 255
    imul eax, [fp_bs]
    shr eax, 16
    mov edx, [fp_fb]
    sub edx, eax
    imul edx, [fp_w]
    sar edx, 16
    add eax, edx
    cmp eax, 255
    jbe .b_ok
    mov eax, 255
.b_ok:
    or [fp_out], eax
    mov eax, [fp_out]
    mov [edi + ecx*4], eax
    inc ecx
    cmp ecx, 256
    jl .idx
    ; ---- expand this palette row into the render LUT: NTILES tiles x 256 texels ----
    mov edx, ebx
    shl edx, 3
    add edx, ebp
    shl edx, 15                     ; NTILES*256 entries * 4 bytes = 32768 per palette row
    add edx, lut_pal
    xor eax, eax
.lut_i:
    movzx ecx, byte [tex_atlas + eax]
    mov ecx, [edi + ecx*4]
    mov [edx + eax*4], ecx
    inc eax
    cmp eax, NTILES * 256
    jl .lut_i
    inc ebp
    cmp ebp, 8
    jl .lvl
    inc ebx
    cmp ebx, 6
    jl .dir
    popad
    ret

; ---------------- sky gradient ----------------
build_sky_grad:
    pushad
    mov [sg_top], dword COL_SKY_TOP
    mov [sg_hor], dword COL_SKY_HORIZ
    xor ebx, ebx                    ; y
.row:
    mov eax, ebx
    imul eax, 65536
    mov ecx, 220
    xor edx, edx
    div ecx
    cmp eax, 65536
    jbe .tok
    mov eax, 65536
.tok:
    mov [sg_t], eax
    ; r
    mov eax, [sg_top]
    shr eax, 16
    and eax, 255
    mov ecx, [sg_hor]
    shr ecx, 16
    and ecx, 255
    sub ecx, eax
    imul ecx, [sg_t]
    sar ecx, 16
    add eax, ecx
    shl eax, 16
    mov [sg_out], eax
    ; g
    mov eax, [sg_top]
    shr eax, 8
    and eax, 255
    mov ecx, [sg_hor]
    shr ecx, 8
    and ecx, 255
    sub ecx, eax
    imul ecx, [sg_t]
    sar ecx, 16
    add eax, ecx
    shl eax, 8
    or [sg_out], eax
    ; b
    mov eax, [sg_top]
    and eax, 255
    mov ecx, [sg_hor]
    and ecx, 255
    sub ecx, eax
    imul ecx, [sg_t]
    sar ecx, 16
    add eax, ecx
    or [sg_out], eax
    mov eax, [sg_out]
    mov [sky_grad + ebx*4], eax
    inc ebx
    cmp ebx, RENDER_H
    jl .row
    popad
    ret

; ---------------- atlas generation ----------------
; All 27 block tiles come from the static 16x16 maps in texmaps.inc
; (classic-style pixel art; each byte is already a compact palette index).
; The remaining tile slots (27..31, item icon tiles) stay zero: item icons
; are drawn from the separate item_icons table by draw_item_icon.
build_atlas:
    pushad
    mov esi, tex_maps
    mov edi, tex_atlas
    mov ecx, TEX_MAPS_N * 256 / 4
    rep movsd
    xor eax, eax
    mov ecx, (NTILES - TEX_MAPS_N) * 256 / 4
    rep stosd
    popad
    ret
