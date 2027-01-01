; =====================================================================
;  MINECRAFT 3D ASM - mobs: LCG rng, spawn, wander AI, knockback,
;  ray pick, attack, box rendering (reuses render.inc macros)
;  Included AFTER render.inc (needs EDGE_SETUP/SCAN_SEG/CLIP_POLY/etc.)
; =====================================================================

mob_rand:
    mov eax, [mob_rng]
    imul eax, eax, 1664525
    add eax, 1013904223
    mov [mob_rng], eax
    ret

; atan2_16: EAX=dx, ECX=dz (16.16 signed) -> EAX angle (65536=360, 0=+Z, 16384=+X)
atan2_16:
    push ebx
    push ecx
    push edx
    push esi
    push edi
    push ebp
    mov edx, ecx                    ; x = dz
    mov dword [at2_z], 0
    test edx, edx
    jns .xpos
    neg edx                         ; x < 0: rotate 180 deg so CORDIC vectoring converges
    neg eax
    mov dword [at2_z], 32768
.xpos:
    mov [at2_y], eax
    mov [at2_x], edx
    xor ecx, ecx
.lp:
    mov esi, [at2_x]
    mov edi, [at2_y]
    mov eax, edi
    sar eax, cl
    mov edx, esi
    sar edx, cl
    test edi, edi
    js .neg
    add esi, eax
    sub edi, edx
    mov eax, [atan_tab + ecx*4]
    add [at2_z], eax
    jmp .st
.neg:
    sub esi, eax
    add edi, edx
    mov eax, [atan_tab + ecx*4]
    sub [at2_z], eax
.st:
    mov [at2_x], esi
    mov [at2_y], edi
    inc ecx
    cmp ecx, 16
    jl .lp
    mov eax, [at2_z]
    pop ebp
    pop edi
    pop esi
    pop edx
    pop ecx
    pop ebx
    ret

; ---------------- place one mob at a random spot near the player ----------------
; EDI = mob pointer. Keeps MOB_TYPE, resets the rest. Clobbers all.
; Validates: surface is real ground (never water/lava/tree), surface y >= SEA_Y+1,
; and enough air headroom for the mob. Hostiles keep >= MOB_SPAWN_DIST_HOSTILE blocks.
mob_place_random:
    mov [mpr_ptr], edi
    mov dword [mpr_try], 48
.retry:
    call mob_rand
    mov ecx, eax
    and ecx, 31
    sub ecx, 16                     ; dx blocks -16..15
    mov ebx, eax
    shr ebx, 5
    and ebx, 31
    sub ebx, 16                     ; dz blocks -16..15
    ; minimum distance: 4 blocks normally, 12 for hostiles (Chebyshev)
    mov esi, 4
    mov eax, [mpr_ptr]
    mov eax, [eax + MOB_TYPE]
    cmp dword [mob_aggr_tab + eax*4], 0
    je .mind_ok
    mov esi, MOB_SPAWN_DIST_HOSTILE
.mind_ok:
    mov eax, ecx
    iabs eax
    cmp eax, esi
    jge .dist_ok
    mov eax, ebx
    iabs eax
    cmp eax, esi
    jl .next
.dist_ok:
    ; x block
    mov eax, [player_x]
    sar eax, 16
    add eax, ecx
    cmp eax, 2
    jge .xlo_ok
    mov eax, 2
.xlo_ok:
    cmp eax, WORLD_X - 3
    jle .xhi_ok
    mov eax, WORLD_X - 3
.xhi_ok:
    mov [mpr_x], eax
    ; z block
    mov eax, [player_z]
    sar eax, 16
    add eax, ebx
    cmp eax, 2
    jge .zlo_ok
    mov eax, 2
.zlo_ok:
    cmp eax, WORLD_Z - 3
    jle .zhi_ok
    mov eax, WORLD_Z - 3
.zhi_ok:
    mov [mpr_z], eax
    ; scan down: first non-air block = surface (so tree canopy is always hit first)
    mov ebx, WORLD_Y - 4
.scan:
    mov eax, [mpr_x]
    mov ecx, [mpr_z]
    call get_block
    test al, al
    jnz .found
    dec ebx
    jns .scan
    jmp .next
.found:
    ; reject water / flowing water / lava / leaves / wood logs
    cmp al, BLK_WATER
    je .next
    cmp al, BLK_WFLOW
    jae .next
    cmp al, BLK_LAVA
    je .next
    cmp al, BLK_LEAVES
    je .next
    cmp al, BLK_WOOD
    je .next
    cmp ebx, SEA_Y + 1
    jl .next
    ; headroom: cells above the surface must all be air for the mob's height
    mov [mpr_y], ebx
    mov edx, [mpr_ptr]
    mov eax, [edx + MOB_TYPE]
    mov eax, [mob_height_tab + eax*4]
    add eax, 65535
    shr eax, 16
    test eax, eax
    jnz .hc_ok
    mov eax, 1
.hc_ok:
    mov [mpr_hc], eax
