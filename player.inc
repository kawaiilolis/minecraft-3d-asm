; =====================================================================
;  MINECRAFT 3D ASM - player: camera, input, physics, raycast, editing
; =====================================================================

; ---------------- camera basis vectors ----------------
update_camera:
    pushad
    mov eax, [player_yaw]
    call sin16
    mov [cam_sy], eax
    mov eax, [player_yaw]
    call cos16
    mov [cam_cy], eax
    mov eax, [player_pitch]
    call sin16
    mov [cam_sp], eax
    mov eax, [player_pitch]
    call cos16
    mov [cam_cp], eax
    ; F = (sy*cp, sp, cy*cp)
    mov eax, [cam_sy]
    imul dword [cam_cp]
    shrd eax, edx, 16
    mov [cam_fx], eax
    mov eax, [cam_sp]
    mov [cam_fy], eax
    mov eax, [cam_cy]
    imul dword [cam_cp]
    shrd eax, edx, 16
    mov [cam_fz], eax
    ; R = (cy, 0, -sy)
    mov eax, [cam_cy]
    mov [cam_rx], eax
    mov dword [cam_ry], 0
    mov eax, [cam_sy]
    neg eax
    mov [cam_rz], eax
    ; U = (-sp*sy, cp, -sp*cy)
    mov eax, [cam_sp]
    imul dword [cam_sy]
    shrd eax, edx, 16
    neg eax
    mov [cam_ux], eax
    mov eax, [cam_cp]
    mov [cam_uy], eax
    mov eax, [cam_sp]
    imul dword [cam_cy]
    shrd eax, edx, 16
    neg eax
    mov [cam_uz], eax
    popad
    ret

; ---------------- input (per frame, play state) ----------------
handle_input:
    pushad
    ; ---- mouse look ----
    mov eax, [mouse_dx]
    mov dword [mouse_dx], 0
    imul eax, eax, 40
    add [player_yaw], eax
    mov eax, [mouse_dy]
    mov dword [mouse_dy], 0
    imul eax, eax, 40
    add [player_pitch], eax
    ; ---- arrow keys look ----
    mov ecx, [frame_dt]
    imul ecx, ecx, 32
    cmp byte [keys_ext + 0x4B], 0
    je .no_left
    sub [player_yaw], ecx
.no_left:
    cmp byte [keys_ext + 0x4D], 0
    je .no_right
    add [player_yaw], ecx
.no_right:
    cmp byte [keys_ext + 0x48], 0
    je .no_up
    add [player_pitch], ecx
.no_up:
    cmp byte [keys_ext + 0x50], 0
    je .no_down
    sub [player_pitch], ecx
.no_down:
    and dword [player_yaw], 0xFFFF
    cmp dword [player_pitch], 16192
    jle .p_hi
    mov dword [player_pitch], 16192
.p_hi:
    cmp dword [player_pitch], -16192
    jge .p_lo
    mov dword [player_pitch], -16192
.p_lo:
    ; ---- hotbar 1..9 (scancodes 0x02..0x0A) ----
    xor ecx, ecx
.hk:
    mov eax, ecx
    add eax, 0x02
    cmp byte [keys_press + eax], 0
    je .hk_next
    mov byte [keys_press + eax], 0
    mov [hotbar_sel], cl
.hk_next:
    inc ecx
    cmp ecx, HOTBAR_N
    jl .hk
    ; ---- mouse wheel cycles hotbar selection ----
    mov eax, [mouse_wheel]
    mov dword [mouse_wheel], 0
    test eax, eax
    jz .no_wheel
    mov ecx, [hotbar_sel]
.wl:
    test eax, eax
    js .wl_down
    dec ecx
    jns .wl_step
    mov ecx, HOTBAR_N - 1
    jmp .wl_step
.wl_down:
    inc ecx
    cmp ecx, HOTBAR_N
    jl .wl_step
    xor ecx, ecx
.wl_step:
    test eax, eax
    js .wl_inc
    dec eax
    jmp .wl_next
.wl_inc:
    inc eax
.wl_next:
    test eax, eax
    jnz .wl
    mov [hotbar_sel], ecx
