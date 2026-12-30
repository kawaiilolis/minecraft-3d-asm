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

    ; base index = (z*64 + x)*48
    mov eax, [gw_z]
    shl eax, 6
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
    ; ore chance via hash3(x, y, z)
    push eax
    push ebx
    push edx
    mov eax, [gw_x]
    mov ecx, [gw_z]
    call hash3
    mov ecx, eax
    pop edx
    pop ebx
    pop eax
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
    ret

; try to place a tree at column [gw_x],[gw_z]
gen_tree:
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
    shl eax, 6
    add eax, [gw_x]
    imul eax, eax, WORLD_Y
    mov [gw_base], eax
    ; find surface y (scan down from 40)
    mov ebx, 40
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
; sets player_x/z to center, player_y to top of column (16.16)
find_spawn:
    ; scan columns from center outward (square rings), pick dry land above sea
    mov dword [sp_r], 0
.ring:
    mov eax, 32
    sub eax, [sp_r]
    mov [sp_z], eax                 ; z = 32 - r
    mov [sp_z0], eax
    mov eax, 32
    add eax, [sp_r]
    mov [sp_z1], eax                ; z = 32 + r
.ring_z:
    mov dword [sp_x], 0
    mov eax, [sp_z]
    ; x loops 32-r .. 32+r
.ring_x:
    ; compute x = 32 - r + sp_x
    mov eax, 32
    sub eax, [sp_r]
    add eax, [sp_x]
    mov [sp_tx], eax
    ; scan top down for first non-air
    mov ebx, WORLD_Y - 1
.col_scan:
    cmp ebx, 0
    jl .col_next
    push ebx
    mov eax, [sp_tx]
    mov ecx, [sp_z]
    call get_block
    pop ebx
    test al, al
    jz .scan_air
    cmp al, BLK_LEAVES
    je .col_next
    cmp al, BLK_WATER
    je .col_next
    ; solid top at y=ebx; accept if dry (above sea level)
    cmp ebx, SEA_Y + 1
    jl .col_next
    ; open-view check: reject columns with wood/leaves within radius 2 above ground
    mov dword [sp_dz], -2
.sp_chk_z:
    mov dword [sp_dx], -2
.sp_chk_x:
    mov eax, [sp_tx]
    add eax, [sp_dx]
    test eax, eax
    js .sp_chk_next
    cmp eax, WORLD_X
    jge .sp_chk_next
    mov ecx, [sp_z]
    add ecx, [sp_dz]
    test ecx, ecx
    js .sp_chk_next
    cmp ecx, WORLD_Z
    jge .sp_chk_next
    mov [sp_colx], eax
    mov [sp_colz], ecx
    lea edi, [ebx + 1]
.sp_chk_y:
    cmp edi, WORLD_Y
    jge .sp_chk_next
    push ebx
    mov eax, [sp_colx]
    mov ecx, [sp_colz]
    mov ebx, edi
    call get_block
    mov edx, eax
    pop ebx
    cmp dl, BLK_WOOD
    je .col_next
    cmp dl, BLK_LEAVES
    je .col_next
    inc edi
    jmp .sp_chk_y
.sp_chk_next:
    inc dword [sp_dx]
    cmp dword [sp_dx], 2
    jle .sp_chk_x
    inc dword [sp_dz]
    cmp dword [sp_dz], 2
    jle .sp_chk_z
    ; spawn on top of this column
    mov eax, [sp_tx]
    shl eax, 16
    add eax, 32768
    mov [player_x], eax
    mov eax, [sp_z]
    shl eax, 16
    add eax, 32768
    mov [player_z], eax
    inc ebx
    mov eax, ebx
    shl eax, 16
    mov [player_y], eax
    ret
.scan_air:
    dec ebx
    jmp .col_scan
.col_next:
    inc dword [sp_x]
    mov eax, 2
    imul eax, [sp_r]
    inc eax
    cmp [sp_x], eax
    jl .ring_x
    ; next z in ring: only boundary z (z0 or z1) need full x loop; intermediate z need x at edges
    ; simple approach: iterate all z in [z0,z1], all x in [z0,z1] => O(r^2) fine (max 21)
    inc dword [sp_z]
    mov eax, [sp_z1]
    cmp [sp_z], eax
    jle .ring_z
    inc dword [sp_r]
    cmp dword [sp_r], 15
    jle .ring
    ; fallback center
    mov dword [player_x], 32*65536 + 32768
    mov dword [player_z], 32*65536 + 32768
    mov dword [player_y], 40*65536
    ret

; =====================================================================
;  build_faces: scan world, emit visible block faces into face_buf
; =====================================================================
build_faces:
    pushad
    mov dword [face_count], 0
    mov dword [gw_z], 0
.z:
    mov dword [gw_x], 0