.hc_lp:
    inc ebx
    mov eax, [mpr_x]
    mov ecx, [mpr_z]
    call get_block
    test al, al
    jnz .next
    dec dword [mpr_hc]
    jnz .hc_lp
    ; placed: stand one block above the ground cell
    mov ebx, [mpr_y]
    mov edi, [mpr_ptr]
    mov dword [edi + MOB_VY], 0
    mov dword [edi + MOB_HP], 20
    mov dword [edi + MOB_STATE], 1
    mov dword [edi + MOB_HURT], 0
    mov dword [edi + MOB_KVX], 0
    mov dword [edi + MOB_KVZ], 0
    mov dword [edi + MOB_WALK], 0
    mov dword [edi + MOB_ANIM], 0
    mov dword [edi + MOB_ATKCD], 0
    lea eax, [ebx + 1]
    shl eax, 16
    mov [edi + MOB_MY], eax
    call mob_rand
    mov ecx, eax
    mov edx, [mpr_x]
    shl edx, 16
    mov esi, ecx
    and esi, 0xFFFF
    add edx, esi
    mov [edi + MOB_MX], edx
    shr ecx, 16
    mov edx, [mpr_z]
    shl edx, 16
    add edx, ecx
    mov [edi + MOB_MZ], edx
    call mob_rand
    mov ecx, eax
    shr ecx, 4
    and ecx, 3
    shl ecx, 14
    mov [edi + MOB_YAW], ecx
    shr eax, 8
    and eax, 127
    add eax, 90
    mov [edi + MOB_TIMER], eax
    ret
.next:
    dec dword [mpr_try]
    jnz .retry
    ; no valid spot found: stay dormant and retry later (never teleport onto the player)
    mov edi, [mpr_ptr]
    mov dword [edi + MOB_MX], 0
    mov dword [edi + MOB_MY], 0
    mov dword [edi + MOB_MZ], 0
    mov dword [edi + MOB_VY], 0
    mov dword [edi + MOB_HP], 20
    mov dword [edi + MOB_STATE], 0
    mov dword [edi + MOB_HURT], 0
    mov dword [edi + MOB_KVX], 0
    mov dword [edi + MOB_KVZ], 0
    mov dword [edi + MOB_WALK], 0
    mov dword [edi + MOB_ANIM], 0
    mov dword [edi + MOB_ATKCD], 0
    mov dword [edi + MOB_YAW], 0
    mov dword [edi + MOB_TIMER], 200
    ret

; ---------------- spawn all mobs around the player ----------------
spawn_mobs:
    pushad
    mov eax, [ticks]
    imul eax, eax, 2654435761
    xor eax, 0x5A17C0DE
    or eax, 1
    mov [mob_rng], eax
    mov dword [um_i], 0
.sm:
    mov eax, [um_i]
    imul eax, eax, MOB_STRIDE
    add eax, mobs
    mov edi, eax
    mov eax, [um_i]
    xor edx, edx
    mov ecx, 4
    div ecx
    mov [edi + MOB_TYPE], edx
    call mob_place_random
    inc dword [um_i]
    cmp dword [um_i], MOB_N
    jl .sm
    popad
    ret

; ---------------- per physics tick (10 ms) mob AI ----------------
update_mobs:
    pushad
    mov dword [um_i], 0
.loop:
    mov eax, [um_i]
    imul eax, eax, MOB_STRIDE
    add eax, mobs
    mov [um_ptr], eax
    cmp dword [eax + MOB_STATE], 0
    jne .alive
    ; dead: countdown then respawn
    dec dword [eax + MOB_TIMER]
    jg .next
    mov edi, eax
    call mob_place_random
    jmp .next
.alive:
    cmp dword [eax + MOB_HURT], 0
    je .no_hurt
    dec dword [eax + MOB_HURT]
.no_hurt:
    cmp dword [eax + MOB_ATKCD], 0
    je .no_atkcd
    dec dword [eax + MOB_ATKCD]
.no_atkcd:
    ; ---- knockback X ----
    mov ecx, [eax + MOB_KVX]
    test ecx, ecx
    jz .kb_z
    mov edx, [eax + MOB_MX]
    add edx, ecx
    mov [um_nx], edx
    mov eax, edx
    mov ecx, [um_ptr]
    mov ebx, [ecx + MOB_MY]
    mov ecx, [ecx + MOB_MZ]
    call collides
    mov ecx, [um_ptr]
    test eax, eax
    jz .kb_x_ok
    mov dword [ecx + MOB_KVX], 0
    jmp .kb_z
.kb_x_ok:
    mov eax, [um_nx]
    mov [ecx + MOB_MX], eax
.kb_z:
    mov eax, [um_ptr]
    mov ecx, [eax + MOB_KVZ]
    test ecx, ecx
    jz .kb_decay
    mov edx, [eax + MOB_MZ]
    add edx, ecx
    mov [um_ny], edx
    mov ebx, [eax + MOB_MY]
    mov eax, [eax + MOB_MX]
    mov ecx, edx
    call collides
    mov ecx, [um_ptr]
    test eax, eax
    jz .kb_z_ok
    mov dword [ecx + MOB_KVZ], 0
    jmp .kb_decay
