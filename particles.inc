; =====================================================================
;  MINECRAFT 3D ASM - particles: block-break debris + effect bursts
;  Simulated at 100 Hz (per physics tick), drawn full-res with zbuf test.
; =====================================================================

P_X     equ 0
P_Y     equ 4
P_Z     equ 8
P_VX    equ 12
P_VY    equ 16
P_VZ    equ 20
P_LIFE  equ 24
P_COL   equ 28
P_SIZE  equ 32
P_KIND  equ 36

part_rand:
    mov eax, [part_rng]
    imul eax, eax, 1664525
    add eax, 1013904223
    mov [part_rng], eax
    ret

part_clear:
    pushad
    mov edi, particles
    xor eax, eax
    mov ecx, PART_N * PART_STRIDE / 4
    rep stosd
    mov dword [part_head], 0
    mov dword [part_live], 0
    mov eax, [ticks]
    imul eax, eax, 2654435761
    xor eax, 0x5A17C0DE
    or eax, 1
    mov [part_rng], eax
    popad
    ret

; returns EDI = next slot (round robin)
part_alloc:
    mov edi, [part_head]
    inc dword [part_head]
    cmp dword [part_head], PART_N
    jb .ok
    mov dword [part_head], 0
.ok:
    imul edi, edi, PART_STRIDE
    add edi, particles
    ret

; ---------------- block break debris ----------------
; EAX=bx, EBX=by, ECX=bz (block ints), EDX=block id
spawn_break_particles:
    pushad
    mov [pb_x], eax
    mov [pb_y], ebx
    mov [pb_z], ecx
    mov [pb_blk], edx
    ; base color from block_mat -> mat_rgb
    mov eax, edx
    cmp eax, NUM_ITEMS              ; block_mat has 36 entries incl. flow water
    jb .bm_ok
    xor eax, eax
.bm_ok:
    movzx eax, byte [block_mat + eax]
    imul eax, eax, 3
    movzx ecx, byte [mat_rgb + eax]
    mov [pb_r], ecx
    movzx ecx, byte [mat_rgb + eax + 1]
    mov [pb_g], ecx
    movzx ecx, byte [mat_rgb + eax + 2]
    mov [pb_b], ecx
    mov eax, [pb_x]
    shl eax, 16
    mov [pb_cx], eax
    mov eax, [pb_y]
    shl eax, 16
    mov [pb_cy], eax
    mov eax, [pb_z]
    shl eax, 16
    mov [pb_cz], eax
    mov dword [pb_i], 0
.lp:
    call part_alloc
    mov [pb_ptr], edi
    ; position inside block
    call part_rand
    and eax, 0xFFFF
    add eax, [pb_cx]
    mov ecx, [pb_ptr]
    mov [ecx + P_X], eax
    call part_rand
    and eax, 0xFFFF
    add eax, [pb_cy]
    mov [ecx + P_Y], eax
    call part_rand
    and eax, 0xFFFF
    add eax, [pb_cz]
    mov [ecx + P_Z], eax
    ; vx: [-2560..2560]
    call part_rand
    and eax, 0x1FFF
    sub eax, 4096
    imul eax, eax, 5
    sar eax, 3
    mov [ecx + P_VX], eax
    ; vz: [-2560..2560]
    call part_rand
    and eax, 0x1FFF
    sub eax, 4096
    imul eax, eax, 5
    sar eax, 3
    mov [ecx + P_VZ], eax
    ; vy: [2800..4847]
    call part_rand
    and eax, 0x7FF
    add eax, 2800
    mov [ecx + P_VY], eax
    ; life: PART_LIFE_MIN + rand&31
    call part_rand
    and eax, 31
    add eax, PART_LIFE_MIN
    mov [ecx + P_LIFE], eax
    ; size: 4 + rand&3
    call part_rand
    and eax, 3
    add eax, 4
    mov [ecx + P_SIZE], eax
    ; color = base * (0x9000 + rand&0x5FFF) >> 16
    call part_rand
    and eax, 0x5FFF
    add eax, 0x9000
    mov [pb_f], eax
    mov eax, [pb_r]
    imul eax, [pb_f]
    shr eax, 16
    cmp eax, 255
    jbe .r_ok
    mov eax, 255
