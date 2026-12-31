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

; ---------------- tile pattern functions ----------------
; input: EAX=px, EBX=py, ECX=random16 -> EAX=palette index (0..255)
p_grass_top:
    mov eax, ecx
    and eax, 7
    add eax, 6
    mov edx, ecx
    shr edx, 3
    and edx, 1
    add eax, edx
    ; leaf tufts and darker clumps
    mov edx, [tp_px]
    imul edx, edx, 5
    mov edi, ebx
    imul edi, edi, 3
    add edx, edi
    xor edx, ecx
    and edx, 31
    cmp edx, 1
    jne .n1
    mov eax, 15
.n1:
    cmp edx, 9
    jne .n2
    mov eax, 3
.n2:
    add eax, 32                     ; mat 2
    ret

p_grass_side:
    ; ragged turf fringe on top: depth 3..6 rows varies with column
    mov edx, [tp_px]
    imul edx, edx, 5
    add edx, 3
    and edx, 3
    add edx, 3
    shl edx, 4
    mov eax, ebx
    shl eax, 4
    add eax, 8
    cmp eax, edx
    jge .dirt
    mov eax, ecx
    and eax, 7
    add eax, 7
    mov edx, ecx
    shr edx, 4
    and edx, 1
    add eax, edx
    add eax, 32
    ret
.dirt:
    mov eax, ecx
    shr eax, 4
    and eax, 7
    add eax, 5
    mov edx, ecx
    and edx, 1
    add eax, edx
    ; occasional dark root / pebble in the dirt band
    mov edx, ecx
    shr edx, 8
    and edx, 15
    jnz .d_ok
    mov eax, 2
.d_ok:
    add eax, 16
    ret

p_dirt:
    mov eax, ecx
    shr eax, 3
    and eax, 7
    add eax, 5
    mov edx, ecx
    and edx, 1
    add eax, edx
    ; pebbles: rare light stone bit and dark crevice
    mov edx, [tp_px]
    imul edx, edx, 7
    mov edi, ebx
    shl edi, 1
    add edx, edi
    xor edx, ecx
    and edx, 31
    cmp edx, 2
    jne .d_n1
    mov eax, 14
.d_n1:
    cmp edx, 17
    jne .d_n2
    mov eax, 2
.d_n2:
    add eax, 16
    ret

p_stone:
    mov eax, ecx
    shr eax, 3
    and eax, 7
    add eax, 6
    test ecx, 7
    jnz .st_v
    mov eax, 4
.st_v:
    ; diagonal wavy crack line
    mov edx, [tp_px]
    mov edi, edx
    shl edi, 1
    add edx, edi                    ; px*3
    add edx, ebx
    and edx, 15
    jnz .st_s
    mov eax, 2
    ret
.st_s:
    ; bright mineral flecks
    mov edx, [tp_px]
    imul edx, edx, 5
    add edx, ebx
    xor edx, ecx
    and edx, 31
    cmp edx, 3
    jne .st_d
    mov eax, 15
.st_d:
    ret

p_cobble:
    mov eax, 0
    test ebx, 3
    jz .seam
    test eax, eax
    ; px check
    mov edx, [tp_px]
    test edx, 3
    jz .seam
    ; cell = (px>>2) + (py>>2)*4
    shr edx, 2
    mov eax, ebx
    shr eax, 2
    shl eax, 2
    add eax, edx
    imul eax, 5
    add eax, ecx
    and eax, 7
    add eax, 7
    ; highlight top-left of cell
    mov edx, [tp_px]
    and edx, 3
    cmp edx, 1
    jne .done
    mov edx, ebx
    and edx, 3
    cmp edx, 1
    jne .done
    add eax, 3
    cmp eax, 15
    jle .done
    mov eax, 15
.done:
    add eax, 128                    ; mat 8
    ret
.seam:
    mov eax, 128 + 3
    ret

p_sand:
    mov eax, ecx
    shr eax, 2
    and eax, 3
    mov edx, ecx
    shr edx, 6
    and edx, 3
    add eax, edx
    add eax, 9
    add eax, 80                     ; mat 5
    ret

