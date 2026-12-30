; =====================================================================
;  MINECRAFT 3D ASM - HUD, block highlight box, pause menu
; =====================================================================

; ---------------- project world point ----------------
; EAX=wx, EBX=wy, ECX=wz (abs 16.16) -> [pp_sx],[pp_sy] ints, CF=0 ok / CF=1 fail
project_point:
    push eax
    push ebx
    push ecx
    mov eax, [player_x]
    mov [hl_eye+0], eax
    mov eax, [player_y]
    add eax, 0x19EB8
    mov [hl_eye+4], eax
    mov eax, [player_z]
    mov [hl_eye+8], eax
    pop ecx
    pop ebx
    pop eax
    sub eax, [hl_eye+0]
    mov [hl_v+0], eax
    mov eax, ebx
    sub eax, [hl_eye+4]
    mov [hl_v+4], eax
    mov [hl_tmp], ecx
    mov eax, ecx
    sub eax, [hl_eye+8]
    mov [hl_v+8], eax
    mov esi, cam_R
    mov edi, hl_v
    call dot3
    mov [hl_cam+0], eax
    mov esi, cam_U
    mov edi, hl_v
    call dot3
    mov [hl_cam+4], eax
    mov esi, cam_F
    mov edi, hl_v
    call dot3
    mov [hl_cam+8], eax
    cmp eax, NEAR_Z
    jl .fail
    mov dword [hl_cam+12], 0
    mov dword [hl_cam+16], 0
    mov esi, hl_cam
    mov edi, hl_proj
    call project_vertex
    mov eax, [hl_proj+0]
    sar eax, 16
    mov [pp_sx], eax
    mov eax, [hl_proj+4]
    sar eax, 16
    mov [pp_sy], eax
    clc
    ret
.fail:
    stc
    ret

; ---------------- 2D line ----------------
; EAX=x0 EBX=y0 ECX=x1 EDX=y1 ESI=color
draw_line:
    pushad
    mov [dl_x0], eax
    mov [dl_y0], ebx
    mov [dl_x1], ecx
    mov [dl_y1], edx
    mov [dl_color], esi
    ; dx = abs(x1-x0), sx
    mov eax, ecx
    sub eax, [dl_x0]
    mov ebx, 1
    test eax, eax
    jns .dx_pos
    neg eax
    mov ebx, -1
.dx_pos:
    mov [dl_dx], eax
    mov [dl_sx], ebx
    ; dy = -abs(y1-y0), sy
    mov eax, [dl_y1]
    sub eax, [dl_y0]
    mov ebx, 1
    test eax, eax
    jns .dy_pos
    neg eax
    mov ebx, -1
.dy_pos:
    neg eax
    mov [dl_dy], eax
    mov [dl_sy], ebx
    ; err = dx + dy
    add eax, [dl_dx]
    mov [dl_err], eax
    mov eax, [dl_x0]
    mov [dl_x], eax
    mov eax, [dl_y0]
    mov [dl_y], eax
.loop:
    mov eax, [dl_x]
    test eax, eax
    js .nopix
    cmp eax, SCREEN_W
    jge .nopix
    mov ebx, [dl_y]
    test ebx, ebx
    js .nopix
    cmp ebx, SCREEN_H
    jge .nopix
    imul ebx, ebx, SCREEN_W
    add ebx, eax
    shl ebx, 2
    add ebx, [lfb_base]
    mov eax, [dl_color]
    mov [ebx], eax
.nopix:
    mov eax, [dl_x]
    cmp eax, [dl_x1]
    jne .not_end
    mov eax, [dl_y]
    cmp eax, [dl_y1]
    je .done
.not_end:
    mov eax, [dl_err]
    add eax, eax
    mov [dl_e2], eax
    mov ebx, [dl_dy]
    cmp eax, ebx
    jl .no_x
    mov ecx, [dl_err]
    add ecx, ebx
    mov [dl_err], ecx
    mov ecx, [dl_sx]
    add [dl_x], ecx
.no_x:
    mov eax, [dl_e2]
    cmp eax, [dl_dx]
    jg .loop
    mov ecx, [dl_err]
    add ecx, [dl_dx]
    mov [dl_err], ecx
    mov ecx, [dl_sy]
    add [dl_y], ecx
    jmp .loop
.done:
    popad
    ret

; ---------------- selected block wireframe ----------------
draw_highlight:
    call pick_block
    test eax, eax
    jz .ret
    mov dword [hl_idx], 0
.corner:
    mov eax, [hl_idx]
    mov ebx, eax
    and ebx, 1
    add ebx, [hit_x]
    shl ebx, 16
    mov ecx, eax
    shr ecx, 1
    and ecx, 1
    add ecx, [hit_y]
    shl ecx, 16
    mov edx, eax
    shr edx, 2
    and edx, 1
    add edx, [hit_z]
    shl edx, 16
    mov eax, ebx
    mov ebx, ecx
    mov ecx, edx
    call project_point
    jc .invalid
    mov edx, [hl_idx]
    imul edx, edx, 12
    mov eax, [pp_sx]
    mov [hl_pts + edx], eax
    mov eax, [pp_sy]
    mov [hl_pts + edx + 4], eax
    mov dword [hl_pts + edx + 8], 1
    jmp .next
