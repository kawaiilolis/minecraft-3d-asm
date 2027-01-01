; =====================================================================
;  MINECRAFT 3D ASM - world: hashing, value noise, terrain, faces
; =====================================================================

; ---------------- block access ----------------
; get_block: EAX=x, EBX=y, ECX=z -> AL=block (0 if out of bounds). Clobbers EDX.
get_block:
    test eax, eax
    js .zero
    cmp eax, WORLD_X
    jge .zero
    test ebx, ebx
    js .zero
    cmp ebx, WORLD_Y
    jge .zero
    test ecx, ecx
    js .zero
    cmp ecx, WORLD_Z
    jge .zero
    mov edx, ecx
    imul edx, edx, WORLD_X * WORLD_Y
    imul eax, eax, WORLD_Y
    add edx, eax
    add edx, ebx
    movzx eax, byte [world + edx]
    ret
.zero:
    xor eax, eax
    ret

; set_block: EAX=x, EBX=y, ECX=z, EDX=block. Clobbers EAX,ESI.
set_block:
    test eax, eax
    js .done
    cmp eax, WORLD_X
    jge .done
    test ebx, ebx
    js .done
    cmp ebx, WORLD_Y
    jge .done
    test ecx, ecx
    js .done
    cmp ecx, WORLD_Z
    jge .done
    mov esi, ecx
    imul esi, esi, WORLD_X * WORLD_Y
    imul eax, eax, WORLD_Y
    add esi, eax
    add esi, ebx
    mov [world + esi], dl
.done:
    ret

; ---------------- hash ----------------
; hash2: EAX=x, ECX=z -> EAX = 16-bit hash (uses [seed])
hash2:
    imul eax, eax, 374761393
    imul ecx, ecx, 668265263
    add eax, ecx
    add eax, [seed]
    mov ecx, eax
    shr ecx, 13
    xor eax, ecx
    imul eax, eax, 1274126177
    mov ecx, eax
    shr ecx, 16
    xor eax, ecx
    and eax, 0xFFFF
    ret

; hash3: EAX=x, EBX=y, ECX=z -> EAX = 16-bit hash
hash3:
    imul eax, eax, 374761393
    imul ecx, ecx, 668265263
    add eax, ecx
    imul ebx, ebx, 2246822519
    add eax, ebx
    add eax, [seed]
    mov ecx, eax
    shr ecx, 13
    xor eax, ecx
    imul eax, eax, 1274126177
    mov ecx, eax
    shr ecx, 16
    xor eax, ecx
    and eax, 0xFFFF
    ret

; ---------------- value noise ----------------
; noise2: EAX = x (8.8 fixed grid), ECX = z (8.8 fixed grid) -> EAX 0..65535
noise2:
    push ebx
    push esi
    push edi
    push ebp
    mov [nz_x], eax
    mov [nz_z], ecx
    ; ix, iz, fx, fz
    sar eax, 8
    mov [nz_ix], eax
    mov eax, [nz_x]
    and eax, 255
    mov [nz_fx], eax
    mov eax, [nz_z]
    sar eax, 8
    mov [nz_iz], eax
    mov eax, [nz_z]
    and eax, 255
    mov [nz_fz], eax
    ; smoothstep: f = f*f*(3*256-2*f) >> 16  (range 0..255 -> 0..255)
    mov eax, [nz_fx]
    imul eax, eax
    mov ecx, [nz_fx]
    imul ecx, ecx, 2
    mov edx, 768
    sub edx, ecx
    imul eax, edx
    shr eax, 16
    mov [nz_fx], eax
    mov eax, [nz_fz]
    imul eax, eax
    mov ecx, [nz_fz]
    imul ecx, ecx, 2
    mov edx, 768
    sub edx, ecx
    imul eax, edx
    shr eax, 16
    mov [nz_fz], eax

    ; v00 = hash2(ix, iz)
    mov eax, [nz_ix]
    mov ecx, [nz_iz]
    call hash2
    mov [nz_v00], eax
    mov eax, [nz_ix]
    inc eax
    mov ecx, [nz_iz]
    call hash2
    mov [nz_v10], eax
    mov eax, [nz_ix]
    mov ecx, [nz_iz]
    inc ecx
    call hash2
    mov [nz_v01], eax
    mov eax, [nz_ix]
    inc eax
    mov ecx, [nz_iz]
    inc ecx
    call hash2
    mov [nz_v11], eax

    ; v0 = v00 + (v10-v00)*fx>>8 ; v1 = v01 + (v11-v01)*fx>>8
    mov eax, [nz_v10]
    sub eax, [nz_v00]
    imul eax, [nz_fx]
    sar eax, 8
    add eax, [nz_v00]
    mov [nz_v0], eax
    mov eax, [nz_v11]
    sub eax, [nz_v01]
    imul eax, [nz_fx]
    sar eax, 8
    add eax, [nz_v01]
    sub eax, [nz_v0]
    imul eax, [nz_fz]
    sar eax, 8
    add eax, [nz_v0]
    ; clamp 0..65535
    test eax, eax
    jns .p
    xor eax, eax