.no_wheel:
    ; ---- R: use held item ----
    cmp byte [keys_press + 0x13], 0
    je .no_use
    mov byte [keys_press + 0x13], 0
    movzx eax, byte [hotbar_sel]
    movzx eax, byte [hotbar + eax]
    cmp eax, NUM_BLOCKS
    jb .no_use
    mov dword [swing_t], 18
    call use_item
.no_use:
    ; ---- F: toggle fly ----
    cmp byte [keys_press + 0x21], 0
    je .no_fly
    mov byte [keys_press + 0x21], 0
    xor byte [fly_mode], 1
    mov dword [player_vy], 0
.no_fly:
    ; ---- attack / break: mouse left or Q ----
    cmp byte [mouse_lpress], 0
    jne .do_break
    cmp byte [keys_press + 0x10], 0
    je .no_break
    mov byte [keys_press + 0x10], 0
.do_break:
    mov byte [mouse_lpress], 0
    mov dword [swing_t], 18
    call pick_block
    mov [pk_ok], eax
    test eax, eax
    jnz .pb_t_ok
    mov dword [hit_t], 0x7FFFFFFF
.pb_t_ok:
    call raycast_mob
    test eax, eax
    js .try_block
    mov ecx, [mob_hit_t]
    cmp ecx, [hit_t]
    jge .try_block
    call attack_mob
    jmp .no_break
.try_block:
    cmp dword [pk_ok], 0
    je .no_break
    mov eax, [hit_x]
    mov ebx, [hit_y]
    mov ecx, [hit_z]
    xor edx, edx
    call set_block
    mov eax, [hit_x]
    mov ebx, [hit_y]
    mov ecx, [hit_z]
    mov edx, [hit_blk]
    call spawn_break_particles
    mov eax, [hit_x]
    mov ebx, [hit_y]
    mov ecx, [hit_z]
    call mark_dirty_block
    call water_wake
    call rebuild_dirty_all
.no_break:
    ; ---- place: mouse right only ----
    cmp byte [mouse_rpress], 0
    je .no_place
    mov byte [mouse_rpress], 0
    call place_block
.no_place:
    popad
    ret

; ---------------- collision test ----------------
; EAX=x, EBX=y, ECX=z (16.16) -> EAX=1 if collides
collides:
    push ebx
    push ecx
    push edx
    push esi
    push edi
    push ebp
    mov [col_x], eax
    mov [col_y], ebx
    mov [col_z], ecx
    ; x0 = (x - 0.3 + 2) >> 16 ; x1 = (x + 0.3 - 2) >> 16
    mov eax, [col_x]
    sub eax, 0x4CCD
    add eax, 2
    sar eax, 16
    mov [col_x0], eax
    mov eax, [col_x]
    add eax, 0x4CCD
    sub eax, 2
    sar eax, 16
    mov [col_x1], eax
    mov eax, [col_y]
    sar eax, 16
    mov [col_y0], eax
    mov eax, [col_y]
    add eax, 0x1CCCD
    sub eax, 2
    sar eax, 16
    mov [col_y1], eax
    mov eax, [col_z]
    sub eax, 0x4CCD
    add eax, 2
    sar eax, 16
    mov [col_z0], eax
    mov eax, [col_z]
    add eax, 0x4CCD
    sub eax, 2
    sar eax, 16
    mov [col_z1], eax

    mov ebp, [col_y0]
.y:
    mov edi, [col_z0]
.z:
    mov esi, [col_x0]
.x:
    ; bounds
    cmp esi, 0
    jl .hit
    cmp esi, WORLD_X
    jge .hit
    cmp edi, 0
    jl .hit
    cmp edi, WORLD_Z
    jge .hit
    mov eax, ebp
    cmp eax, 0
    jl .hit
    cmp eax, WORLD_Y
    jge .next_x
    ; index = (z*WORLD_X + x)*WORLD_Y + y
    mov eax, edi
    shl eax, WORLD_XS
    add eax, esi
    imul eax, eax, WORLD_Y
    add eax, ebp
    movzx eax, byte [world + eax]
    test eax, eax
    jz .next_x
    cmp eax, BLK_WATER
    je .next_x
    cmp eax, BLK_WFLOW
    jae .next_x
    jmp .hit