.r_ok:
    shl eax, 16
    mov [pb_col], eax
    mov eax, [pb_g]
    imul eax, [pb_f]
    shr eax, 16
    cmp eax, 255
    jbe .g_ok
    mov eax, 255
.g_ok:
    shl eax, 8
    or [pb_col], eax
    mov eax, [pb_b]
    imul eax, [pb_f]
    shr eax, 16
    cmp eax, 255
    jbe .b_ok
    mov eax, 255
.b_ok:
    or [pb_col], eax
    mov ecx, [pb_ptr]
    mov eax, [pb_col]
    mov [ecx + P_COL], eax
    inc dword [pb_i]
    cmp dword [pb_i], PART_PER_BREAK
    jl .lp
    mov dword [part_live], 1
    popad
    ret

; ---------------- radial burst (heal / pearl / bomb) ----------------
; EAX=cx, EBX=cy, ECX=cz (16.16 abs pos), EDX=count, ESI=color table (4 dwords)
spawn_burst:
    pushad
    mov [pb_cx], eax
    mov [pb_cy], ebx
    mov [pb_cz], ecx
    mov [pb_cnt], edx
    mov [pb_cols], esi
    mov dword [pb_i], 0
.lp:
    call part_alloc
    mov [pb_ptr], edi
    ; pos = center + (rand&0xFFFF - 32768)>>2
    call part_rand
    and eax, 0xFFFF
    sub eax, 32768
    sar eax, 2
    add eax, [pb_cx]
    mov ecx, [pb_ptr]
    mov [ecx + P_X], eax
    call part_rand
    and eax, 0xFFFF
    sub eax, 32768
    sar eax, 2
    add eax, [pb_cy]
    mov [ecx + P_Y], eax
    call part_rand
    and eax, 0xFFFF
    sub eax, 32768
    sar eax, 2
    add eax, [pb_cz]
    mov [ecx + P_Z], eax
    ; vx: [-4096..4096]
    call part_rand
    and eax, 0x3FFF
    sub eax, 8192
    sar eax, 1
    mov [ecx + P_VX], eax
    ; vz: [-4096..4096]
    call part_rand
    and eax, 0x3FFF
    sub eax, 8192
    sar eax, 1
    mov [ecx + P_VZ], eax
    ; vy: [1500..9691]
    call part_rand
    and eax, 0x1FFF
    add eax, 1500
    mov [ecx + P_VY], eax
    ; life: 18 + rand&31
    call part_rand
    and eax, 31
    add eax, 18
    mov [ecx + P_LIFE], eax
    ; size: 4 + rand&3
    call part_rand
    and eax, 3
    add eax, 4
    mov [ecx + P_SIZE], eax
    ; color: table[rand&3]
    call part_rand
    and eax, 3
    mov edx, [pb_cols]
    mov eax, [edx + eax*4]
    mov [ecx + P_COL], eax
    inc dword [pb_i]
    mov eax, [pb_i]
    cmp eax, [pb_cnt]
    jl .lp
    mov dword [part_live], 1
    popad
    ret

; ---------------- one physics tick (10 ms) ----------------
particles_tick:
    pushad
    cmp dword [part_live], 0
    je .done
    mov dword [pt_any], 0
    mov dword [pt_i], 0