.p:
    cmp eax, 65535
    jle .ok
    mov eax, 65535
.ok:
    pop ebp
    pop edi
    pop esi
    pop ebx
    ret

; ---------------- terrain generation ----------------
generate_world:
    pushad
    ; clear world
    mov edi, world
    xor eax, eax
    mov ecx, WORLD_SIZE / 4
    rep stosd
    ; new random seed from tick / frame counter
    mov eax, [ticks]
    imul eax, 2654435761
    xor eax, [gen_counter]
    inc dword [gen_counter]
    add eax, 0x9E3779B9
    and eax, 0x7FFFFFFF
    or eax, 1
    mov [seed], eax

    call init_sm_tab
    call init_cave_lat
    mov dword [vil_x0], 1           ; mark: no village yet
    mov dword [vil_x1], 0
    mov dword [vil_z0], 1
    mov dword [vil_z1], 0

    mov dword [gw_z], 0
.z:
    mov dword [gw_x], 0
.x:
    call gen_column
    inc dword [gw_x]
    cmp dword [gw_x], WORLD_X
    jl .x
    inc dword [gw_z]
    cmp dword [gw_z], WORLD_Z
    jl .z

    ; village pass (flatten + build), then trees
    call gen_village

    ; trees pass
    mov dword [gw_z], 0
.tz:
    mov dword [gw_x], 0
.tx:
    call gen_tree
    inc dword [gw_x]
    cmp dword [gw_x], WORLD_X
    jl .tx
    inc dword [gw_z]
    cmp dword [gw_z], WORLD_Z
    jl .tz
    popad
    ret

; column at [gw_x],[gw_z]: compute height -> [gw_h], fill blocks
gen_column:
    ; n1 = noise(x*16, z*16)   (feature size ~16 blocks)
    mov eax, [gw_x]
    shl eax, 4
    mov ecx, [gw_z]
    shl ecx, 4
    call noise2
    mov [gw_h], eax                 ; store n1 raw
    ; n2 = noise(x*32, z*32)
    mov eax, [gw_x]
    shl eax, 5
    mov ecx, [gw_z]
    shl ecx, 5
    call noise2
    mov [gw_n2], eax
    ; n3 = noise(x*64, z*64)
    mov eax, [gw_x]
    shl eax, 6
    mov ecx, [gw_z]
    shl ecx, 6
    call noise2
    mov [gw_n3], eax
    ; height = 14 + n1*13>>16 + n2*5>>16 + n3*2>>16
    mov eax, [gw_h]
    imul eax, 13
    shr eax, 16
    add eax, 14
    mov ecx, [gw_n2]
    imul ecx, 5
    shr ecx, 16
    add eax, ecx
    mov ecx, [gw_n3]
    imul ecx, 2
    shr ecx, 16
    add eax, ecx
    ; mountain bump
    cmp eax, 26
    jle .no_bump
    mov ecx, eax
    sub ecx, 26
    imul ecx, ecx, 5
    sar ecx, 2
    add eax, ecx
.no_bump:
    cmp eax, WORLD_Y - 5
    jle .cap_ok
    mov eax, WORLD_Y - 5
.cap_ok:
    mov [gw_h], eax

    ; per-column ore RNG seed (fast replacement for hash3 per block)
    push eax
    mov eax, [gw_x]
    mov ecx, [gw_z]
    call hash2
    or eax, 1
    mov [gw_rng], eax
    pop eax

    ; base index = (z*WORLD_X + x)*WORLD_Y
    mov eax, [gw_z]
    shl eax, WORLD_XS
    add eax, [gw_x]
    imul eax, eax, WORLD_Y
    mov [gw_base], eax

    xor ebx, ebx                    ; y
.fill:
    mov eax, [gw_base]
    add eax, ebx                    ; idx
    ; default air
    mov edx, 0
    cmp ebx, 0
    jne .not_bedrock
    mov edx, BLK_BEDROCK
    jmp .store
.not_bedrock:
    cmp ebx, SEA_Y
    jg .above_sea_allowed
    ; y <= SEA_Y: water if above terrain height
    mov ecx, [gw_h]
    cmp ebx, ecx
    jg .water
.above_sea_allowed:
    mov ecx, [gw_h]
    cmp ebx, ecx
    jg .store                        ; above terrain -> air (already 0)
    jl .below_top
    ; y == h : surface block
    cmp ecx, SEA_Y + 1
    jle .surf_sand
    cmp ecx, 35
    jge .surf_snow
    mov edx, BLK_GRASS
    jmp .store
.surf_sand:
    mov edx, BLK_SAND
    jmp .store
.surf_snow:
    mov edx, BLK_SNOW
    jmp .store
.below_top:
    mov ecx, [gw_h]
    sub ecx, ebx                    ; depth below top
    cmp ecx, 3
    jg .deep
    ; dirt/sand layer
    mov ecx, [gw_h]
    cmp ecx, SEA_Y + 1
    jle .lay_sand
    mov edx, BLK_DIRT
    jmp .store