.next_x:
    inc esi
    cmp esi, [col_x1]
    jle .x
    inc edi
    cmp edi, [col_z1]
    jle .z
    inc ebp
    cmp ebp, [col_y1]
    jle .y
    xor eax, eax
    jmp .out
.hit:
    mov eax, 1
.out:
    pop ebp
    pop edi
    pop esi
    pop edx
    pop ecx
    pop ebx
    ret

; ---------------- one physics tick (10 ms) ----------------
physics_tick:
    pushad
    ; ---- hurt flash / damage immunity timers ----
    cmp dword [player_hurt], 0
    je .no_hurt_t
    dec dword [player_hurt]
.no_hurt_t:
    cmp dword [player_iframe], 0
    je .no_iframe
    dec dword [player_iframe]
.no_iframe:
    cmp dword [swing_t], 0
    je .no_swing_t
    dec dword [swing_t]
.no_swing_t:
    ; ---- horizontal velocity target ----
    mov dword [pl_vx], 0
    mov dword [pl_vz], 0
    mov eax, 0                      ; forward input
    cmp byte [keys + 0x11], 0       ; W
    je .no_w
    inc eax
.no_w:
    cmp byte [keys + 0x1F], 0       ; S
    je .no_s
    dec eax
.no_s:
    mov [in_f], eax
    mov ebx, 0                      ; right input
    cmp byte [keys + 0x20], 0       ; D
    je .no_d
    inc ebx
.no_d:
    cmp byte [keys + 0x1E], 0       ; A
    je .no_a
    dec ebx
.no_a:
    mov [in_r], ebx
    ; speed
    mov ecx, 2949                   ; walk 4.5 b/s
    cmp byte [fly_mode], 0
    je .not_fly_spd
    mov ecx, 7200                   ; fly 11 b/s
    jmp .spd_ok
.not_fly_spd:
    cmp byte [keys + 0x2A], 0       ; LShift
    jne .sprint
    cmp byte [keys + 0x36], 0       ; RShift
    je .spd_ok
.sprint:
    mov ecx, 4587                   ; sprint 7 b/s
.spd_ok:
    mov [pl_speed], ecx
    ; vx = (sy*f + cy*r) * speed >> 16
    mov eax, [cam_sy]
    imul eax, [in_f]
    mov ebx, [cam_cy]
    imul ebx, [in_r]
    add eax, ebx
    imul eax, ecx
    sar eax, 16
    mov [pl_vx], eax
    ; vz = (cy*f - sy*r) * speed >> 16
    mov eax, [cam_cy]
    imul eax, [in_f]
    mov ebx, [cam_sy]
    imul ebx, [in_r]
    sub eax, ebx
    imul eax, ecx
    sar eax, 16
    mov [pl_vz], eax

    ; ---- water check (feet + 0.7) ----
    mov eax, [player_x]
    sar eax, 16
    mov ebx, [player_y]
    add ebx, 0x0B333
    sar ebx, 16
    mov ecx, [player_z]
    sar ecx, 16
    call get_block
    xor edx, edx
    cmp al, BLK_WATER
    je .feet_wet
    cmp al, BLK_WFLOW
    jb .feet_dry
.feet_wet:
    mov edx, 1
.feet_dry:
    mov [in_water], dl

    ; ---- lava contact damage ----
    mov eax, [player_x]
    sar eax, 16
    mov ebx, [player_y]
    add ebx, 0x03333
    sar ebx, 16
    mov ecx, [player_z]
    sar ecx, 16
    call get_block
    cmp al, BLK_LAVA
    jne .no_lava
    mov eax, 3
    call hurt_player
.no_lava:

    ; ---- vertical velocity ----
    cmp byte [fly_mode], 0
    je .not_fly
    mov dword [player_vy], 0
    cmp byte [keys + 0x39], 0       ; space up
    je .fly_nup
    add dword [player_vy], 5200