.kb_z_ok:
    mov eax, [um_ny]
    mov [ecx + MOB_MZ], eax
.kb_decay:
    mov eax, [um_ptr]
    mov ecx, [eax + MOB_KVX]
    imul ecx, ecx, 3
    sar ecx, 2
    mov [eax + MOB_KVX], ecx
    mov ecx, [eax + MOB_KVZ]
    imul ecx, ecx, 3
    sar ecx, 2
    mov [eax + MOB_KVZ], ecx
    ; ---- hostile chase (zombie / skeleton) ----
    mov ecx, [um_ptr]
    mov edx, [ecx + MOB_TYPE]
    cmp dword [mob_aggr_tab + edx*4], 0
    je .wander
    mov eax, [player_x]
    sub eax, [ecx + MOB_MX]
    mov [um_dx], eax
    mov ebx, [player_z]
    sub ebx, [ecx + MOB_MZ]
    mov [um_dz], ebx
    mov eax, [um_dx]
    iabs eax                        ; NOTE: iabs clobbers EDX -> never pass EDX
    cmp eax, MOB_CHASE_H
    jg .wander
    mov eax, [um_dz]
    iabs eax
    cmp eax, MOB_CHASE_H
    jg .wander
    mov edx, [player_y]
    sub edx, [ecx + MOB_MY]
    mov eax, edx
    iabs eax
    cmp eax, MOB_CHASE_V
    jg .wander
    ; in range: face player
    mov eax, [um_dx]
    mov ecx, [um_dz]
    call atan2_16
    mov ecx, [um_ptr]
    mov [ecx + MOB_YAW], eax
    mov dword [ecx + MOB_TIMER], 4
    ; horizontal distance squared (scaled: 1 block = 256 units, max 12 blk)
    mov eax, [um_dx]
    sar eax, 8
    imul eax, eax
    mov edx, [um_dz]
    sar edx, 8
    imul edx, edx
    add eax, edx
    mov [um_d2], eax
    ; melee attack only when ~1 block away horizontally AND within vertical reach
    cmp eax, MOB_ATK_R2
    jg .chase_move
    mov edx, [player_y]
    sub edx, [ecx + MOB_MY]
    mov eax, edx
    iabs eax
    cmp eax, MOB_ATK_V
    jg .chase_move
    cmp dword [ecx + MOB_ATKCD], 0
    jne .chase_move
    mov eax, MOB_DMG_HOSTILE
    call hurt_player
    mov ecx, [um_ptr]
    mov dword [ecx + MOB_ATKCD], MOB_ATKCD_HOSTILE
.chase_move:
    ; keep ~1 block distance: stop crowding into the player
    cmp dword [um_d2], MOB_STOP_R2
    jg .ai_move
    mov dword [um_moved], 0
    jmp .mz_done
.wander:
    mov eax, [um_ptr]
    ; ---- wander timer ----
    dec dword [eax + MOB_TIMER]
    jg .ai_move
.pick:
    call mob_rand
    shr eax, 4
    and eax, 3
    shl eax, 14
    mov ecx, [um_ptr]
    mov [ecx + MOB_YAW], eax
    call mob_rand
    and eax, 127
    add eax, 90
    mov ecx, [um_ptr]
    mov [ecx + MOB_TIMER], eax
    ; avoid water ahead (0.8 blocks forward, body height)
    mov eax, [ecx + MOB_YAW]
    call sin16
    imul eax, eax, 52429
    sar eax, 16
    mov ecx, [um_ptr]
    add eax, [ecx + MOB_MX]
    sar eax, 16
    mov [um_nx], eax
    mov eax, [ecx + MOB_YAW]
    call cos16
    imul eax, eax, 52429
    sar eax, 16
    mov ecx, [um_ptr]
    add eax, [ecx + MOB_MZ]
    sar eax, 16
    mov [um_ny], eax
    mov ebx, [ecx + MOB_MY]
    add ebx, 32768
    sar ebx, 16
    mov eax, [um_nx]
    mov ecx, [um_ny]
    call get_block
    cmp al, BLK_WATER
    je .avoid_w
    cmp al, BLK_WFLOW
    jb .ai_move
.avoid_w:
    mov ecx, [um_ptr]
    mov dword [ecx + MOB_TIMER], 1
    jmp .next
.ai_move:
    mov dword [um_moved], 0
    mov ecx, [um_ptr]
    mov edx, [ecx + MOB_TYPE]
    mov edx, [mob_speed_tab + edx*4]
    mov [um_spd], edx
    mov eax, [ecx + MOB_YAW]
    call sin16
    imul eax, [um_spd]
    sar eax, 16
    mov [um_vx], eax
    mov ecx, [um_ptr]
    mov eax, [ecx + MOB_YAW]
    call cos16
    imul eax, [um_spd]
    sar eax, 16
    mov [um_vz], eax
    ; ---- move X ----
    mov eax, [um_vx]
    test eax, eax
    jz .mx_done
    mov ecx, [um_ptr]
    add eax, [ecx + MOB_MX]
    mov [um_nx], eax
    mov ebx, [ecx + MOB_MY]
    mov ecx, [ecx + MOB_MZ]
    call collides
    mov ecx, [um_ptr]
    test eax, eax
    jz .mx_ok
    mov dword [ecx + MOB_TIMER], 1
    ; hop over 1-block obstacles
    cmp dword [ecx + MOB_VY], 0
    jne .mx_done
    mov dword [ecx + MOB_VY], MOB_HOP_VY
    jmp .mx_done