.lay_sand:
    mov edx, BLK_SAND
    jmp .store
.deep:
    mov edx, BLK_STONE
    ; ore chance via per-column LCG (keeps EAX=world index intact)
    mov ecx, [gw_rng]
    imul ecx, ecx, 1664525
    add ecx, 1013904223
    mov [gw_rng], ecx
    shr ecx, 16
    and ecx, 0x7FF
    jz .ore_diamond
    cmp ecx, 1
    jne .store
    mov edx, BLK_GOLD
    jmp .store
.ore_diamond:
    mov edx, BLK_DIAMOND
    jmp .store
.water:
    mov edx, BLK_WATER
.store:
    mov [world + eax], dl
    inc ebx
    cmp ebx, WORLD_Y
    jl .fill
    call gen_caves
    ret

; try to place a tree at column [gw_x],[gw_z]
gen_tree:
    ; skip village area
    mov eax, [gw_x]
    cmp eax, [vil_x0]
    jl .not_vil
    cmp eax, [vil_x1]
    jg .not_vil
    mov eax, [gw_z]
    cmp eax, [vil_z0]
    jl .not_vil
    cmp eax, [vil_z1]
    jle .no
.not_vil:
    ; only on grass, height in 21..31, hash % 37 == 0
    mov eax, [gw_x]
    mov ecx, [gw_z]
    call hash2
    xor edx, edx
    mov ecx, 37
    div ecx
    test edx, edx
    jnz .no
    ; height / top block
    mov eax, [gw_z]
    shl eax, WORLD_XS
    add eax, [gw_x]
    imul eax, eax, WORLD_Y
    mov [gw_base], eax
    ; find surface y (scan down from WORLD_Y-8)
    mov ebx, WORLD_Y - 8
.scan:
    cmp ebx, 0
    jl .no
    mov eax, [gw_base]
    add eax, ebx
    movzx edx, byte [world + eax]
    cmp edx, BLK_GRASS
    je .found
    dec ebx
    jmp .scan
.found:
    mov [gw_h], ebx                 ; surface y
    cmp ebx, SEA_Y + 2
    jl .no
    cmp ebx, 33
    jg .no
    ; trunk height 4..6
    mov eax, [gw_x]
    mov ecx, [gw_z]
    call hash2
    mov ecx, eax
    and ecx, 3
    add ecx, 4                      ; 4..7
    ; avoid world top
    mov eax, [gw_h]
    add eax, ecx
    cmp eax, WORLD_Y - 4
    jg .no
    mov [gw_trunk], ecx
    ; place trunk
    mov dword [gw_ty], 1
.trunk:
    mov ebx, [gw_h]
    add ebx, [gw_ty]
    mov eax, [gw_base]
    add eax, ebx
    mov byte [world + eax], BLK_WOOD
    inc dword [gw_ty]
    mov eax, [gw_ty]
    cmp eax, [gw_trunk]
    jle .trunk
    ; canopy: layers relative to top = h + trunk
    mov eax, [gw_h]
    add eax, [gw_trunk]
    mov [gw_top], eax
    ; layer A: y = top-1 and top: 5x5 without corners (|dx|==2 && |dz|==2)
    mov dword [gw_ly], -1
.lay_a:
    mov dword [gw_dz], -2
.a_z:
    mov dword [gw_dx], -2
.a_x:
    mov eax, [gw_dx]
    iabs eax
    cmp eax, 2
    jne .a_place
    mov eax, [gw_dz]
    iabs eax
    cmp eax, 2
    je .a_skip
.a_place:
    mov ebx, [gw_top]
    add ebx, [gw_ly]
    call place_leaf
.a_skip:
    inc dword [gw_dx]
    cmp dword [gw_dx], 2
    jle .a_x
    inc dword [gw_dz]
    cmp dword [gw_dz], 2
    jle .a_z
    inc dword [gw_ly]
    cmp dword [gw_ly], 0
    jle .lay_a
    ; layer B: y = top+1: 3x3 without corners
    mov dword [gw_dz], -1
.b_z:
    mov dword [gw_dx], -1
.b_x:
    mov eax, [gw_dx]
    iabs eax
    cmp eax, 1
    jne .b_place
    mov eax, [gw_dz]
    iabs eax
    cmp eax, 1
    je .b_skip
.b_place:
    mov ebx, [gw_top]
    inc ebx
    call place_leaf
.b_skip:
    inc dword [gw_dx]
    cmp dword [gw_dx], 1
    jle .b_x
    inc dword [gw_dz]
    cmp dword [gw_dz], 1
    jle .b_z
    ; layer C: y = top+2: plus shape (dx==0 || dz==0 in -1..1)
    mov dword [gw_dz], -1
.c_z:
    mov dword [gw_dx], -1
.c_x:
    mov eax, [gw_dx]
    or eax, [gw_dz]
    jnz .c_skip
    mov ebx, [gw_top]
    add ebx, 2
    call place_leaf