.fly_nup:
    cmp byte [keys + 0x2A], 0       ; shift down
    jne .fly_dn
    cmp byte [keys + 0x1D], 0       ; ctrl down
    je .not_fly
.fly_dn:
    sub dword [player_vy], 5200
    jmp .not_fly
.not_fly:
    cmp byte [fly_mode], 0
    jne .vert_done
    cmp byte [in_water], 0
    je .air_phys
    ; water physics
    sub dword [player_vy], 55
    cmp dword [player_vy], -1250
    jge .w_noclamp
    mov dword [player_vy], -1250
.w_noclamp:
    cmp byte [keys + 0x39], 0
    je .vert_done
    ; swim up; once the head is above the surface launch hard so the
    ; player can hop out of the water onto a 1-block-high shore
    mov eax, [player_x]
    sar eax, 16
    mov ebx, [player_y]
    add ebx, 0x1B333                ; head height 1.7 blocks
    sar ebx, 16
    mov ecx, [player_z]
    sar ecx, 16
    call get_block
    mov dword [player_vy], 7200     ; surface launch: apex ~2.1 blocks
    cmp al, BLK_WATER
    je .swim_sub
    cmp al, BLK_WFLOW
    jb .vert_done
.swim_sub:
    mov dword [player_vy], 2600     ; submerged swim up (~4 blocks/s)
    jmp .vert_done
.air_phys:
    sub dword [player_vy], 183
    cmp dword [player_vy], -11796
    jge .a_noclamp
    mov dword [player_vy], -11796
.a_noclamp:
    cmp byte [keys + 0x39], 0
    je .vert_done
    cmp byte [on_ground], 0
    je .vert_done
    mov dword [player_vy], 6400     ; apex ~1.7 blocks: clears a 1-block ledge comfortably
    mov byte [on_ground], 0
.vert_done:

    ; ---- move X ----
    mov eax, [pl_vx]
    test eax, eax
    jz .mx_done
    add eax, [player_x]
    mov [pl_nx], eax
    mov ebx, [player_y]
    mov ecx, [player_z]
    call collides
    test eax, eax
    jz .mx_ok
    ; snap against wall
    cmp dword [pl_vx], 0
    jl .mx_neg
    mov eax, [player_x]
    add eax, 0x4CCD
    sar eax, 16
    inc eax
    shl eax, 16
    sub eax, 0x4CCD
    sub eax, 2
    mov [player_x], eax
    jmp .mx_done
.mx_neg:
    mov eax, [player_x]
    sub eax, 0x4CCD
    sar eax, 16
    shl eax, 16
    add eax, 0x4CCD
    add eax, 2
    mov [player_x], eax
    jmp .mx_done
.mx_ok:
    mov eax, [pl_nx]
    mov [player_x], eax
.mx_done:

    ; ---- move Z ----
    mov eax, [pl_vz]
    test eax, eax
    jz .mz_done
    add eax, [player_z]
    mov [pl_nz], eax
    mov eax, [player_x]
    mov ebx, [player_y]
    mov ecx, [pl_nz]
    call collides
    test eax, eax
    jz .mz_ok
    cmp dword [pl_vz], 0
    jl .mz_neg
    mov eax, [player_z]
    add eax, 0x4CCD
    sar eax, 16
    inc eax
    shl eax, 16
    sub eax, 0x4CCD
    sub eax, 2
    mov [player_z], eax
    jmp .mz_done
.mz_neg:
    mov eax, [player_z]
    sub eax, 0x4CCD
    sar eax, 16
    shl eax, 16
    add eax, 0x4CCD
    add eax, 2
    mov [player_z], eax
    jmp .mz_done
.mz_ok:
    mov eax, [pl_nz]
    mov [player_z], eax
.mz_done:

    ; ---- move Y ----
    mov byte [on_ground], 0
    mov eax, [player_y]
    add eax, [player_vy]
    mov [pl_ny], eax
    mov eax, [player_x]
    mov ebx, [pl_ny]
    mov ecx, [player_z]
    call collides
    test eax, eax
    jz .my_ok
    cmp dword [player_vy], 0
    jge .my_ceil
    ; landed: feet on top of block below
    mov eax, [pl_ny]
    sar eax, 16
    inc eax
    shl eax, 16
    mov [player_y], eax
    mov byte [on_ground], 1
    mov dword [player_vy], 0
    jmp .my_done