.lp:
    mov eax, [pt_i]
    imul eax, eax, PART_STRIDE
    add eax, particles
    mov [pt_ptr], eax
    mov ecx, [eax + P_LIFE]
    test ecx, ecx
    jz .next
    dec ecx
    mov [eax + P_LIFE], ecx
    jz .next
    mov dword [pt_any], 1
    ; gravity
    mov edx, [eax + P_VY]
    sub edx, PART_GRAV
    mov [eax + P_VY], edx
    ; ---- X ----
    mov edx, [eax + P_VX]
    test edx, edx
    jz .x_done
    mov ecx, [eax + P_X]
    add ecx, edx
    mov [pt_nx], ecx
    mov eax, ecx
    sar eax, 16
    mov ecx, [pt_ptr]
    mov ebx, [ecx + P_Y]
    sar ebx, 16
    mov ecx, [ecx + P_Z]
    sar ecx, 16
    call get_block
    test al, al
    jz .x_free
    cmp al, BLK_WATER
    je .x_free
    cmp al, BLK_WFLOW
    jae .x_free
    mov ecx, [pt_ptr]
    mov dword [ecx + P_VX], 0
    jmp .x_done
.x_free:
    mov ecx, [pt_ptr]
    mov eax, [pt_nx]
    mov [ecx + P_X], eax
.x_done:
    ; ---- Z ----
    mov eax, [pt_ptr]
    mov edx, [eax + P_VZ]
    test edx, edx
    jz .z_done
    mov ecx, [eax + P_Z]
    add ecx, edx
    mov [pt_ny], ecx
    mov eax, [eax + P_X]
    sar eax, 16
    mov ecx, [pt_ptr]
    mov ebx, [ecx + P_Y]
    sar ebx, 16
    mov ecx, [pt_ny]
    sar ecx, 16
    call get_block
    test al, al
    jz .z_free
    cmp al, BLK_WATER
    je .z_free
    cmp al, BLK_WFLOW
    jae .z_free
    mov ecx, [pt_ptr]
    mov dword [ecx + P_VZ], 0
    jmp .z_done
.z_free:
    mov ecx, [pt_ptr]
    mov eax, [pt_ny]
    mov [ecx + P_Z], eax
.z_done:
    ; ---- Y ----
    mov eax, [pt_ptr]
    mov edx, [eax + P_VY]
    test edx, edx
    jz .y_done
    mov ecx, [eax + P_Y]
    add ecx, edx
    mov [pt_ny], ecx
    mov ebx, ecx
    sar ebx, 16
    test ebx, ebx
    js .y_kill
    cmp ebx, WORLD_Y
    jge .y_free
    mov eax, [eax + P_X]
    sar eax, 16
    mov ecx, [pt_ptr]
    mov ecx, [ecx + P_Z]
    sar ecx, 16
    call get_block
    test al, al
    jz .y_free
    cmp al, BLK_WATER
    je .y_free
    cmp al, BLK_WFLOW
    jae .y_free
    ; blocked
    mov ecx, [pt_ptr]
    cmp dword [ecx + P_VY], 0
    jge .y_stop_top
    mov eax, [pt_ny]
    sar eax, 16
    inc eax
    shl eax, 16
    mov [ecx + P_Y], eax
    mov dword [ecx + P_VY], 0
    mov eax, [ecx + P_VX]
    sar eax, 2
    mov [ecx + P_VX], eax
    mov eax, [ecx + P_VZ]
    sar eax, 2
    mov [ecx + P_VZ], eax
    jmp .y_done
.y_stop_top:
    mov dword [ecx + P_VY], 0
    jmp .y_done
.y_kill:
    mov ecx, [pt_ptr]
    mov dword [ecx + P_LIFE], 0
    jmp .next
.y_free:
    mov ecx, [pt_ptr]
    mov eax, [pt_ny]
    mov [ecx + P_Y], eax
.y_done:
.next:
    inc dword [pt_i]
    cmp dword [pt_i], PART_N
    jl .lp
    mov eax, [pt_any]
    mov [part_live], eax
.done:
    popad
    ret

; ---------------- draw particles full-res over the upscaled scene ----------------
particles_draw:
    pushad
    cmp dword [part_live], 0
    je .done
    mov dword [pd_i], 0