.x:
    ; base = (z*64 + x)*48
    mov eax, [gw_z]
    shl eax, 6
    add eax, [gw_x]
    imul eax, eax, WORLD_Y
    mov [gw_base], eax
    xor ebx, ebx                    ; y
.y:
    mov eax, [gw_base]
    add eax, ebx
    movzx ecx, byte [world + eax]   ; blk
    test ecx, ecx
    jz .next_y
    mov [bf_blk], ecx
    mov [bf_y], ebx

    ; ---- +X ----
    mov eax, [gw_x]
    cmp eax, WORLD_X - 1
    jge .px_air
    mov eax, [gw_base]
    add eax, ebx
    movzx edx, byte [world + eax + WORLD_Y]
    jmp .px_chk
.px_air:
    xor edx, edx
.px_chk:
    call face_visible
    test eax, eax
    jz .no_px
    mov dword [bf_dir], DIR_PX
    call emit_face
.no_px:
    ; ---- -X ----
    mov eax, [gw_x]
    test eax, eax
    jle .nx_air
    mov eax, [gw_base]
    add eax, ebx
    movzx edx, byte [world + eax - WORLD_Y]
    jmp .nx_chk
.nx_air:
    xor edx, edx
.nx_chk:
    call face_visible
    test eax, eax
    jz .no_nx
    mov dword [bf_dir], DIR_NX
    call emit_face
.no_nx:
    ; ---- +Z ----
    mov eax, [gw_z]
    cmp eax, WORLD_Z - 1
    jge .pz_air
    mov eax, [gw_base]
    add eax, ebx
    movzx edx, byte [world + eax + WORLD_X * WORLD_Y]
    jmp .pz_chk
.pz_air:
    xor edx, edx
.pz_chk:
    call face_visible
    test eax, eax
    jz .no_pz
    mov dword [bf_dir], DIR_PZ
    call emit_face
.no_pz:
    ; ---- -Z ----
    mov eax, [gw_z]
    test eax, eax
    jle .nz_air
    mov eax, [gw_base]
    add eax, ebx
    movzx edx, byte [world + eax - WORLD_X * WORLD_Y]
    jmp .nz_chk
.nz_air:
    xor edx, edx
.nz_chk:
    call face_visible
    test eax, eax
    jz .no_nz
    mov dword [bf_dir], DIR_NZ
    call emit_face
.no_nz:
    ; ---- +Y ----
    cmp ebx, WORLD_Y - 1
    jge .py_air
    mov eax, [gw_base]
    add eax, ebx
    movzx edx, byte [world + eax + 1]
    jmp .py_chk
.py_air:
    xor edx, edx
.py_chk:
    call face_visible
    test eax, eax
    jz .no_py
    mov dword [bf_dir], DIR_PY
    call emit_face
.no_py:
    ; ---- -Y ----
    test ebx, ebx
    jle .ny_air
    mov eax, [gw_base]
    add eax, ebx
    movzx edx, byte [world + eax - 1]
    jmp .ny_chk
.ny_air:
    xor edx, edx
.ny_chk:
    call face_visible
    test eax, eax
    jz .next_y
    mov dword [bf_dir], DIR_NY
    call emit_face

.next_y:
    inc ebx
    cmp ebx, WORLD_Y
    jl .y
    inc dword [gw_x]
    cmp dword [gw_x], WORLD_X
    jl .x
    inc dword [gw_z]
    cmp dword [gw_z], WORLD_Z
    jl .z
    popad
    ret

; face_visible: blk=[bf_blk], EDX=neighbor -> EAX 1/0
face_visible:
    test edx, edx
    jz .yes                         ; neighbor air
    cmp edx, BLK_WATER
    jne .no
    cmp dword [bf_blk], BLK_WATER
    je .no
.yes:
    mov eax, 1
    ret
.no:
    xor eax, eax
    ret

; emit_face: blk=[bf_blk], dir=[bf_dir], x=[gw_x], y=[bf_y], z=[gw_z]
emit_face:
    mov eax, [face_count]
    cmp eax, MAX_FACES
    jge .full
    mov edi, eax
    shl edi, 3
    add edi, face_buf
    mov eax, [gw_x]
    mov [edi + F_X], al
    mov eax, [bf_y]
    mov [edi + F_Y], al
    mov eax, [gw_z]
    mov [edi + F_Z], al
    mov eax, [bf_blk]
    mov [edi + F_BLK], al
    mov eax, [bf_dir]
    mov [edi + F_DIR], al
    ; tile lookup
    mov ecx, [bf_blk]
    cmp eax, DIR_PY
    je .top
    cmp eax, DIR_NY
    je .bot
    movzx edx, byte [block_tile_side + ecx]
    jmp .tile_ok
.top:
    movzx edx, byte [block_tile_top + ecx]
    jmp .tile_ok
.bot:
    movzx edx, byte [block_tile_bot + ecx]
.tile_ok:
    mov [edi + F_TILE], dl
    inc dword [face_count]
.full:
    ret
