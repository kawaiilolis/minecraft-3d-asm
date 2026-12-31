; =====================================================================
;  MINECRAFT 3D ASM - usable items (apple / sword / pearl / bomb)
;  and 16x16 ASCII-art item icon renderer (transparent background)
; =====================================================================

; ---------------- draw item icon ----------------
; EAX=icon index (0=apple,1=sword,2=pearl,3=bomb), EBX=x, EDX=y, ECX=scale
draw_item_icon:
    pushad
    mov eax, [esp+28]
    shl eax, 8
    add eax, item_icons
    mov [dii_icon], eax
    mov eax, [esp+16]
    mov [dii_x], eax
    mov eax, [esp+20]
    mov [dii_y], eax
    mov eax, [esp+24]
    mov [dii_s], eax
    mov dword [dii_ty], 0
.ty:
    mov dword [dii_tx], 0
.tx:
    mov ecx, [dii_ty]
    shl ecx, 4
    add ecx, [dii_tx]
    mov esi, [dii_icon]
    movzx eax, byte [esi + ecx]
    cmp al, '.'
    je .next
    cmp al, '9'
    jbe .digit
    sub eax, 'a' - 10
    jmp .got
.digit:
    sub eax, '0'
.got:
    mov eax, [item_pal + eax*4]
    mov [dti_color], eax
    ; dest rect
    mov ecx, [dii_s]
    mov eax, [dii_tx]
    imul eax, ecx
    add eax, [dii_x]
    mov [dii_x0], eax
    add eax, ecx
    mov [dii_x1], eax
    mov eax, [dii_ty]
    imul eax, ecx
    add eax, [dii_y]
    mov [dii_y0], eax
    add eax, ecx
    mov [dii_y1], eax
    ; clip x
    mov eax, [dii_x0]
    test eax, eax
    jns .x0ok
    xor eax, eax
.x0ok:
    mov edx, [dii_x1]
    cmp edx, SCREEN_W
    jle .x1ok
    mov edx, SCREEN_W
.x1ok:
    cmp eax, edx
    jge .next
    mov [dii_cx0], eax
    mov [dii_cx1], edx
    ; clip y
    mov ebx, [dii_y0]
    test ebx, ebx
    jns .y0ok
    xor ebx, ebx
.y0ok:
    mov edx, [dii_y1]
    cmp edx, SCREEN_H
    jle .y1ok
    mov edx, SCREEN_H
.y1ok:
    cmp ebx, edx
    jge .next
    mov [dii_y0], ebx
    mov [dii_y1], edx
    ; fill
    mov eax, ebx
    imul eax, eax, SCREEN_W
    add eax, [dii_cx0]
    shl eax, 2
    add eax, [lfb_base]
    mov [dii_row], eax
.row:
    mov edi, [dii_row]
    mov ecx, [dii_cx1]
    sub ecx, [dii_cx0]
    mov eax, [dti_color]
    rep stosd
    add dword [dii_row], SCREEN_W * 4
    inc dword [dii_y0]
    mov eax, [dii_y0]
    cmp eax, [dii_y1]
    jl .row
.next:
    inc dword [dii_tx]
    cmp dword [dii_tx], 16
    jl .tx
    inc dword [dii_ty]
    cmp dword [dii_ty], 16
    jl .ty
    popad
    ret

; remove one item from the currently selected hotbar slot
consume_held:
    movzx ecx, byte [hotbar_sel]
    mov byte [hotbar + ecx], 0
    mov dword [inv_dirty], 1
    ret

; ---------------- use item (R key / RMB with item selected) ----------------
; EAX = item id (>= ITEM_APPLE)
use_item:
    pushad
    mov [ui_id], eax
    cmp eax, ITEM_APPLE
    je .apple
    cmp eax, ITEM_PEARL
    je .pearl
    cmp eax, ITEM_BOMB
    je .bomb
    jmp .done
; ---- apple: heal +6 hp, consumed ----
.apple:
    cmp dword [player_hp], PLAYER_HP_MAX
    jge .done
    mov eax, [player_hp]
    add eax, ITEM_APPLE_HEAL
    cmp eax, PLAYER_HP_MAX
    jle .ap_ok
    mov eax, PLAYER_HP_MAX