p_wood_side:
    mov eax, [tp_px]
    imul eax, 3
    mov edx, ecx
    and edx, 7
    add eax, edx
    and eax, 7
    add eax, 5
    mov edx, ecx
    shr edx, 4
    and edx, 1
    add eax, edx
    ; deep bark groove every 16 px along a diagonal
    mov edx, [tp_px]
    imul edx, edx, 5
    add edx, ebx
    and edx, 15
    jnz .ws_n
    mov eax, 2
.ws_n:
    add eax, 48                     ; mat 3
    ret

p_wood_top:
    ; concentric growth rings from squared radial distance
    mov eax, [tp_px]
    sub eax, 7
    imul eax, eax
    mov edx, ebx
    sub edx, 7
    imul edx, edx
    add eax, edx                    ; dx^2 + dy^2 (0..98)
    shr eax, 3
    mov edx, ecx
    and edx, 1
    add eax, edx
    and eax, 7
    add eax, 6
    add eax, 48
    ret

p_leaves:
    mov eax, ecx
    shr eax, 2
    and eax, 7
    add eax, 4
    test ecx, 7
    jnz .n1
    mov eax, 2
.n1:
    mov edx, ecx
    and edx, 0x700
    cmp edx, 0x300
    jne .n2
    mov eax, 12
.n2:
    ; sunlit leaf sparkles and dark gaps
    mov edx, [tp_px]
    imul edx, edx, 3
    xor edx, ebx
    add edx, ecx
    and edx, 15
    jnz .lv_n1
    mov eax, 15
.lv_n1:
    cmp edx, 7
    jne .lv_n2
    mov eax, 1
.lv_n2:
    add eax, 64                     ; mat 4
    ret

p_planks:
    mov edx, ebx
    and edx, 3
    cmp edx, 3
    jne .wood
    mov eax, 112 + 4                ; dark seam
    ret
.wood:
    mov eax, ecx
    shr eax, 4
    and eax, 3
    add eax, 8
    mov edx, [tp_px]
    and edx, 7
    jnz .n1
    sub eax, 2
.n1:
    ; alternate board rows slightly lighter
    mov edx, ebx
    shr edx, 2
    and edx, 1
    add eax, edx
    ; staggered vertical board joint every 16 px
    mov edx, ebx
    shr edx, 2
    imul edx, edx, 5
    add edx, [tp_px]
    and edx, 15
    jnz .n2
    mov eax, 3
.n2:
    add eax, 112                    ; mat 7
    ret

p_water:
    mov eax, ecx
    shr eax, 3
    and eax, 3
    add eax, 7
    ; wave: (py + (px>>2)*2) & 3 == 0 -> +3
    mov edx, [tp_px]
    shr edx, 2
    shl edx, 1
    add edx, ebx
    and edx, 3
    jnz .nw
    add eax, 3
.nw:
    ; glints on crests
    mov edx, [tp_px]
    add edx, ebx
    add edx, ecx
    and edx, 15
    jnz .nspk
    mov eax, 15
.nspk:
    add eax, 96                     ; mat 6
    ret

p_bedrock:
    mov eax, ecx
    shr eax, 3
    and eax, 7
    add eax, 3
    mov edx, ecx
    shr edx, 6
    and edx, 3
    add eax, edx
    add eax, 144                    ; mat 9
    ret

p_snow:
    mov eax, ecx
    shr eax, 4
    and eax, 3
    add eax, 10
    mov edx, ecx
    shr edx, 2
    and edx, 1
    add eax, edx
    add eax, 160                    ; mat 10
    ret

p_brick:
    test ebx, 3
    jz .mortar
    mov eax, ebx
    shr eax, 2
    and eax, 1
    shl eax, 2
    add eax, [tp_px]
    and eax, 7
    jz .mortar
    mov eax, ecx
    and eax, 3
    add eax, 6
    mov edx, ebx
    and edx, 3
    cmp edx, 1
    jne .ok
    add eax, 2
.ok:
    ; per-brick brightness tint (checker of brick cells)
    mov edx, [tp_px]
    shr edx, 2
    mov edi, ebx
    shr edi, 2
    add edx, edi
    and edx, 1
    add eax, edx
    add eax, 176                    ; mat 11
    ret
.mortar:
    mov eax, 176 + 13
    ret

p_gold:
    mov eax, ecx
    and eax, 3
    add eax, 8
    mov edx, [tp_px]
    add edx, ebx
    and edx, 7
    cmp edx, 2
    jae .n
    add eax, 4
.n:
    cmp eax, 15
    jle .ok
    mov eax, 15