.mx_ok:
    mov eax, [um_nx]
    mov [ecx + MOB_MX], eax
    mov dword [um_moved], 1
.mx_done:
    ; ---- move Z ----
    mov eax, [um_vz]
    test eax, eax
    jz .mz_done
    mov ecx, [um_ptr]
    add eax, [ecx + MOB_MZ]
    mov [um_ny], eax
    mov eax, [ecx + MOB_MX]
    mov ebx, [ecx + MOB_MY]
    mov ecx, [um_ny]
    call collides
    mov ecx, [um_ptr]
    test eax, eax
    jz .mz_ok
    mov dword [ecx + MOB_TIMER], 1
    cmp dword [ecx + MOB_VY], 0
    jne .mz_done
    mov dword [ecx + MOB_VY], MOB_HOP_VY
    jmp .mz_done
.mz_ok:
    mov eax, [um_ny]
    mov [ecx + MOB_MZ], eax
    mov dword [um_moved], 1
.mz_done:
    ; ---- walk cycle / leg swing blend ----
    mov ecx, [um_ptr]
    cmp dword [um_moved], 0
    je .anim_dec
    mov eax, [ecx + MOB_WALK]
    add eax, MOB_WALK_INC
    mov [ecx + MOB_WALK], eax
    mov edx, [ecx + MOB_ANIM]
    add edx, 64
    cmp edx, 256
    jle .anim_up
    mov edx, 256
.anim_up:
    mov [ecx + MOB_ANIM], edx
    jmp .anim_done
.anim_dec:
    mov edx, [ecx + MOB_ANIM]
    sub edx, 48
    jns .anim_dn
    xor edx, edx
.anim_dn:
    mov [ecx + MOB_ANIM], edx
.anim_done:
    ; ---- gravity ----
    mov ecx, [um_ptr]
    mov eax, [ecx + MOB_VY]
    sub eax, MOB_GRAV
    cmp eax, -MOB_MAXFALL
    jge .vy_ok
    mov eax, -MOB_MAXFALL
.vy_ok:
    mov [ecx + MOB_VY], eax
    mov ebx, [ecx + MOB_MY]
    add ebx, eax
    mov [um_ny], ebx
    mov eax, [ecx + MOB_MX]
    mov ecx, [ecx + MOB_MZ]
    call collides
    test eax, eax
    jz .fall_ok
    mov ecx, [um_ptr]
    cmp dword [ecx + MOB_VY], 0
    jge .ceil
    mov eax, [um_ny]
    sar eax, 16
    inc eax
    shl eax, 16
    mov [ecx + MOB_MY], eax
    mov dword [ecx + MOB_VY], 0
    jmp .next
.ceil:
    mov dword [ecx + MOB_VY], 0
    jmp .next
.fall_ok:
    mov ecx, [um_ptr]
    mov eax, [um_ny]
    mov [ecx + MOB_MY], eax
.next:
    inc dword [um_i]
    cmp dword [um_i], MOB_N
    jl .loop
    popad
    ret

; ---------------- mob ray pick (50 samples x 0.1 block, reach 5) ----------------
; -> EAX = mob index or -1; [mob_hit_t] = sample t (16.16)
raycast_mob:
    pushad
    mov eax, [player_x]
    mov [rc_ox], eax
    mov eax, [player_y]
    add eax, 0x19EB8
    mov [rc_oy], eax
    mov eax, [player_z]
    mov [rc_oz], eax
    mov dword [rc_step], 1
.step:
    mov ecx, [rc_step]
    cmp ecx, 50
    jg .miss
    imul ecx, ecx, 6554
    mov [rc_t], ecx
    mov eax, [cam_fx]
    imul dword [rc_t]
    shrd eax, edx, 16
    add eax, [rc_ox]
    mov [rc_px], eax
    mov eax, [cam_fy]
    imul dword [rc_t]
    shrd eax, edx, 16
    add eax, [rc_oy]
    mov [rc_py], eax
    mov eax, [cam_fz]
    imul dword [rc_t]
    shrd eax, edx, 16
    add eax, [rc_oz]
    mov [rc_pz], eax
    mov dword [rc_i], 0
