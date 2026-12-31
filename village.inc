; =====================================================================
;  MINECRAFT 3D ASM - caves, lava pools, village generator (round 5)
; =====================================================================
CAVE_LO     equ 100
CAVE_HI     equ 156
LAVA_Y      equ 7                    ; cave cells at y <= LAVA_Y fill with lava

; ---------------- smoothstep table: sm_tab[f] = t*t*(768-2t)>>16, t=32f ----------------
init_sm_tab:
    pushad
    xor ecx, ecx
.lp:
    mov eax, ecx
    shl eax, 5
    mov edx, eax
    imul edx, eax
    mov esi, 768
    sub esi, eax
    sub esi, eax
    imul edx, esi
    shr edx, 16
    mov [sm_tab + ecx*2], dx
    inc ecx
    cmp ecx, 8
    jl .lp
    popad
    ret

; ---------------- cave lattice: 32 x 9 x 32 bytes (value noise cell 8) ----------------
init_cave_lat:
    pushad
    xor ebp, ebp                    ; yl 0..8
    mov edi, cave_lat
.yl:
    mov dword [cv_zc], 0
.zl:
    mov dword [cv_xc], 0
.xl:
    mov eax, [cv_xc]
    shl eax, 3
    mov ebx, ebp
    shl ebx, 3
    mov ecx, [cv_zc]
    shl ecx, 3
    call hash3
    and eax, 0xFF
    mov [edi], al
    inc edi
    inc dword [cv_xc]
    cmp dword [cv_xc], 32
    jl .xl
    inc dword [cv_zc]
    cmp dword [cv_zc], 32
    jl .zl
    inc ebp
    cmp ebp, 9
    jl .yl
    popad
    ret

; ---------------- carve caves in current column ([gw_x],[gw_z],[gw_h],[gw_base]) ----------------
gen_caves:
    pushad
    mov eax, [gw_h]
    sub eax, 6
    mov [gc_ytop], eax
    cmp eax, 3
    jl .ret
    cmp eax, 55
    jle .top_ok
    mov dword [gc_ytop], 55
.top_ok:
    mov eax, [gw_x]
    shr eax, 3
    mov [gc_ix], eax
    mov eax, [gw_z]
    shr eax, 3
    mov [gc_iz], eax
    mov eax, [gw_x]
    and eax, 7
    movzx eax, word [sm_tab + eax*2]
    mov [gc_wx], eax
    mov eax, [gw_z]
    and eax, 7
    movzx eax, word [sm_tab + eax*2]
    mov [gc_wz], eax
    mov dword [gc_iy], -1
    mov dword [gc_y], 3
.yloop:
    mov eax, [gc_y]
    cmp eax, [gc_ytop]
    jg .ret
    mov ecx, eax
    shr ecx, 3
    cmp ecx, [gc_iy]
    je .cached
    mov [gc_iy], ecx
    ; base idx = ((iy*32 + iz)*32 + ix)
    mov edx, ecx
    shl edx, 5
    add edx, [gc_iz]
    shl edx, 5
    add edx, [gc_ix]
    ; layer iy, iz: xa = lerp(L[0], L[1], wx); xb = lerp(L[32], L[33], wx)
    movzx esi, byte [cave_lat + edx]
    movzx edi, byte [cave_lat + edx + 1]
    mov ebx, edi
    sub ebx, esi
    imul ebx, [gc_wx]
    sar ebx, 8
    add esi, ebx
    mov [gc_xa], esi
    movzx esi, byte [cave_lat + edx + 32]
    movzx edi, byte [cave_lat + edx + 33]
    mov ebx, edi
    sub ebx, esi
    imul ebx, [gc_wx]
    sar ebx, 8
    add esi, ebx
    mov [gc_xb], esi
    ; layer iy+1 (+1024)
    movzx esi, byte [cave_lat + edx + 1024]
    movzx edi, byte [cave_lat + edx + 1025]
    mov ebx, edi
    sub ebx, esi
    imul ebx, [gc_wx]
    sar ebx, 8
    add esi, ebx
    mov [gc_xc], esi
    movzx esi, byte [cave_lat + edx + 1056]
    movzx edi, byte [cave_lat + edx + 1057]
    mov ebx, edi
    sub ebx, esi
    imul ebx, [gc_wx]
    sar ebx, 8
    add esi, ebx
    mov [gc_xd], esi