.ok:
    add eax, 192                    ; mat 12
    ret

p_diamond:
    mov eax, ecx
    and eax, 3
    add eax, 7
    mov edx, [tp_px]
    xor edx, ebx
    test edx, 4
    jnz .n
    add eax, 3
.n:
    test ecx, 15
    jnz .n2
    mov eax, 15
.n2:
    cmp eax, 15
    jle .ok
    mov eax, 15
.ok:
    add eax, 208                    ; mat 13
    ret

p_obsidian:
    mov eax, ecx
    shr eax, 3
    and eax, 7
    add eax, 7
    mov edx, ecx
    and edx, 7
    jnz .ok
    add eax, 3
.ok:
    mov edx, [tp_px]
    xor edx, ebx
    test edx, 3
    jnz .ok2
    add eax, 2
.ok2:
    and eax, 15
    add eax, 14 * 16
    ret

p_glow:
    mov eax, ecx
    shr eax, 2
    and eax, 3
    add eax, 11
    mov edx, [tp_px]
    add edx, ebx
    and edx, 7
    cmp edx, 2
    jae .n
    add eax, 2
.n:
    ; bright crystal sparkles
    mov edx, ecx
    and edx, 7
    jnz .nn
    mov eax, 15
.nn:
    cmp eax, 15
    jle .ok
    mov eax, 15
.ok:
    add eax, 15 * 16
    ret

p_ice:
    mov eax, ecx
    shr eax, 4
    and eax, 3
    add eax, 9
    mov edx, [tp_px]
    add edx, ebx
    and edx, 7
    jnz .n
    add eax, 4
.n:
    cmp eax, 15
    jle .ok
    mov eax, 15
.ok:
    add eax, 16 * 16
    ret

p_clay:
    mov eax, ebx
    shr eax, 2
    and eax, 3
    add eax, 8
    mov edx, ecx
    shr edx, 5
    and edx, 1
    add eax, edx
    add eax, 17 * 16
    ret

p_mossy:
    mov eax, ebx
    shr eax, 2
    shl eax, 2
    mov edx, [tp_px]
    shr edx, 2
    add eax, edx                    ; cobble cell 0..31
    mov edx, eax
    and edx, 7
    cmp edx, 3
    je .moss
    imul eax, eax, 5
    add eax, ecx
    and eax, 7
    add eax, 7
    mov edx, [tp_px]
    and edx, 3
    jz .cseam
    mov edx, ebx
    and edx, 3
    jnz .cok
.cseam:
    mov eax, 8 * 16 + 3
    ret
.cok:
    cmp eax, 15
    jle .ok
    mov eax, 15
.ok:
    add eax, 8 * 16
    ret
.moss:
    mov eax, ecx
    shr eax, 3
    and eax, 7
    add eax, 7
    add eax, 18 * 16
    ret

p_redwool:
    mov eax, [tp_px]
    shl eax, 1
    add eax, ebx
    add eax, ecx
    shr eax, 2
    and eax, 7
    add eax, 7
    mov edx, [tp_px]
    xor edx, ebx
    test edx, 2
    jnz .n
    add eax, 2
.n:
    ; 2x2 woven threads
    mov edx, [tp_px]
    shr edx, 1
    mov edi, ebx
    shr edi, 1
    add edx, edi
    and edx, 1
    add eax, edx
    cmp eax, 15
    jle .ok
    mov eax, 15
.ok:
    add eax, 19 * 16
    ret

p_bluewool:
    mov eax, [tp_px]
    shl eax, 1
    add eax, ebx
    add eax, ecx
    shr eax, 2
    and eax, 7
    add eax, 7
    mov edx, [tp_px]
    xor edx, ebx
    test edx, 2
    jnz .n
    add eax, 2
.n:
    ; 2x2 woven threads
    mov edx, [tp_px]
    shr edx, 1
    mov edi, ebx
    shr edi, 1
    add edx, edi
    and edx, 1
    add eax, edx
    cmp eax, 15
    jle .ok
    mov eax, 15
.ok:
    add eax, 20 * 16
    ret

p_pumpkin:
    mov eax, [tp_px]
    and eax, 3
    jz .rib
    and eax, 1
    add eax, 9
    jmp .sh
.rib:
    mov eax, 6
.sh:
    mov edx, ecx
    and edx, 1
    add eax, edx
    add eax, 21 * 16
    ret