.mob:
    mov eax, [rc_i]
    cmp eax, MOB_N
    jge .next_step
    imul eax, eax, MOB_STRIDE
    add eax, mobs
    mov [rc_ptr], eax
    cmp dword [eax + MOB_STATE], 0
    je .next_mob
    mov edx, [eax + MOB_TYPE]
    ; X extent
    mov ecx, [mob_hx_tab + edx*4]
    mov esi, [rc_px]
    sub esi, [eax + MOB_MX]
    mov edi, esi
    sar edi, 31
    xor esi, edi
    sub esi, edi
    cmp esi, ecx
    jg .next_mob
    ; Z extent
    mov ecx, [mob_hz_tab + edx*4]
    mov esi, [rc_pz]
    sub esi, [eax + MOB_MZ]
    mov edi, esi
    sar edi, 31
    xor esi, edi
    sub esi, edi
    cmp esi, ecx
    jg .next_mob
    ; Y extent [my, my+height]
    mov esi, [rc_py]
    mov edi, esi
    sub edi, [eax + MOB_MY]
    js .next_mob
    mov ecx, [mob_height_tab + edx*4]
    cmp edi, ecx
    jg .next_mob
    ; hit
    mov eax, [rc_i]
    mov ecx, [rc_t]
    mov [mob_hit_t], ecx
    mov [rc_ret], eax
    popad
    mov eax, [rc_ret]
    ret
.next_mob:
    inc dword [rc_i]
    jmp .mob
.next_step:
    inc dword [rc_step]
    jmp .step
.miss:
    mov dword [mob_hit_t], 0x7FFFFFFF
    popad
    mov eax, -1
    ret

; ---------------- attack a mob (EAX = index) ----------------
attack_mob:
    pushad
    imul eax, eax, MOB_STRIDE
    add eax, mobs
    mov [atk_ptr], eax
    mov edx, 4
    movzx ecx, byte [hotbar_sel]
    movzx ecx, byte [hotbar + ecx]
    cmp ecx, ITEM_SWORD
    jne .dmg_ok
    mov edx, ITEM_SWORD_DMG
.dmg_ok:
    sub [eax + MOB_HP], edx
    mov dword [eax + MOB_HURT], 15
    mov ecx, [cam_fx]
    sar ecx, 2
    mov [eax + MOB_KVX], ecx
    mov ecx, [cam_fz]
    sar ecx, 2
    mov [eax + MOB_KVZ], ecx
    cmp dword [eax + MOB_HP], 0
    jg .alive
    mov dword [eax + MOB_HP], 0
    mov dword [eax + MOB_STATE], 0
    mov dword [eax + MOB_TIMER], 500
    mov dword [eax + MOB_KVX], 0
    mov dword [eax + MOB_KVZ], 0
    mov dword [eax + MOB_HURT], 0
.alive:
    popad
    ret

; ---------------- face color: hurt flash, face shade, fog ----------------
; EAX=base color, EBX=dir, ECX=camera depth (16.16), EDX=hurt (0..15)
; -> [mob_face_col]
mob_face_color:
    pushad
    mov [mc_col], eax
    ; fog level from depth (same curve as render_pass)
    mov eax, ecx
    sar eax, 16
    sub eax, 14
    jle .f0
    imul eax, eax, 43
    shr eax, 8
    cmp eax, 7
    jle .fok
    mov eax, 7
    jmp .fok
.f0:
    xor eax, eax
.fok:
    mov eax, [fog_w + eax*4]
    mov [mc_fw], eax
    mov eax, [face_shade32 + ebx*4]
    mov [mc_sh], eax
    mov eax, [cur_fog]
    mov [mc_fogc], eax
    mov eax, edx
    imul eax, eax, 14
    mov [mc_hw], eax
    mov dword [mc_out], 0
    mov dword [mc_ch], 0
.ch:
    mov ecx, [mc_ch]
    shl ecx, 3
    mov eax, 16
    sub eax, ecx
    mov ecx, eax                    ; cl = shift (16 / 8 / 0)
    mov eax, [mc_col]
    shr eax, cl
    and eax, 255
    ; hurt flash toward 0xFF6060
    mov edx, [mc_hw]
    test edx, edx
    jz .no_flash
    mov esi, 96
    cmp dword [mc_ch], 0
    jne .tgt_ok
    mov esi, 255
.tgt_ok:
    sub esi, eax
    imul esi, edx
    sar esi, 8
    add eax, esi
.no_flash:
    ; face shade
    imul eax, [mc_sh]
    shr eax, 16
    ; fog
    mov edx, [mc_fogc]
    shr edx, cl
    and edx, 255
    sub edx, eax
    imul edx, [mc_fw]
    sar edx, 16
    add eax, edx
    ; clamp 0..255
    test eax, eax
    jns .cl_hi
    xor eax, eax
.cl_hi:
    cmp eax, 255
    jle .cl_ok
    mov eax, 255
.cl_ok:
    shl eax, cl
    or [mc_out], eax
    inc dword [mc_ch]
    cmp dword [mc_ch], 3
    jl .ch
    mov eax, [mc_out]
    mov [mob_face_col], eax
    popad
    ret

; ---------------- rasterize clipped polygon in clip_src / clip_n ----------------
raster_clip_buf:
    pushad
    mov dword [fb_c], 0