.my_ceil:
    ; hit ceiling
    mov eax, [pl_ny]
    add eax, 0x1CCCD
    sar eax, 16
    shl eax, 16
    sub eax, 0x1CCCD
    mov [player_y], eax
    mov dword [player_vy], 0
    jmp .my_done
.my_ok:
    mov eax, [pl_ny]
    mov [player_y], eax
.my_done:
    ; ---- held viewmodel walk-bob phase (ramps in when walking, out when idle) ----
    cmp byte [fly_mode], 0
    jne .bob_down
    cmp byte [on_ground], 0
    je .bob_down
    mov eax, [pl_vx]
    or eax, [pl_vz]
    jz .bob_down
    add dword [walk_phase], 1400
    cmp dword [bob_amp], 64
    jge .bob_done
    inc dword [bob_amp]
    jmp .bob_done
.bob_down:
    cmp dword [bob_amp], 0
    jle .bob_done
    dec dword [bob_amp]
.bob_done:
    popad
    ret

; ---------------- block picking (DDA) ----------------
; fills hit_x, hit_y, hit_z, hit_dir, hit_blk; returns eax=1 hit / 0 miss
pick_block:
    pushad
    pushfd
    ; eye position
    mov eax, [player_x]
    mov [pk_x], eax
    mov eax, [player_y]
    add eax, 0x19EB8                ; eye height 1.62
    mov [pk_y], eax
    mov eax, [player_z]
    mov [pk_z], eax
    ; starting cell
    mov eax, [pk_x]
    sar eax, 16
    mov [pk_cx], eax
    mov eax, [pk_y]
    sar eax, 16
    mov [pk_cy], eax
    mov eax, [pk_z]
    sar eax, 16
    mov [pk_cz], eax

    ; ---- X axis ----
    mov eax, [cam_fx]
    mov [pk_d], eax
    mov ecx, [pk_x]
    mov edx, [pk_cx]
    shl edx, 16
    call pk_axis_setup
    mov eax, [pk_tmax]
    mov [pk_tmx], eax
    mov eax, [pk_tdel]
    mov [pk_tdx], eax
    mov eax, [pk_step]
    mov [pk_sx], eax
    ; ---- Y axis ----
    mov eax, [cam_fy]
    mov [pk_d], eax
    mov ecx, [pk_y]
    mov edx, [pk_cy]
    shl edx, 16
    call pk_axis_setup
    mov eax, [pk_tmax]
    mov [pk_tmy], eax
    mov eax, [pk_tdel]
    mov [pk_tdy], eax
    mov eax, [pk_step]
    mov [pk_sy2], eax
    ; ---- Z axis ----
    mov eax, [cam_fz]
    mov [pk_d], eax
    mov ecx, [pk_z]
    mov edx, [pk_cz]
    shl edx, 16
    call pk_axis_setup
    mov eax, [pk_tmax]
    mov [pk_tmz], eax
    mov eax, [pk_tdel]
    mov [pk_tdz], eax
    mov eax, [pk_step]
    mov [pk_sz], eax

    mov ecx, 28
.step:
    ; find min of tmx, tmy, tmz
    mov eax, [pk_tmx]
    mov ebx, 0                      ; axis 0
    cmp eax, [pk_tmy]
    jle .c1
    mov eax, [pk_tmy]
    mov ebx, 1
.c1:
    cmp eax, [pk_tmz]
    jle .c2
    mov eax, [pk_tmz]
    mov ebx, 2
.c2:
    mov [pk_t], eax
    cmp eax, 6 * 65536
    jg .miss
    cmp ebx, 0
    jne .not_x
    mov edx, [pk_sx]
    add [pk_cx], edx
    mov edx, [pk_tdx]
    add [pk_tmx], edx
    ; face: if step +1 -> hit -X face (DIR_NX=1), else +X (0)
    mov edx, DIR_NX
    test dword [pk_sx], 0x80000000
    jz .fx_ok
    mov edx, DIR_PX