.c_skip:
    inc dword [gw_dx]
    cmp dword [gw_dx], 1
    jle .c_x
    inc dword [gw_dz]
    cmp dword [gw_dz], 1
    jle .c_z
.no:
    ret

; place leaf at x=gw_x+gw_dx, z=gw_z+gw_dz, y=EBX if in bounds and current is AIR
place_leaf:
    mov eax, [gw_x]
    add eax, [gw_dx]
    test eax, eax
    js .ret
    cmp eax, WORLD_X
    jge .ret
    mov ecx, [gw_z]
    add ecx, [gw_dz]
    test ecx, ecx
    js .ret
    cmp ecx, WORLD_Z
    jge .ret
    cmp ebx, 0
    jl .ret
    cmp ebx, WORLD_Y
    jge .ret
    push ebx
    mov edx, ecx
    imul edx, edx, WORLD_X * WORLD_Y
    imul eax, eax, WORLD_Y
    add edx, eax
    pop eax                         ; eax = y
    add edx, eax
    cmp byte [world + edx], 0
    jne .ret
    mov byte [world + edx], BLK_LEAVES
.ret:
    ret

; ---------------- find spawn position ----------------
; spawn_try_col: EAX=x, ECX=z -> EAX=1 if accepted (sets player pos), 0 if not
spawn_try_col:
    pushad
    mov [sp_tx], eax
    mov [sp_colz], ecx
    ; never spawn inside the village
    cmp eax, [vil_x0]
    jl .not_vil_sp
    cmp eax, [vil_x1]
    jg .not_vil_sp
    mov edx, ecx
    cmp edx, [vil_z0]
    jl .not_vil_sp
    cmp edx, [vil_z1]
    jle .fail
.not_vil_sp:
    ; base = world + (z*WORLD_X + x)*WORLD_Y
    mov esi, ecx
    shl esi, WORLD_XS
    add esi, eax
    imul esi, esi, WORLD_Y
    add esi, world
    ; scan top down for first non-air block
    mov ebx, WORLD_Y - 1
.scan:
    cmp byte [esi + ebx], 0
    jne .top
    dec ebx
    jns .scan
    jmp .fail
.top:
    movzx edx, byte [esi + ebx]
    cmp edx, BLK_LEAVES
    je .fail
    cmp edx, BLK_WATER
    je .fail
    cmp ebx, SEA_Y + 1
    jl .fail
    ; open-view check: reject columns with wood/leaves within radius 2 above ground
    mov dword [sp_dz], -2
.chk_z:
    mov eax, [sp_colz]
    add eax, [sp_dz]
    test eax, eax
    js .chk_z_next
    cmp eax, WORLD_Z
    jge .chk_z_next
    imul esi, eax, WORLD_X
    mov dword [sp_dx], -2
.chk_x:
    mov eax, [sp_tx]
    add eax, [sp_dx]
    test eax, eax
    js .chk_x_next
    cmp eax, WORLD_X
    jge .chk_x_next
    add eax, esi                    ; z*WORLD_X + x
    imul eax, eax, WORLD_Y
    add eax, ebx
    lea edx, [world + eax + 1]      ; block above surface
    mov edi, ebx
    inc edi
.chk_y:
    cmp edi, WORLD_Y
    jge .chk_x_next
    movzx ecx, byte [edx]
    cmp cl, BLK_WOOD
    je .fail
    cmp cl, BLK_LEAVES
    je .fail
    inc edx
    inc edi
    jmp .chk_y
.chk_x_next:
    inc dword [sp_dx]
    cmp dword [sp_dx], 2
    jle .chk_x
.chk_z_next:
    inc dword [sp_dz]
    cmp dword [sp_dz], 2
    jle .chk_z
    ; accept: stand on top of column
    mov eax, [sp_tx]
    shl eax, 16
    add eax, 32768
    mov [player_x], eax
    mov eax, [sp_colz]
    shl eax, 16
    add eax, 32768
    mov [player_z], eax
    lea eax, [ebx + 1]
    shl eax, 16
    mov [player_y], eax
    popad
    mov eax, 1
    ret
.fail:
    popad
    xor eax, eax
    ret

; scan columns from center outward (square rings), pick dry land above sea
find_spawn:
    mov dword [sp_r], 0
.ring:
    mov eax, [sp_r]
    cmp eax, 24
    jg .fallback
    test eax, eax
    jnz .ring_r
    ; ring 0: single center column
    mov eax, WORLD_X / 2
    mov ecx, WORLD_Z / 2
    call spawn_try_col
    test eax, eax
    jnz .done
    jmp .next_ring
.ring_r:
    ; x0 = CX - r, x1 = CX + r, z0 = CZ - r, z1 = CZ + r
    mov eax, WORLD_X / 2
    sub eax, [sp_r]
    mov [sp_x0], eax
    mov ecx, eax
    add ecx, [sp_r]
    add ecx, [sp_r]
    mov [sp_x1], ecx
    mov eax, WORLD_Z / 2
    sub eax, [sp_r]
    mov [sp_z0], eax
    mov ecx, eax
    add ecx, [sp_r]
    add ecx, [sp_r]
    mov [sp_z1], ecx
    ; top row: z = z0, x = x0..x1
    mov eax, [sp_x0]