.proj:
    mov eax, [fb_c]
    imul eax, eax, NV_SIZE
    mov esi, [clip_src]
    add esi, eax
    lea edi, [proj_buf + eax]
    PROJ_VERT
    inc dword [fb_c]
    mov eax, [fb_c]
    cmp eax, [clip_n]
    jl .proj

    mov dword [fb_c], 2
.tri:
    mov eax, [fb_c]
    cmp eax, [clip_n]
    jge .done
    mov esi, proj_buf
    mov ecx, eax
    dec ecx
    imul ecx, ecx, NV_SIZE
    add ecx, proj_buf
    mov edi, ecx
    imul eax, eax, NV_SIZE
    add eax, proj_buf
    mov ebp, eax
    ; sort pointers by sy ascending (esi <= edi <= ebp)
    mov eax, [esi+4]
    cmp eax, [edi+4]
    jle .ts01
    xchg esi, edi
.ts01:
    mov eax, [edi+4]
    cmp eax, [ebp+4]
    jle .ts12
    xchg edi, ebp
.ts12:
    mov eax, [esi+4]
    cmp eax, [edi+4]
    jle .ts01b
    xchg esi, edi
.ts01b:
    mov eax, [esi+4]
    cmp eax, [ebp+4]
    jge .tnext
    mov [tri_v0], esi
    mov [tri_v1], edi
    mov [tri_v2], ebp
    mov dword [tri_slopes], 0
    ; e02 always
    mov edi, ebp
    mov ebx, edge_02
    EDGE_SETUP
    ; upper segment
    mov esi, [tri_v0]
    mov edi, [tri_v1]
    mov eax, [esi+4]
    cmp eax, [edi+4]
    jge .tnou
    mov ebx, edge_01
    EDGE_SETUP
    mov eax, [tri_v0]
    mov eax, [eax+4]
    add eax, 32767
    sar eax, 16
    mov [seg_ys], eax
    mov eax, [tri_v1]
    mov eax, [eax+4]
    add eax, 32767
    sar eax, 16
    mov [seg_ye], eax
    mov dword [seg_e1], edge_01
    mov dword [seg_e2], edge_02
    SCAN_SEG
.tnou:
    ; lower segment
    mov esi, [tri_v1]
    mov edi, [tri_v2]
    mov eax, [esi+4]
    cmp eax, [edi+4]
    jge .tnext
    mov ebx, edge_12
    EDGE_SETUP
    mov eax, [tri_v1]
    mov eax, [eax+4]
    add eax, 32767
    sar eax, 16
    mov [seg_ys], eax
    mov eax, [tri_v2]
    mov eax, [eax+4]
    add eax, 32767
    sar eax, 16
    mov [seg_ye], eax
    mov dword [seg_e1], edge_12
    mov dword [seg_e2], edge_02
    SCAN_SEG
.tnext:
    inc dword [fb_c]
    jmp .tri
.done:
    popad
    ret

; ---------------- render all live mobs (into half-res scene buffer) ----------------
render_mobs:
    pushad
    mov byte [rt_pass], 0
    mov eax, [player_x]
    mov [r_eye_x], eax
    mov eax, [player_y]
    add eax, 0x19EB8
    mov [r_eye_y], eax
    mov eax, [player_z]
    mov [r_eye_z], eax
    mov dword [rm_i], 0
.mob_loop:
    mov eax, [rm_i]
    cmp eax, MOB_N
    jge .done
    imul eax, eax, MOB_STRIDE
    add eax, mobs
    mov [rm_mob], eax
    cmp dword [eax + MOB_STATE], 0
    je .next_mob
    ; far cull: > 60 blocks on any axis from the eye
    mov ecx, [eax + MOB_MX]
    sub ecx, [r_eye_x]
    sar ecx, 16
    iabs ecx
    cmp ecx, 60
    jg .next_mob
    mov ecx, [eax + MOB_MZ]
    sub ecx, [r_eye_z]
    sar ecx, 16
    iabs ecx
    cmp ecx, 60
    jg .next_mob
    mov ecx, [eax + MOB_MY]
    sub ecx, [r_eye_y]
    sar ecx, 16
    iabs ecx
    cmp ecx, 60
    jg .next_mob
    mov edx, [eax + MOB_TYPE]
    mov ecx, [mob_box_tab + edx*4]
    mov [rm_bp], ecx
    mov ecx, [ecx]
    mov [rm_bn], ecx
    add dword [rm_bp], 4