.fx_ok:
    mov [pk_face], edx
    jmp .check
.not_x:
    cmp ebx, 1
    jne .not_y
    mov edx, [pk_sy2]
    add [pk_cy], edx
    mov edx, [pk_tdy]
    add [pk_tmy], edx
    mov edx, DIR_NY
    test dword [pk_sy2], 0x80000000
    jz .fy_ok
    mov edx, DIR_PY
.fy_ok:
    mov [pk_face], edx
    jmp .check
.not_y:
    mov edx, [pk_sz]
    add [pk_cz], edx
    mov edx, [pk_tdz]
    add [pk_tmz], edx
    mov edx, DIR_NZ
    test dword [pk_sz], 0x80000000
    jz .fz_ok
    mov edx, DIR_PZ
.fz_ok:
    mov [pk_face], edx
.check:
    mov eax, [pk_cx]
    test eax, eax
    js .miss
    cmp eax, WORLD_X
    jge .miss
    mov ebx, [pk_cy]
    test ebx, ebx
    js .miss
    cmp ebx, WORLD_Y
    jge .miss
    mov edx, [pk_cz]
    test edx, edx
    js .miss
    cmp edx, WORLD_Z
    jge .miss
    imul edx, edx, WORLD_X * WORLD_Y
    imul eax, eax, WORLD_Y
    add edx, eax
    add edx, ebx
    movzx eax, byte [world + edx]
    test eax, eax
    jz .next
    cmp eax, BLK_WATER
    je .next
    cmp eax, BLK_WFLOW
    jae .next
    ; hit! (eax = block)
    mov edi, eax
    mov eax, [pk_cx]
    mov [hit_x], eax
    mov eax, [pk_cy]
    mov [hit_y], eax
    mov eax, [pk_cz]
    mov [hit_z], eax
    mov edx, [pk_face]
    mov [hit_dir], edx
    mov [hit_blk], edi
    mov edx, [pk_t]
    mov [hit_t], edx
    popfd
    popad
    mov eax, 1
    ret
.next:
    dec ecx
    jnz .step
.miss:
    mov dword [hit_t], 0x7FFFFFFF
    popfd
    popad
    xor eax, eax
    ret

; pk_axis_setup: EAX=dir(16.16), ECX=pos(16.16), EDX=cell<<16
; -> pk_step, pk_tmax, pk_tdel (all 32-bit)
pk_axis_setup:
    push ebx
    push eax
    test eax, eax
    jnz .nz
    mov dword [pk_step], 0
    mov dword [pk_tmax], 0x7FFFFFFF
    mov dword [pk_tdel], 0x7FFFFFFF
    jmp .done
.nz:
    test eax, eax
    js .neg
    mov dword [pk_step], 1
    add edx, 65536                  ; next boundary (cell+1)<<16
    ; tmax = ((edx - ecx) << 16) / dir
    mov eax, edx
    sub eax, ecx
    mov ecx, eax
    shr ecx, 16
    mov [pk_hi], ecx
    shl eax, 16
    ; dividend = pk_hi:eax ; divisor = dir
    mov ebx, [pk_d]
    cmp ebx, 64
    jge .dpos_ok
    mov ebx, 64
.dpos_ok:
    mov edx, [pk_hi]
    div ebx
    mov [pk_tmax], eax
    ; tdel = (1<<32) / dir
    mov edx, 1
    xor eax, eax
    div ebx
    mov [pk_tdel], eax
    jmp .done
.neg:
    mov dword [pk_step], -1
    ; tmax = ((ecx - edx) << 16) / -dir
    mov eax, ecx
    sub eax, edx
    mov ecx, eax
    shr ecx, 16
    mov [pk_hi], ecx
    shl eax, 16
    mov ebx, [pk_d]
    neg ebx
    cmp ebx, 64
    jge .dneg_ok
    mov ebx, 64
.dneg_ok:
    mov edx, [pk_hi]
    div ebx
    mov [pk_tmax], eax
    mov edx, 1
    xor eax, eax
    div ebx
    mov [pk_tdel], eax