.s1:
    mov [sp_x], eax
    mov ecx, [sp_z0]
    call spawn_try_col
    test eax, eax
    jnz .done
    mov eax, [sp_x]
    inc eax
    cmp eax, [sp_x1]
    jle .s1
    ; bottom row: z = z1, x = x0..x1
    mov eax, [sp_x0]
.s2:
    mov [sp_x], eax
    mov ecx, [sp_z1]
    call spawn_try_col
    test eax, eax
    jnz .done
    mov eax, [sp_x]
    inc eax
    cmp eax, [sp_x1]
    jle .s2
    ; left column: x = x0, z = z0+1..z1-1
    mov eax, [sp_z0]
    inc eax
    mov [sp_z], eax
.s3:
    mov eax, [sp_x0]
    mov ecx, [sp_z]
    call spawn_try_col
    test eax, eax
    jnz .done
    inc dword [sp_z]
    mov eax, [sp_z]
    cmp eax, [sp_z1]
    jl .s3
    ; right column: x = x1, z = z0+1..z1-1
    mov eax, [sp_z0]
    inc eax
    mov [sp_z], eax
.s4:
    mov eax, [sp_x1]
    mov ecx, [sp_z]
    call spawn_try_col
    test eax, eax
    jnz .done
    inc dword [sp_z]
    mov eax, [sp_z]
    cmp eax, [sp_z1]
    jl .s4
.next_ring:
    inc dword [sp_r]
    jmp .ring
.fallback:
    mov dword [player_x], (WORLD_X/2)*65536 + 32768
    mov dword [player_z], (WORLD_Z/2)*65536 + 32768
    mov dword [player_y], 40*65536
.done:
    ret

; =====================================================================
;  vanilla-style water surface heights (LiquidBlockRenderer algorithm)
;   heights in 1/128 block: 0 air, -1 solid, flow amount k -> k*128/9,
;   source -> 8*128/9 (~114), water with water above -> 128 (full)
; =====================================================================

; wh_get: EAX=x, EBX=y, ECX=z -> EAX = height (see above).
; Clobbers EAX, ECX, EDX (preserves EBX, ESI, EDI, EBP).
wh_get:
    test eax, eax
    js .solid
    cmp eax, WORLD_X
    jge .solid
    test ecx, ecx
    js .solid
    cmp ecx, WORLD_Z
    jge .solid
    test ebx, ebx
    js .solid
    cmp ebx, WORLD_Y
    jge .solid
    mov edx, ecx
    shl edx, 14
    shl eax, 6
    or edx, eax                    ; ((z*256 + x) * 64 + y) via or (y < 64)
    or edx, ebx
    movzx eax, byte [world + edx]
    cmp eax, BLK_WATER
    je .water
    cmp eax, BLK_WFLOW
    jae .water
    test eax, eax
    jnz .solid
    xor eax, eax
    ret
.water:
    cmp eax, BLK_WATER
    je .src
    sub eax, BLK_WFLOW
    movzx eax, byte [wh_own + eax]
    jmp .above
.src:
    mov eax, WH_SRC
.above:
    cmp ebx, WORLD_Y - 1
    jge .done
    movzx ecx, byte [world + edx + 1]
    cmp ecx, BLK_WATER
    je .full
    cmp ecx, BLK_WFLOW
    jb .done
    cmp ecx, BLK_WFLOW + WFLOW_MAX - 1
    ja .done
.full:
    mov eax, WH_FULL
.done:
    ret
.solid:
    mov eax, -1
    ret

; wh_add: EAX = height -> accumulate weighted height (>=0.8 weight 10,
; >=0 weight 1, negative ignored). Clobbers EDX.
wh_add:
    cmp eax, WH_WGT_MIN
    jl .light
    imul edx, eax, 10
    add [wh_sum], edx
    add dword [wh_w], 10
    ret
.light:
    test eax, eax
    js .ign
    add [wh_sum], eax
    inc dword [wh_w]
.ign:
    ret

; wh_corner_calc: EAX=cA, EDX=cB (adjacent cardinals), ECX=diag dx (+-1),
; EDI=diag dz (+-1) -> EAX = corner height. Uses gw_xc/gw_yc/gw_zc.
wh_corner_calc:
    cmp eax, WH_FULL
    jge .full
    cmp edx, WH_FULL
    jge .full
    mov [wh_tmpa], eax
    mov [wh_tmpb], edx
    mov [wh_ddx], ecx
    mov [wh_ddz], edi
    mov dword [wh_sum], 0
    mov dword [wh_w], 0
    test eax, eax
    jg .diag
    test edx, edx
    jle .nodiag
.diag:
    mov eax, [gw_xc]
    add eax, [wh_ddx]
    mov ecx, [gw_zc]
    add ecx, [wh_ddz]
    mov ebx, [gw_yc]
    call wh_get
    cmp eax, WH_FULL
    jge .full
    call wh_add