.invalid:
    mov edx, [hl_idx]
    imul edx, edx, 12
    mov dword [hl_pts + edx + 8], 0
.next:
    inc dword [hl_idx]
    cmp dword [hl_idx], 8
    jl .corner
    ; edges
    mov dword [hl_idx], 0
.edge:
    mov eax, [hl_idx]
    shl eax, 1
    add eax, hl_edges
    movzx esi, byte [eax]
    imul esi, esi, 12
    cmp dword [hl_pts + esi + 8], 0
    je .enext
    movzx edi, byte [eax+1]
    imul edi, edi, 12
    cmp dword [hl_pts + edi + 8], 0
    je .enext
    mov eax, [hl_pts + esi + 0]
    mov ebx, [hl_pts + esi + 4]
    mov ecx, [hl_pts + edi + 0]
    mov edx, [hl_pts + edi + 4]
    mov esi, 0x00222630
    call draw_line
.enext:
    inc dword [hl_idx]
    cmp dword [hl_idx], 12
    jl .edge
.ret:
    ret

; ---------------- centered text ----------------
; ESI=str, EDX=y, ECX=scale, EAX=color, EDI=shadow
text_center:
    push ebx
    push ecx
    push edx
    push esi
    push edi
    push eax
    mov edi, esi
    xor ebx, ebx
.len:
    cmp byte [edi], 0
    je .got
    inc edi
    inc ebx
    jmp .len
.got:
    mov eax, ebx
    shl eax, 3
    imul eax, ecx
    mov ebx, SCREEN_W
    sub ebx, eax
    shr ebx, 1
    pop eax                         ; color
    pop edi                         ; shadow
    pop esi                         ; str
    call text_out
    pop edx
    pop ecx
    pop ebx
    ret

; ---------------- HUD ----------------
draw_hud:
    pushad
    ; crosshair
    mov eax, HALF_W - 9
    mov ebx, HALF_H
    mov ecx, 19
    mov edx, 1
    mov esi, 0x00E8E8E8
    call fb_fill
    mov eax, HALF_W
    mov ebx, HALF_H - 9
    mov ecx, 1
    mov edx, 19
    mov esi, 0x00E8E8E8
    call fb_fill

    ; ---- top-left status ----
    mov esi, s_fps
    mov ebx, 12
    mov edx, 10
    mov ecx, 2
    mov eax, 0x00FFFFFF
    mov edi, 1
    call text_out
    mov eax, [fps]
    mov ebx, [t_x]
    mov edx, 10
    mov ecx, 2
    mov esi, 0x00FFE070
    mov edi, 1
    call text_int
    mov esi, s_blocks
    mov ebx, 130
    mov edx, 10
    mov ecx, 2
    mov eax, 0x00FFFFFF
    mov edi, 1
    call text_out
    mov eax, [face_count]
    mov ebx, [t_x]
    mov edx, 10
    mov ecx, 2
    mov esi, 0x00C8E8FF
    mov edi, 1
    call text_int

    ; XYZ line
    mov esi, s_xyz
    mov ebx, 12
    mov edx, 28
    mov ecx, 1
    mov eax, 0x00E0F0FF
    mov edi, 1
    call text_out
    mov eax, [player_x]
    sar eax, 16
    mov ebx, [t_x]
    mov edx, 28
    mov ecx, 1
    mov esi, 0x00E0F0FF
    mov edi, 1
    call text_int
    mov eax, [player_y]
    sar eax, 16
    mov ebx, [t_x]
    add ebx, 8
    mov edx, 28
    mov ecx, 1
    mov esi, 0x00E0F0FF
    mov edi, 1
    call text_int
    mov eax, [player_z]
    sar eax, 16
    mov ebx, [t_x]
    add ebx, 8
    mov edx, 28
    mov ecx, 1
    mov esi, 0x00E0F0FF
    mov edi, 1
    call text_int
    ; mode indicator
    mov esi, s_mode_walk
    cmp byte [fly_mode], 0
    je .mode_ok
    mov esi, s_mode_fly
.mode_ok:
    mov ebx, [t_x]
    add ebx, 16
    mov edx, 28
    mov ecx, 1
    mov eax, 0x0080FF90
    mov edi, 1
    call text_out
    cmp byte [in_water], 0
    je .no_swim
    mov esi, s_water
    mov ebx, [t_x]
    add ebx, 8
    mov edx, 28
    mov ecx, 1
    mov eax, 0x0060C8FF
    mov edi, 1
    call text_out