.cached:
    mov eax, [gc_y]
    and eax, 7
    movzx eax, word [sm_tab + eax*2]        ; wy
    mov esi, [gc_xb]
    sub esi, [gc_xa]
    imul esi, [gc_wz]
    sar esi, 8
    add esi, [gc_xa]                        ; top
    mov edx, [gc_xd]
    sub edx, [gc_xc]
    imul edx, [gc_wz]
    sar edx, 8
    add edx, [gc_xc]                        ; bottom
    sub edx, esi
    imul edx, eax
    sar edx, 8
    add edx, esi                            ; v 0..255
    cmp edx, CAVE_LO
    jl .next
    cmp edx, CAVE_HI
    jg .next
    mov eax, [gw_base]
    add eax, [gc_y]
    cmp byte [world + eax], BLK_STONE
    jne .next
    xor edx, edx
    cmp dword [gc_y], LAVA_Y
    jg .put
    mov edx, BLK_LAVA
.put:
    mov [world + eax], dl
.next:
    inc dword [gc_y]
    jmp .yloop
.ret:
    popad
    ret

; =====================================================================
;  VILLAGE
; =====================================================================
; candidate centers relative to map center (128,128)
vil_cand:
    db   0, -30,   30,   0,    0,  30,  -30,   0
    db  30, -30,  -30, -30,   30,  30,  -30,  30
    db   0, -52,   52,   0,    0,  52,  -52,   0
    db  52, -52,  -52, -52,   52,  52,  -52,  52
VIL_NCAND   equ 16

; vil_col_top: EAX=x, ECX=z -> EAX = grass top y or -1
vil_col_top:
    push ebx
    push esi
    push edx
    mov esi, ecx
    shl esi, WORLD_XS
    add esi, eax
    imul esi, esi, WORLD_Y
    mov ebx, WORLD_Y - 1
.lp:
    movzx edx, byte [world + esi + ebx]
    test edx, edx
    jnz .found
    dec ebx
    jns .lp
    mov eax, -1
    jmp .out
.found:
    cmp edx, BLK_GRASS
    jne .no
    mov eax, ebx
    jmp .out
.no:
    mov eax, -1
.out:
    pop edx
    pop esi
    pop ebx
    ret

; vil_sample: EAX=dx, ECX=dz (offset from center candidate) -> checks grass top within H+-5
; in: [vil_h], [vil_cx],[vil_cz]. out: EAX=1 ok, 0 bad
vil_sample:
    push ebx
    push ecx
    push edx
    add eax, [vil_cx]
    add ecx, [vil_cz]
    call vil_col_top
    test eax, eax
    js .bad
    mov edx, eax
    sub edx, [vil_h]
    jl .neg
    cmp edx, 5
    jg .bad
    jmp .ok
.neg:
    neg edx
    cmp edx, 5
    jg .bad
.ok:
    mov eax, 1
    jmp .out
.bad:
    xor eax, eax
.out:
    pop edx
    pop ecx
    pop ebx
    ret

; gen_village: choose a dry site near map center, build village
gen_village:
    pushad
    xor ebp, ebp
.cand:
    cmp ebp, VIL_NCAND
    jge .fallback
    mov eax, ebp
    shl eax, 1
    movsx ecx, byte [vil_cand + eax + 1]
    add ecx, 128
    mov [vil_cz], ecx
    movsx eax, byte [vil_cand + eax]
    add eax, 128
    mov [vil_cx], eax
    ; center must be grass top in [SEA_Y+2, 34]
    call vil_col_top
    cmp eax, SEA_Y + 2
    jl .cand_next
    cmp eax, 34
    jg .cand_next
    mov [vil_h], eax
    ; sample 8 boundary points
    mov dword [vs_i], 0
.samples:
    mov eax, [vs_i]
    mov edx, eax
    shl edx, 1
    movsx eax, byte [vil_edge + edx]
    movsx ecx, byte [vil_edge + edx + 1]
    call vil_sample
    test eax, eax
    jz .cand_next
    inc dword [vs_i]
    cmp dword [vs_i], 8
    jl .samples
    ; accept
    mov eax, [vil_cx]
    sub eax, 19
    mov [vil_x0], eax
    add eax, 38
    mov [vil_x1], eax
    mov eax, [vil_cz]
    sub eax, 19
    mov [vil_z0], eax
    add eax, 38
    mov [vil_z1], eax
    call vil_build
    popad
    ret