.nodiag:
    mov eax, [gw_whs]
    call wh_add
    mov eax, [wh_tmpa]
    call wh_add
    mov eax, [wh_tmpb]
    call wh_add
    mov eax, [wh_sum]
    mov ecx, [wh_w]
    mov edx, ecx
    shr edx, 1
    add eax, edx
    xor edx, edx
    div ecx
    ret
.full:
    mov eax, WH_FULL
    ret

; water_corners: compute 4 corner heights + lowering deltas for the water
; block at (gw_xc, gw_yc, gw_zc). Outputs gw_cnw/csw/cse/cne (heights) and
; gw_dnw/dsw/dse/dne (deltas = 128 - height). Preserves all registers.
water_corners:
    pushad
    mov eax, [gw_xc]
    mov ebx, [gw_yc]
    mov ecx, [gw_zc]
    call wh_get
    mov [gw_whs], eax
    cmp eax, WH_FULL
    jge .all_full
    ; cardinal heights: W, E, N (-Z), S (+Z)
    mov eax, [gw_xc]
    dec eax
    mov ebx, [gw_yc]
    mov ecx, [gw_zc]
    call wh_get
    mov [gw_hw], eax
    mov eax, [gw_xc]
    inc eax
    mov ebx, [gw_yc]
    mov ecx, [gw_zc]
    call wh_get
    mov [gw_he], eax
    mov eax, [gw_xc]
    mov ebx, [gw_yc]
    mov ecx, [gw_zc]
    dec ecx
    call wh_get
    mov [gw_hno], eax
    mov eax, [gw_xc]
    mov ebx, [gw_yc]
    mov ecx, [gw_zc]
    inc ecx
    call wh_get
    mov [gw_hso], eax
    ; NW corner: cardinals W, N; diagonal (-1,-1)
    mov eax, [gw_hw]
    mov edx, [gw_hno]
    mov ecx, -1
    mov edi, -1
    call wh_corner_calc
    mov [gw_cnw], eax
    ; SW: W, S; diagonal (-1,+1)
    mov eax, [gw_hw]
    mov edx, [gw_hso]
    mov ecx, -1
    mov edi, 1
    call wh_corner_calc
    mov [gw_csw], eax
    ; SE: E, S; diagonal (+1,+1)
    mov eax, [gw_he]
    mov edx, [gw_hso]
    mov ecx, 1
    mov edi, 1
    call wh_corner_calc
    mov [gw_cse], eax
    ; NE: E, N; diagonal (+1,-1)
    mov eax, [gw_he]
    mov edx, [gw_hno]
    mov ecx, 1
    mov edi, -1
    call wh_corner_calc
    mov [gw_cne], eax
    mov eax, WH_FULL
    sub eax, [gw_cnw]
    mov [gw_dnw], eax
    mov eax, WH_FULL
    sub eax, [gw_csw]
    mov [gw_dsw], eax
    mov eax, WH_FULL
    sub eax, [gw_cse]
    mov [gw_dse], eax
    mov eax, WH_FULL
    sub eax, [gw_cne]
    mov [gw_dne], eax
    popad
    ret
.all_full:
    mov dword [gw_dnw], 0
    mov dword [gw_dsw], 0
    mov dword [gw_dse], 0
    mov dword [gw_dne], 0
    popad
    ret

; =====================================================================
;  face emit macros (used by build_faces_chunk below)
; =====================================================================

; emit face for current block: ECX=blk, EBX=y, [gw_xc], [gw_zc]
; %1=dir, %2=tile table
%macro EMIT_FACE 2
    mov eax, [face_count]
    cmp eax, [gw_fend]
    jge %%full
    mov edx, eax
    shl edx, 2
    add edx, wcor_buf
    mov edi, eax
    shl edi, 3
    add edi, face_buf
    mov eax, [gw_xc]
    mov [edi + F_X], al
    mov [edi + F_Y], bl
    mov eax, [gw_zc]
    mov [edi + F_Z], al
    mov [edi + F_BLK], cl
    mov byte [edi + F_DIR], %1
    movzx eax, byte [%2 + ecx]
    mov [edi + F_TILE], al
    mov byte [edi + F_HGT], 16
    mov byte [edi + F_HGB], 0
    ; water faces: store per-corner lowering deltas (1/128 block)
    cmp cl, BLK_WATER
    je %%wtr
    cmp cl, BLK_WFLOW
    jb %%done
%%wtr:
%if (%1 == DIR_PY)
    mov eax, [gw_dnw]
    mov [edx], al
    mov eax, [gw_dsw]
    mov [edx+1], al
    mov eax, [gw_dse]
    mov [edx+2], al
    mov eax, [gw_dne]
    mov [edx+3], al
%elif (%1 == DIR_NY)
    mov dword [edx], 0
%elif (%1 == DIR_PX)
    mov eax, [gw_dne]
    mov [edx], al
    mov eax, [gw_dse]
    mov [edx+1], al