.no_swim:

    ; hints (top-left small)
    mov esi, s_hint1
    mov ebx, 12
    mov edx, 46
    mov ecx, 1
    mov eax, 0x00D8E4F0
    mov edi, 1
    call text_out
    mov esi, s_hint2
    mov ebx, 12
    mov edx, 60
    mov ecx, 1
    mov eax, 0x00D8E4F0
    mov edi, 1
    call text_out

    ; title top-right
    mov esi, s_title
    ; compute x = SCREEN_W - len*16 - 12
    mov edi, esi
    xor eax, eax
.tl:
    cmp byte [edi], 0
    je .tld
    inc edi
    inc eax
    jmp .tl
.tld:
    shl eax, 4
    mov ebx, SCREEN_W - 12
    sub ebx, eax
    mov edx, 8
    mov ecx, 2
    mov eax, 0x00FFE070
    mov edi, 1
    call text_out

    ; ---- hotbar ----
    mov dword [hb_i], 0
.hb:
    ; slot x = 296 + i*48 ; y = 712; w=h=44
    mov eax, [hb_i]
    imul eax, eax, 48
    add eax, 296
    mov [hb_x], eax
    ; outer border
    mov ebx, 712
    mov ecx, 44
    mov edx, 44
    mov esi, 0x00C8C8D0
    call fb_fill
    ; inner bg
    mov eax, [hb_x]
    inc eax
    mov ebx, 713
    mov ecx, 42
    mov edx, 42
    mov esi, 0x00363A42
    call fb_fill
    ; icon (side tile)
    mov eax, [hb_i]
    movzx eax, byte [hotbar + eax]
    movzx eax, byte [block_tile_side + eax]
    mov ebx, [hb_x]
    add ebx, 6
    mov edx, 718
    mov ecx, 2
    mov esi, fog_pal + (DIR_PY * 8) * 1024
    call draw_tile_icon
    ; selected frame
    mov eax, [hotbar_sel]
    cmp eax, [hb_i]
    jne .hb_next
    mov eax, [hb_x]
    mov ebx, 712
    mov ecx, 44
    mov edx, 3
    mov esi, 0x00FFD24A
    call fb_fill
    mov eax, [hb_x]
    mov ebx, 753
    mov ecx, 44
    mov edx, 3
    mov esi, 0x00FFD24A
    call fb_fill
    mov eax, [hb_x]
    mov ebx, 715
    mov ecx, 3
    mov edx, 38
    mov esi, 0x00FFD24A
    call fb_fill
    mov eax, [hb_x]
    add eax, 41
    mov ebx, 715
    mov ecx, 3
    mov edx, 38
    mov esi, 0x00FFD24A
    call fb_fill
.hb_next:
    inc dword [hb_i]
    cmp dword [hb_i], HOTBAR_N
    jl .hb

    ; selected block name above hotbar
    movzx eax, byte [hotbar_sel]
    movzx eax, byte [hotbar + eax]
    mov esi, [block_names + eax*4]
    mov edx, 688
    mov ecx, 2
    mov eax, 0x00FFFFFF
    mov edi, 1
    call text_center
    popad
    ret

; ---------------- pause menu ----------------
draw_menu:
    pushad
    ; dim backdrop
    mov eax, 0
    mov ebx, 0
    mov ecx, SCREEN_W
    mov edx, SCREEN_H
    mov esi, 0x00101320
    call fb_fill
    ; panel with green rim
    mov eax, 268
    mov ebx, 146
    mov ecx, 488
    mov edx, 444
    mov esi, 0x004E8A3A
    call fb_fill
    mov eax, 272
    mov ebx, 150
    mov ecx, 480
    mov edx, 436
    mov esi, 0x00262E42
    call fb_fill
    mov eax, 276
    mov ebx, 154
    mov ecx, 472
    mov edx, 428
    mov esi, 0x001E2536
    call fb_fill

    mov esi, s_title
    mov edx, 178
    mov ecx, 4
    mov eax, 0x0078C850
    mov edi, 1
    call text_center
    mov esi, s_subtitle
    mov edx, 242
    mov ecx, 1
    mov eax, 0x00C8D8F0
    mov edi, 0
    call text_center

    ; bright selection box behind the active item
    mov eax, 352
    mov ebx, [menu_sel]
    imul ebx, ebx, 68
    add ebx, 314
    mov ecx, 320
    mov edx, 60
    mov esi, 0x00FFD24A
    call fb_fill

    ; items: selected one dark-on-yellow, others white
    mov dword [mn_i], 0
.mn_loop:
    mov eax, [mn_i]
    mov esi, [menu_strs + eax*4]
    imul edx, eax, 68
    add edx, 320
    mov ecx, 3
    cmp eax, [menu_sel]
    jne .mn_other
    mov eax, 0x00141A24
    xor edi, edi
    jmp .mn_draw
.mn_other:
    mov eax, 0x00FFFFFF
    mov edi, 1
.mn_draw:
    call text_center
    inc dword [mn_i]
    cmp dword [mn_i], 3
    jl .mn_loop

    mov esi, s_menu_hint
    mov edx, 548
    mov ecx, 1
    mov eax, 0x00A8B8D0
    mov edi, 0
    call text_center
    popad
    ret