.cand_next:
    inc ebp
    jmp .cand
.fallback:
    mov dword [vil_cx], 128
    mov dword [vil_cz], 128
    mov eax, 128
    mov ecx, 128
    call vil_col_top
    cmp eax, SEA_Y + 3
    jge .fb_ok
    mov eax, SEA_Y + 3
.fb_ok:
    cmp eax, 34
    jle .fb_h
    mov eax, 34
.fb_h:
    mov [vil_h], eax
    mov dword [vil_x0], 128 - 19
    mov dword [vil_x1], 128 + 19
    mov dword [vil_z0], 128 - 19
    mov dword [vil_z1], 128 + 19
    call vil_build
    popad
    ret

vil_edge:
    db -19, -19,  19, -19,  -19,  19,  19,  19
    db -19,   0,  19,   0,    0, -19,   0,  19

; ---------------- build village inside [vil_x0..vil_x1] x [vil_z0..vil_z1] ----------------
vil_build:
    pushad
    ; ---- flatten ----
    mov eax, [vil_z0]
    mov [vil_tz], eax
.fz:
    mov eax, [vil_tx]
    mov eax, [vil_x0]
    mov [vil_tx], eax
.fx:
    ; clear above H up to H+20
    mov ebx, [vil_h]
    inc ebx
    mov ebp, ebx
    add ebp, 20
    cmp ebp, WORLD_Y
    jl .clr_ok
    mov ebp, WORLD_Y - 1
.clr_ok:
    mov eax, [vil_tx]
    mov ecx, [vil_tz]
    mov edx, 0
    call set_block
    inc ebx
    cmp ebx, ebp
    jle .clr_ok
    ; fill H-8 .. H
    mov ebx, [vil_h]
    sub ebx, 8
    cmp ebx, 1
    jge .fill_ok
    mov ebx, 1
.fill_ok:
    mov ebp, [vil_h]
.fill_lp:
    mov eax, [vil_tx]
    mov ecx, [vil_tz]
    mov edx, BLK_STONE
    mov esi, [vil_h]
    sub esi, ebx
    cmp esi, 3
    jle .fill_dirt
    jmp .fill_set
.fill_dirt:
    mov edx, BLK_DIRT
.fill_set:
    cmp ebx, [vil_h]
    jne .fill_go
    mov edx, BLK_GRASS
.fill_go:
    call set_block
    inc ebx
    cmp ebx, ebp
    jle .fill_lp
    inc dword [vil_tx]
    mov eax, [vil_tx]
    cmp eax, [vil_x1]
    jle .fx
    inc dword [vil_tz]
    mov eax, [vil_tz]
    cmp eax, [vil_z1]
    jle .fz

    ; ---- cross paths (cobble, 3 wide) ----
    mov dword [vil_i], -19
.p1:
    mov dword [vil_w], -1
.p1w:
    mov eax, [vil_cx]
    add eax, [vil_i]
    mov ecx, [vil_cz]
    add ecx, [vil_w]
    mov ebx, [vil_h]
    mov edx, BLK_COBBLE
    call set_block
    mov eax, [vil_cx]
    add eax, [vil_w]
    mov ecx, [vil_cz]
    add ecx, [vil_i]
    mov ebx, [vil_h]
    mov edx, BLK_COBBLE
    call set_block
    inc dword [vil_w]
    cmp dword [vil_w], 1
    jle .p1w
    inc dword [vil_i]
    cmp dword [vil_i], 19
    jle .p1

    ; ---- 4 houses ----
    mov dword [vil_hi], 0
.house:
    mov eax, [vil_hi]
    and eax, 1
    shl eax, 1
    sub eax, 1
    imul eax, eax, 11
    add eax, [vil_cx]
    mov [vil_hx], eax               ; hx
    mov eax, [vil_hi]
    and eax, 2
    imul eax, eax, 10
    sub eax, 10
    add eax, [vil_cz]
    mov [vil_hz], eax               ; hz (+-10: four quadrants around the cross path)
    ; door side: +3 if hz < vil_cz else -3
    mov eax, 3
    mov ecx, [vil_hz]
    cmp ecx, [vil_cz]
    jl .door_ok
    mov eax, -3