.lp:
    mov eax, [pd_i]
    imul eax, eax, PART_STRIDE
    add eax, particles
    mov [pd_ptr], eax
    mov ecx, [eax + P_LIFE]
    test ecx, ecx
    jz .next
    mov eax, [eax + P_X]
    mov ebx, [pd_ptr]
    mov ebx, [ebx + P_Y]
    mov ecx, [pd_ptr]
    mov ecx, [ecx + P_Z]
    call project_point
    jc .next
    mov eax, [pp_sx]
    test eax, eax
    js .next
    cmp eax, RENDER_W
    jge .next
    mov ebx, [pp_sy]
    test ebx, ebx
    js .next
    cmp ebx, RENDER_H
    jge .next
    ; occlusion vs z-buffer (1/z: bigger = closer)
    mov edx, ebx
    imul edx, edx, RENDER_W
    add edx, eax
    mov ecx, [zbuf + edx*4]
    mov edx, [hl_proj + 8]
    cmp edx, ecx
    jb .next
    mov [pd_sx], eax
    mov [pd_sy], ebx
    ; fade factor (last 8 ticks)
    mov esi, [pd_ptr]
    mov ecx, [esi + P_LIFE]
    mov edx, 256
    cmp ecx, 8
    jge .f_ok
    mov edx, ecx
    shl edx, 5
.f_ok:
    mov eax, [esi + P_COL]
    mov ecx, eax
    shr ecx, 16
    and ecx, 255
    imul ecx, edx
    shr ecx, 8
    cmp ecx, 255
    jbe .r_ok
    mov ecx, 255
.r_ok:
    shl ecx, 16
    mov [pd_c], ecx
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    imul ecx, edx
    shr ecx, 8
    cmp ecx, 255
    jbe .g_ok
    mov ecx, 255
.g_ok:
    shl ecx, 8
    or [pd_c], ecx
    mov ecx, eax
    and ecx, 255
    imul ecx, edx
    shr ecx, 8
    cmp ecx, 255
    jbe .b_ok
    mov ecx, 255
.b_ok:
    or [pd_c], ecx
    ; rect = 2*screen coords, size px centered
    mov eax, [pd_sx]
    shl eax, 1
    mov ecx, [esi + P_SIZE]
    mov edx, ecx
    shr edx, 1
    sub eax, edx
    mov [pd_x], eax
    mov eax, [pd_sy]
    shl eax, 1
    sub eax, edx
    mov ebx, eax
    ; clip X
    mov eax, [pd_x]
    test eax, eax
    jns .xok
    add ecx, eax
    xor eax, eax
.xok:
    mov edx, eax
    add edx, ecx
    cmp edx, SCREEN_W
    jle .xok2
    mov edx, SCREEN_W
    sub edx, eax
    mov ecx, edx
.xok2:
    test ecx, ecx
    jle .next
    mov [pd_x], eax
    mov [pd_w], ecx
    ; clip Y
    mov ecx, [esi + P_SIZE]
    test ebx, ebx
    jns .yok
    add ecx, ebx
    xor ebx, ebx
.yok:
    mov edx, ebx
    add edx, ecx
    cmp edx, SCREEN_H
    jle .yok2
    mov edx, SCREEN_H
    sub edx, ebx
    mov ecx, edx
.yok2:
    test ecx, ecx
    jle .next
    mov [pd_h], ecx
    ; fill
    mov eax, ebx
    imul eax, eax, SCREEN_W
    add eax, [pd_x]
    shl eax, 2
    add eax, [lfb_base]
    mov [pd_row], eax
    mov dword [pd_dy], 0
.row:
    mov edi, [pd_row]
    mov ecx, [pd_w]
    mov eax, [pd_c]
    rep stosd
    add dword [pd_row], SCREEN_W * 4
    inc dword [pd_dy]
    mov eax, [pd_dy]
    cmp eax, [pd_h]
    jl .row
.next:
    inc dword [pd_i]
    cmp dword [pd_i], PART_N
    jl .lp
.done:
    popad
    ret