%elif (%1 == DIR_NX)
    mov eax, [gw_dsw]
    mov [edx], al
    mov eax, [gw_dnw]
    mov [edx+1], al
%elif (%1 == DIR_PZ)
    mov eax, [gw_dsw]
    mov [edx], al
    mov eax, [gw_dse]
    mov [edx+1], al
%else
    mov eax, [gw_dne]
    mov [edx], al
    mov eax, [gw_dnw]
    mov [edx+1], al
%endif
%%done:
    inc dword [face_count]
%%full:
%endmacro

; EDI = neighbor block.
; Solid/lava: visible vs air or water-like;
; water-like (7, 25..31): visible vs air only (vanilla: no faces between
; water cells, no faces against solid blocks; the smooth top surface comes
; from per-corner heights).
%macro FACE_CHK 2
    test edi, edi
    jz %%emit
    cmp ecx, BLK_WATER
    je %%skip
    cmp ecx, BLK_WFLOW
    jae %%skip
    cmp edi, BLK_WATER
    je %%emit
    cmp edi, BLK_WFLOW
    jae %%emit
    jmp %%skip
%%emit:
    EMIT_FACE %1, %2
%%skip:
%endmacro

%macro BF_PX 0
    cmp dword [gw_xc], WORLD_X - 1
    jge %%air
    movzx edi, byte [esi + WORLD_Y]
    jmp %%chk
%%air:
    xor edi, edi
%%chk:
    FACE_CHK DIR_PX, block_tile_side
%endmacro

%macro BF_NX 0
    cmp dword [gw_xc], 0
    jle %%air
    movzx edi, byte [esi - WORLD_Y]
    jmp %%chk
%%air:
    xor edi, edi
%%chk:
    FACE_CHK DIR_NX, block_tile_side
%endmacro

%macro BF_PZ 0
    cmp dword [gw_zc], WORLD_Z - 1
    jge %%air
    movzx edi, byte [esi + WORLD_X * WORLD_Y]
    jmp %%chk
%%air:
    xor edi, edi
%%chk:
    FACE_CHK DIR_PZ, block_tile_side
%endmacro

%macro BF_NZ 0
    cmp dword [gw_zc], 0
    jle %%air
    movzx edi, byte [esi - WORLD_X * WORLD_Y]
    jmp %%chk
%%air:
    xor edi, edi
%%chk:
    FACE_CHK DIR_NZ, block_tile_side
%endmacro

%macro BF_PY 0
    cmp ebx, WORLD_Y - 1
    jge %%air
    movzx edi, byte [esi + 1]
    jmp %%chk
%%air:
    xor edi, edi
%%chk:
    FACE_CHK DIR_PY, block_tile_top
%endmacro

%macro BF_NY 0
    test ebx, ebx
    jle %%air
    movzx edi, byte [esi - 1]
    jmp %%chk
%%air:
    xor edi, edi
%%chk:
    FACE_CHK DIR_NY, block_tile_bot
%endmacro

; ---------------- dirty chunk tracking ----------------
; neighbor offsets for mark_dirty_block: center + 6 face neighbors (dx,dy,dz)
nbr_off:
    db 0, 0, 0,  1, 0, 0,  -1, 0, 0,  0, 1, 0,  0, -1, 0,  0, 0, 1,  0, 0, -1

; mark_dirty_block: EAX=x, EBX=y, ECX=z -> flag chunks of cell + 6 neighbors
mark_dirty_block:
    pushad
    mov [mdb_x], eax
    mov [mdb_y], ebx
    mov [mdb_z], ecx
    xor ebp, ebp
.mdb_lp:
    cmp ebp, 7
    jge .mdb_done
    mov esi, ebp
    imul esi, esi, 3
    movsx eax, byte [nbr_off + esi]
    add eax, [mdb_x]
    test eax, eax
    js .mdb_next
    cmp eax, WORLD_X
    jge .mdb_next
    movsx ebx, byte [nbr_off + esi + 1]
    add ebx, [mdb_y]
    test ebx, ebx
    js .mdb_next
    cmp ebx, WORLD_Y
    jge .mdb_next
    movsx ecx, byte [nbr_off + esi + 2]
    add ecx, [mdb_z]
    test ecx, ecx
    js .mdb_next
    cmp ecx, WORLD_Z
    jge .mdb_next
    ; ci = (cz<<7) | (cx<<2) | cyc
    shr eax, 3
    shr ebx, 4
    shr ecx, 3
    shl ecx, 7
    shl eax, 2
    or ecx, eax
    or ecx, ebx
    mov byte [dirty_chk + ecx], 1
.mdb_next:
    inc ebp
    jmp .mdb_lp
.mdb_done:
    popad
    ret

; rebuild_dirty_step: EAX = max chunks to rebuild -> rebuilds flagged chunks
; Persistent round-robin scan pointer: a low-index dirty chunk can no longer
; starve high-index chunks when the budget is smaller than the dirty count.
rebuild_dirty_step:
    pushad
    mov [rd_left], eax
    mov dword [rd_seen], 0
    mov ecx, [rd_scan]
    cmp ecx, NCHUNKS
    jb .rd_lp
    xor ecx, ecx