.box_loop:
    cmp dword [rm_bn], 0
    jle .next_mob
    mov esi, [rm_bp]
    mov eax, [rm_mob]
    mov ebx, [eax + MOB_MX]
    mov ecx, [esi+0]
    add ecx, ebx
    mov [rm_x0], ecx
    mov ecx, [esi+12]
    add ecx, ebx
    mov [rm_x1], ecx
    mov ebx, [eax + MOB_MY]
    mov ecx, [esi+4]
    add ecx, ebx
    mov [rm_y0], ecx
    mov ecx, [esi+16]
    add ecx, ebx
    mov [rm_y1], ecx
    mov ebx, [eax + MOB_MZ]
    mov ecx, [esi+8]
    add ecx, ebx
    mov [rm_z0], ecx
    mov ecx, [esi+20]
    add ecx, ebx
    mov [rm_z1], ecx
    ; color index (low byte) + swing group flags (0x100 / 0x200)
    mov edx, [esi+24]
    mov ecx, edx
    and ecx, 0xFF
    mov ecx, [mob_col_tab + ecx*4]
    mov [rm_col], ecx
    mov dword [rm_sw], 0
    and edx, 0x300
    jz .sw_grp_done
    shr edx, 8
    mov [rm_sw], edx
    ; swing offset along facing direction: d = sin(phase)*AMP*anim/256
    mov eax, [rm_mob]
    mov eax, [eax + MOB_WALK]
    cmp dword [rm_sw], 2
    jne .sw_ph
    add eax, 32768
.sw_ph:
    call sin16
    imul eax, eax, MOB_SWING_AMP
    sar eax, 16
    mov ecx, [rm_mob]
    imul eax, [ecx + MOB_ANIM]
    sar eax, 8
    mov [rm_swd], eax
    mov eax, [ecx + MOB_YAW]
    call sin16
    imul eax, [rm_swd]              ; Q16.16 x Q16.16 (<= 0.125 block) fits 32 bits
    sar eax, 16
    mov [rm_swx], eax
    mov eax, [ecx + MOB_YAW]
    call cos16
    imul eax, [rm_swd]
    sar eax, 16
    mov [rm_swz], eax
    mov eax, [rm_swx]
    add [rm_x0], eax
    add [rm_x1], eax
    mov eax, [rm_swz]
    add [rm_z0], eax
    add [rm_z1], eax
.sw_grp_done:
    ; ---- precompute camera-space box center + half-axis vectors ----
    ; Boxes are world-axis-aligned AABBs, so every face corner is
    ; center +/- half-extent along X/Y/Z in camera space: 18 imul per box
    ; instead of 12 DOT3 (36 imul) per visible face.
    mov eax, [rm_x0]
    add eax, [rm_x1]
    sar eax, 1
    sub eax, [r_eye_x]
    mov [fb_v], eax
    mov eax, [rm_y0]
    add eax, [rm_y1]
    sar eax, 1
    sub eax, [r_eye_y]
    mov [fb_v+4], eax
    mov eax, [rm_z0]
    add eax, [rm_z1]
    sar eax, 1
    sub eax, [r_eye_z]
    mov [fb_v+8], eax
    mov esi, cam_R
    mov edi, fb_v
    DOT3
    mov [rm_ccx], eax
    mov esi, cam_U
    mov edi, fb_v
    DOT3
    mov [rm_ccy], eax
    mov esi, cam_F
    mov edi, fb_v
    DOT3
    mov [rm_ccz], eax
    ; X half-axis: world X axis in camera space = (cam_rx, cam_ux, cam_fx)
    mov ebx, [rm_x1]
    sub ebx, [rm_x0]
    sar ebx, 1
    mov eax, [cam_rx]
    imul ebx
    shrd eax, edx, 16
    mov [rm_ax], eax
    mov eax, [cam_ux]
    imul ebx
    shrd eax, edx, 16
    mov [rm_ax+4], eax
    mov eax, [cam_fx]
    imul ebx
    shrd eax, edx, 16
    mov [rm_ax+8], eax
    ; Y half-axis: (cam_ry, cam_uy, cam_fy)
    mov ebx, [rm_y1]
    sub ebx, [rm_y0]
    sar ebx, 1
    mov eax, [cam_ry]
    imul ebx
    shrd eax, edx, 16
    mov [rm_ay], eax
    mov eax, [cam_uy]
    imul ebx
    shrd eax, edx, 16
    mov [rm_ay+4], eax
    mov eax, [cam_fy]
    imul ebx
    shrd eax, edx, 16
    mov [rm_ay+8], eax
    ; Z half-axis: (cam_rz, cam_uz, cam_fz)
    mov ebx, [rm_z1]
    sub ebx, [rm_z0]
    sar ebx, 1
    mov eax, [cam_rz]
    imul ebx
    shrd eax, edx, 16
    mov [rm_az], eax
    mov eax, [cam_uz]
    imul ebx
    shrd eax, edx, 16
    mov [rm_az+4], eax
    mov eax, [cam_fz]
    imul ebx
    shrd eax, edx, 16
    mov [rm_az+8], eax
    mov dword [rm_dir], 0
.dir_loop:
    ; axis-aligned face backface cull against eye
    mov eax, [rm_dir]
    cmp eax, DIR_PX
    jne .v1
    mov ecx, [rm_x1]
    cmp ecx, [r_eye_x]
    jge .next_dir
    jmp .vis_ok
.v1:
    cmp eax, DIR_NX
    jne .v2
    mov ecx, [rm_x0]
    cmp ecx, [r_eye_x]
    jle .next_dir
    jmp .vis_ok