.ap_ok:
    mov [player_hp], eax
    call consume_held
    mov eax, [player_x]
    mov ebx, [player_y]
    add ebx, 0x10000
    mov ecx, [player_z]
    mov edx, 16
    mov esi, fx_heal_cols
    call spawn_burst
    jmp .done
; ---- ender pearl: teleport up to 10 blocks forward ----
.pearl:
    mov eax, [player_x]
    mov [ui_cx], eax                ; last free position along the path
    mov eax, [player_z]
    mov [ui_cz], eax
    mov dword [ui_d], 1
.p_lp:
    mov eax, [ui_d]
    shl eax, 16
    mov [ui_d16], eax
    mov eax, [player_yaw]
    call sin16
    imul dword [ui_d16]
    shrd eax, edx, 16
    add eax, [player_x]
    mov [ui_tx], eax
    mov eax, [player_yaw]
    call cos16
    imul dword [ui_d16]
    shrd eax, edx, 16
    add eax, [player_z]
    mov [ui_tz], eax
    mov eax, [ui_tx]
    mov ebx, [player_y]
    mov ecx, [ui_tz]
    call collides
    test eax, eax
    jnz .p_hit
    mov eax, [ui_tx]
    mov [ui_cx], eax
    mov eax, [ui_tz]
    mov [ui_cz], eax
    inc dword [ui_d]
    cmp dword [ui_d], ITEM_PEARL_DIST
    jle .p_lp
    jmp .p_ok
.p_hit:
    cmp dword [ui_d], 1
    je .done                        ; blocked immediately: no teleport, pearl kept
    mov eax, [ui_cx]
    mov [ui_tx], eax
    mov eax, [ui_cz]
    mov [ui_tz], eax
.p_ok:
    mov eax, [ui_tx]
    mov [player_x], eax
    mov eax, [ui_tz]
    mov [player_z], eax
    mov dword [player_vy], 0
    mov byte [on_ground], 0
    call consume_held
    mov eax, [player_x]
    mov ebx, [player_y]
    add ebx, 0x18000
    mov ecx, [player_z]
    mov edx, 22
    mov esi, fx_pearl_cols
    call spawn_burst
    jmp .done
; ---- bomb: blast blocks + damage mobs around hit point ----
.bomb:
    call pick_block
    test eax, eax
    jz .bomb_fwd
    mov eax, [hit_x]
    shl eax, 16
    add eax, 32768
    mov [ui_cx], eax
    mov eax, [hit_y]
    shl eax, 16
    add eax, 32768
    mov [ui_cy], eax
    mov eax, [hit_z]
    shl eax, 16
    add eax, 32768
    mov [ui_cz], eax
    jmp .bomb_go
.bomb_fwd:
    mov eax, [player_x]
    mov [ui_cx], eax
    mov eax, [player_y]
    add eax, 0x19EB8
    mov [ui_cy], eax
    mov eax, [player_z]
    mov [ui_cz], eax
    mov dword [ui_d], 3
.bomb_flp:
    mov eax, [ui_d]
    shl eax, 16
    mov [ui_d16], eax
    mov eax, [cam_fx]
    imul dword [ui_d16]
    shrd eax, edx, 16
    add [ui_cx], eax
    mov eax, [cam_fy]
    imul dword [ui_d16]
    shrd eax, edx, 16
    add [ui_cy], eax
    mov eax, [cam_fz]
    imul dword [ui_d16]
    shrd eax, edx, 16
    add [ui_cz], eax
    dec dword [ui_d]
    jnz .bomb_flp
.bomb_go:
    mov dword [ui_dx], -2
.bx:
    mov dword [ui_dy], -2
.by:
    mov dword [ui_dz], -2