p_pumpkin_top:
    mov eax, [tp_px]
    sub eax, 7
    iabs eax
    mov edx, ebx
    sub edx, 7
    iabs edx
    add eax, edx
    and eax, 7
    add eax, 7
    mov edx, ecx
    and edx, 1
    add eax, edx
    add eax, 21 * 16
    ret

p_books:
    cmp ebx, 2
    jl .plank
    cmp ebx, 14
    jge .plank
    cmp ebx, 7
    je .shelf
    cmp ebx, 8
    je .shelf
    cmp ebx, 5
    je .gold
    cmp ebx, 10
    je .gold
    mov eax, [tp_px]
    shr eax, 1
    mov edx, eax
    and edx, 3
    jz .m19
    cmp edx, 1
    je .m20
    cmp edx, 2
    je .m12
    mov eax, 23 * 16
    jmp .shade
.m19:
    mov eax, 19 * 16
    jmp .shade
.m20:
    mov eax, 20 * 16
    jmp .shade
.m12:
    mov eax, 12 * 16
.shade:
    mov edx, ecx
    and edx, 3
    add eax, edx
    add eax, 7
    ret
.plank:
    mov eax, ecx
    shr eax, 4
    and eax, 3
    add eax, 8
    add eax, 7 * 16
    ret
.shelf:
    mov eax, 7 * 16 + 3
    ret
.gold:
    mov eax, 12 * 16 + 13           ; gold band on book spines
    ret

p_lava:
    mov eax, ecx
    shr eax, 3
    and eax, 7
    add eax, 6
    mov edx, [tp_px]
    add edx, ebx
    and edx, 7
    cmp edx, 3
    jae .n
    add eax, 2
.n:
    cmp eax, 15
    jle .ok
    mov eax, 15
.ok:
    add eax, 24 * 16
    ret

tile_pat_tab:
    dd p_grass_top, p_grass_side, p_dirt, p_stone, p_cobble, p_sand
    dd p_wood_side, p_wood_top, p_leaves, p_planks, p_water, p_bedrock
    dd p_snow, p_brick, p_gold, p_diamond
    dd p_obsidian, p_glow, p_ice, p_clay, p_mossy, p_redwool
    dd p_bluewool, p_pumpkin, p_pumpkin_top, p_books, p_lava
    dd p_stone, p_stone, p_stone, p_stone, p_stone

; ---------------- atlas generation ----------------
build_atlas:
    pushad
    ; clear atlas
    mov edi, tex_atlas
    xor eax, eax
    mov ecx, NTILES * 256 / 4
    rep stosd
    mov dword [tp_tile], 0          ; tile 0..NTILES-1
.tile:
    mov dword [tp_rng], 0x12345
    mov eax, [tp_tile]
    add [tp_rng], eax
    mov eax, [tp_rng]
    imul eax, eax, 1664525
    add eax, 1013904223
    mov [tp_rng], eax
    mov esi, [tp_tile]
    shl esi, 8
    add esi, tex_atlas              ; dest tile base
    xor ebp, ebp                    ; py
.py:
    mov dword [tp_px], 0
.px:
    ; rng
    mov eax, [tp_rng]
    imul eax, 1664525
    add eax, 1013904223
    mov [tp_rng], eax
    shr eax, 8
    mov ecx, eax
    mov eax, [tp_px]
    mov ebx, ebp                    ; pattern functions use EBX = py
    mov edi, [tp_tile]
    mov edx, [tile_pat_tab + edi*4]
    push esi
    call edx                        ; EAX = mat*16 + shade (0..383)
    pop esi
    ; compact palette index: mat*10 + (shade*10>>4)  (0..239)
    mov edx, eax
    shr eax, 4                      ; mat
    and edx, 15                     ; shade
    imul eax, eax, NMAT_SHADES
    imul edx, edx, NMAT_SHADES
    shr edx, 4
    add eax, edx
    cmp eax, NMATS * NMAT_SHADES
    jb .ok
    xor eax, eax
.ok:
    mov [esi], al
    inc esi
    inc dword [tp_px]
    cmp dword [tp_px], 16
    jl .px
    inc ebp
    cmp ebp, 16
    jl .py
    inc dword [tp_tile]
    cmp dword [tp_tile], NTILES
    jl .tile
    popad
    ret