.rd_lp:
    cmp dword [rd_left], 0
    jle .rd_done
    cmp dword [rd_seen], NCHUNKS
    jge .rd_done
    cmp byte [dirty_chk + ecx], 0
    je .rd_next
    mov byte [dirty_chk + ecx], 0
    mov eax, ecx
    call build_faces_chunk          ; pushad/popad preserves ecx (scan index)
    dec dword [rd_left]
.rd_next:
    inc ecx
    cmp ecx, NCHUNKS
    jb .rd_nowrap
    xor ecx, ecx
.rd_nowrap:
    inc dword [rd_seen]
    jmp .rd_lp
.rd_done:
    mov [rd_scan], ecx
    popad
    ret

rebuild_dirty_all:
    mov eax, NCHUNKS
    jmp rebuild_dirty_step

; ---------------- build one chunk (EAX = chunk index 0..NCHUNKS-1) ----------------
build_faces_chunk:
    pushad
    mov [gw_ci], eax
    mov edi, eax
    ; decode ci = (cz<<7) | (cx<<2) | cyc
    mov ecx, eax
    and ecx, NCY - 1
    mov [gw_cyc], ecx
    mov ecx, eax
    shr ecx, 2
    and ecx, NCX - 1
    mov [gw_cx], ecx
    shr eax, 7
    mov [gw_cz], eax
    ; chunk center world coords (16.16)
    mov eax, ecx
    imul eax, eax, CHUNK_X
    add eax, CHUNK_X / 2
    shl eax, 16
    mov [chunk_wx + edi*4], eax
    mov eax, [gw_cyc]
    imul eax, eax, CHUNK_Y
    add eax, CHUNK_Y / 2
    shl eax, 16
    mov [chunk_wy + edi*4], eax
    mov eax, [gw_cz]
    imul eax, eax, CHUNK_Z
    add eax, CHUNK_Z / 2
    shl eax, 16
    mov [chunk_wz + edi*4], eax
    ; fixed face slot for this chunk
    mov eax, edi
    imul eax, eax, CHUNK_FACES
    mov [chunk_start + edi*4], eax
    mov [face_count], eax
    add eax, CHUNK_FACES
    mov [gw_fend], eax
    ; chunk base coords
    mov eax, [gw_cz]
    imul eax, eax, CHUNK_Z
    mov [gw_zb], eax
    mov eax, [gw_cx]
    imul eax, eax, CHUNK_X
    mov [gw_xb], eax
    mov eax, [gw_cyc]
    imul eax, eax, CHUNK_Y
    mov [gw_yb], eax
    mov dword [gw_z], 0
.z:
    mov eax, [gw_z]
    add eax, [gw_zb]
    mov [gw_zc], eax
    mov dword [gw_x], 0
.x:
    mov eax, [gw_x]
    add eax, [gw_xb]
    mov [gw_xc], eax
    ; esi = world + ((zc*WORLD_X + xc)*WORLD_Y + yb)
    mov eax, [gw_zc]
    shl eax, WORLD_XS
    add eax, [gw_xc]
    imul eax, eax, WORLD_Y
    add eax, [gw_yb]
    lea esi, [world + eax]
    mov ebx, [gw_yb]
    lea ebp, [ebx + CHUNK_Y]
.y:
    movzx ecx, byte [esi]
    test ecx, ecx
    jz .next_y
    ; water corner heights for this block (vanilla LiquidBlockRenderer)
    cmp ecx, BLK_WATER
    je .wh_water
    cmp ecx, BLK_WFLOW
    jb .wh_done
.wh_water:
    mov [gw_yc], ebx
    call water_corners
.wh_done:
    BF_PX
    BF_NX
    BF_PZ
    BF_NZ
    BF_PY
    BF_NY
.next_y:
    inc ebx
    inc esi
    cmp ebx, ebp
    jl .y
    inc dword [gw_x]
    cmp dword [gw_x], CHUNK_X
    jl .x
    inc dword [gw_z]
    cmp dword [gw_z], CHUNK_Z
    jl .z
    ; record chunk face count and maintain global visible face total
    mov eax, [gw_ci]
    mov ecx, [face_count]
    sub ecx, [chunk_start + eax*4]
    mov edx, [chunk_cnt + eax*4]
    sub [faces_vis], edx
    add [faces_vis], ecx
    mov [chunk_cnt + eax*4], ecx
    popad
    ret

; ---------------- full rebuild of all chunks ----------------
build_faces:
    pushad
    mov edi, dirty_chk
    xor eax, eax
    mov ecx, NCHUNKS
    rep stosb
    ; recompute global face total from scratch
    mov dword [faces_vis], 0
    mov edi, chunk_cnt
    mov ecx, NCHUNKS
    rep stosd
    mov dword [gw_ci], 0
.fb:
    mov eax, [gw_ci]
    call build_faces_chunk
    inc dword [gw_ci]
    cmp dword [gw_ci], NCHUNKS
    jl .fb
    popad
    ret