.v2:
    cmp eax, DIR_PY
    jne .v3
    mov ecx, [rm_y1]
    cmp ecx, [r_eye_y]
    jge .next_dir
    jmp .vis_ok
.v3:
    cmp eax, DIR_NY
    jne .v4
    mov ecx, [rm_y0]
    cmp ecx, [r_eye_y]
    jle .next_dir
    jmp .vis_ok
.v4:
    cmp eax, DIR_PZ
    jne .v5
    mov ecx, [rm_z1]
    cmp ecx, [r_eye_z]
    jge .next_dir
    jmp .vis_ok
.v5:
    mov ecx, [rm_z0]
    cmp ecx, [r_eye_z]
    jle .next_dir
.vis_ok:
    ; build 4 camera-space corners = center +/- axis half-vectors
    mov dword [rm_c], 0
.corner:
    mov eax, [rm_c]
    mov ecx, [rm_dir]
    shl ecx, 2
    add ecx, eax
    shl ecx, 3
    add ecx, corner_tab
    mov eax, [rm_ccx]
    mov ebx, [rm_ccy]
    mov edx, [rm_ccz]
    cmp byte [ecx+0], 0
    je .cx0
    add eax, [rm_ax]
    add ebx, [rm_ax+4]
    add edx, [rm_ax+8]
    jmp .cx1
.cx0:
    sub eax, [rm_ax]
    sub ebx, [rm_ax+4]
    sub edx, [rm_ax+8]
.cx1:
    cmp byte [ecx+1], 0
    je .cy0
    add eax, [rm_ay]
    add ebx, [rm_ay+4]
    add edx, [rm_ay+8]
    jmp .cy1
.cy0:
    sub eax, [rm_ay]
    sub ebx, [rm_ay+4]
    sub edx, [rm_ay+8]
.cy1:
    cmp byte [ecx+2], 0
    je .cz0
    add eax, [rm_az]
    add ebx, [rm_az+4]
    add edx, [rm_az+8]
    jmp .cz1
.cz0:
    sub eax, [rm_az]
    sub ebx, [rm_az+4]
    sub edx, [rm_az+8]
.cz1:
    mov esi, [rm_c]
    imul esi, esi, NV_SIZE
    add esi, clip_in
    mov [esi], eax
    mov [esi+4], ebx
    mov [esi+8], edx
    mov dword [esi+12], 0
    mov dword [esi+16], 0
    inc dword [rm_c]
    cmp dword [rm_c], 4
    jl .corner
    ; min/max camera depth of the 4 corners
    mov eax, [clip_in+8]
    mov ebx, eax
    mov ecx, [clip_in+28]
    cmp ecx, eax
    jle .z1
    mov eax, ecx
.z1:
    cmp ebx, ecx
    jle .z2
    mov ebx, ecx
.z2:
    mov ecx, [clip_in+48]
    cmp ecx, eax
    jle .z3
    mov eax, ecx
.z3:
    cmp ebx, ecx
    jle .z4
    mov ebx, ecx
.z4:
    mov ecx, [clip_in+68]
    cmp ecx, eax
    jle .z5
    mov eax, ecx
.z5:
    cmp ebx, ecx
    jle .z6
    mov ebx, ecx
.z6:
    cmp eax, NEAR_Z
    jl .next_dir                   ; all corners behind near plane
    cmp ebx, FOG_FULL_Z
    jge .next_dir                  ; fully faded into fog
    ; near clip
    cmp ebx, NEAR_Z
    jl .do_clip
    mov dword [clip_n], 4
    mov dword [clip_src], clip_in
    jmp .clipped
.do_clip:
    CLIP_POLY
    cmp dword [clip_n], 3
    jl .next_dir
    mov dword [clip_src], clip_buf
.clipped:
    ; face depth = average camera z of clipped verts
    xor ebx, ebx
    xor ecx, ecx
    mov esi, [clip_src]
.zsum:
    mov eax, [esi + 8]
    add ebx, eax
    add esi, NV_SIZE
    inc ecx
    cmp ecx, [clip_n]
    jl .zsum
    cmp dword [clip_n], 4
    jne .zdiv
    sar ebx, 2
    mov [rm_fz], ebx
    jmp .zdone
.zdiv:
    mov eax, ebx
    cdq
    idiv dword [clip_n]
    mov [rm_fz], eax
.zdone:
    ; per-face color -> single texel LUT
    mov eax, [rm_col]
    mov ebx, [rm_dir]
    mov ecx, [rm_fz]
    mov edx, [rm_mob]
    mov edx, [edx + MOB_HURT]
    call mob_face_color
    mov dword [rt_tex], mob_face_col
    call raster_clip_buf
.next_dir:
    inc dword [rm_dir]
    cmp dword [rm_dir], 6
    jl .dir_loop
    add dword [rm_bp], MOB_BOX_SIZE
    dec dword [rm_bn]
    jmp .box_loop
.next_mob:
    inc dword [rm_i]
    jmp .mob_loop
.done:
    popad
    ret