.done:
    pop eax
    pop ebx
    ret

; ---------------- place block at hit + normal ----------------
place_block:
    pushad
    movzx eax, byte [hotbar_sel]
    movzx eax, byte [hotbar + eax]
    cmp eax, NUM_BLOCKS
    jb .is_block
    mov dword [swing_t], 18
    call use_item
    jmp .done
.is_block:
    call pick_block
    test eax, eax
    jz .done
    mov eax, [hit_x]
    mov ebx, [hit_y]
    mov ecx, [hit_z]
    mov edx, [hit_dir]
    cmp edx, DIR_PX
    jne .n1
    inc eax
    jmp .got
.n1:
    cmp edx, DIR_NX
    jne .n2
    dec eax
    jmp .got
.n2:
    cmp edx, DIR_PY
    jne .n3
    inc ebx
    jmp .got
.n3:
    cmp edx, DIR_NY
    jne .n4
    dec ebx
    jmp .got
.n4:
    cmp edx, DIR_PZ
    jne .n5
    inc ecx
    jmp .got
.n5:
    dec ecx
.got:
    ; bounds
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
    mov [pl_tx], eax
    mov [pl_ty], ebx
    mov [pl_tz], ecx
    ; only air/water replaceable
    call get_block
    test al, al
    jz .free
    cmp al, BLK_WATER
    je .free
    cmp al, BLK_WFLOW
    jae .free_nocheck
    jmp .done
.free_nocheck:
    jmp .free
.free:
    ; AABB overlap test with player: block [tx,tx+1] etc vs player box
    ; px + 0.3 > tx && px - 0.3 < tx+1 && pz + 0.3 > tz && pz - 0.3 < tz+1
    ; && py + 1.8 > ty && py < ty+1
    mov eax, [pl_tx]
    shl eax, 16
    mov ebx, eax
    add ebx, 65536                  ; bx1
    mov ecx, [player_x]
    add ecx, 0x4CCD
    cmp ecx, eax
    jle .ok
    mov ecx, [player_x]
    sub ecx, 0x4CCD
    cmp ecx, ebx
    jge .ok
    ; Z
    mov eax, [pl_tz]
    shl eax, 16
    mov ebx, eax
    add ebx, 65536
    mov ecx, [player_z]
    add ecx, 0x4CCD
    cmp ecx, eax
    jle .ok
    mov ecx, [player_z]
    sub ecx, 0x4CCD
    cmp ecx, ebx
    jge .ok
    ; Y
    mov eax, [pl_ty]
    shl eax, 16
    mov ebx, eax
    add ebx, 65536
    mov ecx, [player_y]
    add ecx, 0x1CCCD
    cmp ecx, eax
    jle .ok
    mov ecx, [player_y]
    cmp ecx, ebx
    jge .ok
    jmp .done                       ; intersects player
.ok:
    mov eax, [pl_tx]
    mov ebx, [pl_ty]
    mov ecx, [pl_tz]
    movzx edx, byte [hotbar_sel]
    movzx edx, byte [hotbar + edx]
    call set_block
    mov eax, [pl_tx]
    mov ebx, [pl_ty]
    mov ecx, [pl_tz]
    call mark_dirty_block
    call water_wake
    call rebuild_dirty_all
    ; placing water? wake finished above; hit-created flow is driven by queue
.done:
    popad
    ret

; ---------------- hurt player: EAX = damage ----------------
; Honors brief damage immunity; respawns at spawn when HP hits 0.
hurt_player:
    pushad
    cmp dword [player_iframe], 0
    jg .done
    mov ecx, eax
    sub [player_hp], ecx
    mov dword [player_hurt], 22
    mov dword [player_iframe], PLAYER_IFRAME
    cmp dword [player_hp], 0
    jg .done
    call find_spawn
    mov dword [player_hp], PLAYER_HP_MAX
    mov dword [player_vy], 0
    mov dword [player_hurt], 40
    mov dword [player_iframe], 50
    mov byte [on_ground], 0
    mov byte [in_water], 0
.done:
    popad
    ret