.bz:
    mov eax, [ui_dx]
    imul eax, eax
    mov ebx, [ui_dy]
    imul ebx, ebx
    add eax, ebx
    mov ebx, [ui_dz]
    imul ebx, ebx
    add eax, ebx
    cmp eax, 6
    jg .bz_next
    mov eax, [ui_cx]
    sar eax, 16
    add eax, [ui_dx]
    mov ebx, [ui_cy]
    sar ebx, 16
    add ebx, [ui_dy]
    mov ecx, [ui_cz]
    sar ecx, 16
    add ecx, [ui_dz]
    test eax, eax
    js .bz_next
    cmp eax, WORLD_X
    jge .bz_next
    test ebx, ebx
    js .bz_next
    cmp ebx, WORLD_Y
    jge .bz_next
    test ecx, ecx
    js .bz_next
    cmp ecx, WORLD_Z
    jge .bz_next
    mov [ui_bx], eax
    mov [ui_by], ebx
    mov [ui_bz], ecx
    call get_block
    test al, al
    jz .bz_next
    cmp al, BLK_BEDROCK
    je .bz_next
    cmp al, BLK_WATER
    je .bz_next
    cmp al, BLK_LAVA
    je .bz_next
    cmp al, BLK_WFLOW
    jae .bz_next
    mov eax, [ui_bx]
    mov ebx, [ui_by]
    mov ecx, [ui_bz]
    xor edx, edx
    call set_block
    mov eax, [ui_bx]
    mov ebx, [ui_by]
    mov ecx, [ui_bz]
    call mark_dirty_block
    call water_wake
.bz_next:
    inc dword [ui_dz]
    cmp dword [ui_dz], 2
    jle .bz
    inc dword [ui_dy]
    cmp dword [ui_dy], 2
    jle .by
    inc dword [ui_dx]
    cmp dword [ui_dx], 2
    jle .bx
    call rebuild_dirty_all
    ; ---- damage mobs in blast radius ----
    mov dword [ui_i], 0
.mob_lp:
    mov eax, [ui_i]
    imul eax, eax, MOB_STRIDE
    add eax, mobs
    mov [ui_mptr], eax
    cmp dword [eax + MOB_STATE], 0
    je .m_next
    mov eax, [eax + MOB_MX]
    sub eax, [ui_cx]
    sar eax, 16
    mov ecx, eax
    imul ecx, ecx
    mov eax, [ui_mptr]
    mov eax, [eax + MOB_MY]
    add eax, 0x10000
    sub eax, [ui_cy]
    sar eax, 16
    mov edx, eax
    imul edx, edx
    add ecx, edx
    mov eax, [ui_mptr]
    mov eax, [eax + MOB_MZ]
    sub eax, [ui_cz]
    sar eax, 16
    mov edx, eax
    imul edx, edx
    add ecx, edx
    cmp ecx, 20
    jg .m_next
    mov ebx, [ui_mptr]
    sub dword [ebx + MOB_HP], ITEM_BOMB_DMG
    mov dword [ebx + MOB_HURT], 15
    cmp dword [ebx + MOB_HP], 0
    jg .m_alive
    mov dword [ebx + MOB_HP], 0
    mov dword [ebx + MOB_STATE], 0
    mov dword [ebx + MOB_TIMER], 500
    mov dword [ebx + MOB_KVX], 0
    mov dword [ebx + MOB_KVZ], 0
    mov dword [ebx + MOB_HURT], 0
    jmp .m_next
.m_alive:
    mov eax, [ebx + MOB_MX]
    sub eax, [ui_cx]
    sar eax, 16
    imul eax, eax, 3000
    mov [ebx + MOB_KVX], eax
    mov eax, [ebx + MOB_MZ]
    sub eax, [ui_cz]
    sar eax, 16
    imul eax, eax, 3000
    mov [ebx + MOB_KVZ], eax
.m_next:
    inc dword [ui_i]
    cmp dword [ui_i], MOB_N
    jl .mob_lp
    ; ---- explosion burst ----
    call consume_held
    mov eax, [ui_cx]
    mov ebx, [ui_cy]
    mov ecx, [ui_cz]
    mov edx, 44
    mov esi, fx_bomb_cols
    call spawn_burst
.done:
    popad
    ret