.door_ok:
    mov [vil_door], eax
    ; loop lx -5..5, lz -4..4 (roof overhang), inner features separately
    mov dword [vil_lx], -5
.hlx:
    mov dword [vil_lz], -4
.hlz:
    ; roof y=H+5
    mov eax, [vil_lx]
    iabs eax
    cmp eax, 5
    jg .h_skip_roof1
    mov eax, [vil_lz]
    iabs eax
    cmp eax, 4
    jg .h_skip_roof1
    ; inner (|lx|<=3 && |lz|<=2) -> BRICK else WOOD
    mov eax, [vil_lx]
    iabs eax
    cmp eax, 3
    jg .roof_trim
    mov eax, [vil_lz]
    iabs eax
    cmp eax, 2
    jg .roof_trim
    mov edx, BLK_BRICK
    jmp .roof_set
.roof_trim:
    mov edx, BLK_WOOD
.roof_set:
    mov eax, [vil_hx]
    add eax, [vil_lx]
    mov ecx, [vil_hz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    add ebx, 5
    call set_block
.h_skip_roof1:
    ; upper roof y=H+6 inner only
    mov eax, [vil_lx]
    iabs eax
    cmp eax, 3
    jg .h_skip_roof2
    mov eax, [vil_lz]
    iabs eax
    cmp eax, 2
    jg .h_skip_roof2
    mov eax, [vil_hx]
    add eax, [vil_lx]
    mov ecx, [vil_hz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    add ebx, 6
    mov edx, BLK_BRICK
    call set_block
.h_skip_roof2:
    ; footprint |lx|<=4 && |lz|<=3
    mov eax, [vil_lx]
    iabs eax
    cmp eax, 4
    jg .h_next
    mov eax, [vil_lz]
    iabs eax
    cmp eax, 3
    jg .h_next
    ; floor at H (interior |lx|<=3 && |lz|<=2) PLANKS
    mov eax, [vil_lx]
    iabs eax
    cmp eax, 3
    jg .h_nofloor
    mov eax, [vil_lz]
    iabs eax
    cmp eax, 2
    jg .h_nofloor
    mov eax, [vil_hx]
    add eax, [vil_lx]
    mov ecx, [vil_hz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    mov edx, BLK_PLANKS
    call set_block
    ; furniture: BOOKS at (-2, -door/3)
    cmp dword [vil_lx], -2
    jne .h_nofloor
    mov eax, [vil_door]
    mov ecx, 3
    cdq
    idiv ecx
    neg eax
    cmp [vil_lz], eax
    jne .h_nofloor
    mov eax, [vil_hx]
    add eax, [vil_lx]
    mov ecx, [vil_hz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    inc ebx
    mov edx, BLK_BOOKS
    call set_block
.h_nofloor:
    ; walls: perimeter
    mov ebp, [vil_lx]
    iabs ebp
    cmp ebp, 4
    je .is_wall
    mov ebp, [vil_lz]
    iabs ebp
    cmp ebp, 3
    jne .h_next
.is_wall:
    mov dword [vil_wy], 1
.wall_y:
    mov eax, [vil_lx]
    iabs eax
    cmp eax, 4
    jne .not_corner
    mov eax, [vil_lz]
    iabs eax
    cmp eax, 3
    jne .not_corner
    mov edx, BLK_WOOD
    jmp .wall_kind
.not_corner:
    mov edx, BLK_PLANKS
    ; door: lx==0 && lz==door && wy<=2 -> air
    cmp dword [vil_lx], 0
    jne .no_door
    mov eax, [vil_door]
    cmp [vil_lz], eax
    jne .no_door
    cmp dword [vil_wy], 2
    jg .no_door
    xor edx, edx
    jmp .wall_kind
.no_door:
    cmp dword [vil_wy], 2
    jne .wall_kind
    ; window: long wall (|lz|==3) at lx=+-2; short wall (|lx|==4) at lz==0
    ; (no iabs here: it clobbers EDX which holds the block id)
    mov ebp, [vil_lz]
    mov eax, ebp
    sar eax, 31
    xor ebp, eax
    sub ebp, eax
    cmp ebp, 3
    jne .win_short
    mov ebp, [vil_lx]
    mov eax, ebp
    sar eax, 31
    xor ebp, eax
    sub ebp, eax
    cmp ebp, 2
    jne .wall_kind
    mov edx, BLK_GLOW
    jmp .wall_kind
.win_short:
    mov ebp, [vil_lx]
    mov eax, ebp
    sar eax, 31
    xor ebp, eax
    sub ebp, eax
    cmp ebp, 4
    jne .wall_kind
    cmp dword [vil_lz], 0
    jne .wall_kind
    mov edx, BLK_GLOW
.wall_kind:
    mov eax, [vil_hx]
    add eax, [vil_lx]
    mov ecx, [vil_hz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    add ebx, [vil_wy]
    call set_block
    inc dword [vil_wy]
    cmp dword [vil_wy], 4
    jle .wall_y
.h_next:
    inc dword [vil_lz]
    cmp dword [vil_lz], 4
    jle .hlz
    inc dword [vil_lx]
    cmp dword [vil_lx], 5
    jle .hlx
    inc dword [vil_hi]
    cmp dword [vil_hi], 4
    jl .house

    ; ---- well at center: 3x3 ----
    mov dword [vil_lx], -1
.wlx:
    mov dword [vil_lz], -1
.wlz:
    ; y=H: center water else cobble
    mov edx, BLK_COBBLE
    mov eax, [vil_lx]
    or eax, [vil_lz]
    jnz .w_h
    mov edx, BLK_WATER
.w_h:
    mov eax, [vil_cx]
    add eax, [vil_lx]
    mov ecx, [vil_cz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    call set_block
    ; y=H+1, H+2: ring cobble, center air
    mov edx, 0
    mov eax, [vil_lx]
    or eax, [vil_lz]
    jz .w_r1
    mov edx, BLK_COBBLE
.w_r1:
    mov eax, [vil_cx]
    add eax, [vil_lx]
    mov ecx, [vil_cz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    inc ebx
    call set_block
    mov eax, [vil_cx]
    add eax, [vil_lx]
    mov ecx, [vil_cz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    add ebx, 2
    call set_block
    ; corners: posts at H+3, H+4
    mov eax, [vil_lx]
    iabs eax
    cmp eax, 1
    jne .w_nopost
    mov eax, [vil_lz]
    iabs eax
    cmp eax, 1
    jne .w_nopost
    mov eax, [vil_cx]
    add eax, [vil_lx]
    mov ecx, [vil_cz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    add ebx, 3
    mov edx, BLK_WOOD
    call set_block
    mov eax, [vil_cx]
    add eax, [vil_lx]
    mov ecx, [vil_cz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    add ebx, 4
    mov edx, BLK_WOOD
    call set_block
.w_nopost:
    ; roof H+5 3x3 brick
    mov eax, [vil_cx]
    add eax, [vil_lx]
    mov ecx, [vil_cz]
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    add ebx, 5
    mov edx, BLK_BRICK
    call set_block
    inc dword [vil_lz]
    cmp dword [vil_lz], 1
    jle .wlz
    inc dword [vil_lx]
    cmp dword [vil_lx], 1
    jle .wlx

    ; ---- farm at (cx, cz+13): 9x5 ----
    mov dword [vil_lx], -4
.flx:
    mov dword [vil_lz], -2
.flz:
    mov eax, [vil_cx]
    add eax, [vil_lx]
    mov ecx, [vil_cz]
    add ecx, 13
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    ; rim lz=+-2 -> WOOD
    cmp dword [vil_lz], -2
    je .farm_wood
    cmp dword [vil_lz], 2
    je .farm_wood
    cmp dword [vil_lz], 0
    jne .farm_dirt
    mov edx, BLK_WATER
    call set_block
    jmp .farm_next
.farm_dirt:
    mov edx, BLK_DIRT
    call set_block
    ; crop at H+1
    mov eax, [vil_cx]
    add eax, [vil_lx]
    mov ecx, [vil_cz]
    add ecx, 13
    add ecx, [vil_lz]
    mov ebx, [vil_h]
    inc ebx
    mov edx, BLK_LEAVES
    call set_block
    jmp .farm_next
.farm_wood:
    mov edx, BLK_WOOD
    call set_block
.farm_next:
    inc dword [vil_lz]
    cmp dword [vil_lz], 2
    jle .flz
    inc dword [vil_lx]
    cmp dword [vil_lx], 4
    jle .flx
    popad
    ret
