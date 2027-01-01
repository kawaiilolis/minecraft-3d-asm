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
    cmp eax, RENDER_W
    jge .nopix
    mov ebx, [dl_y]
    test ebx, ebx
    js .nopix
    cmp ebx, RENDER_H
    jge .nopix
    imul ebx, ebx, RENDER_W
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
    ; edges: pass 0 = dark underlay (+1,+1), pass 1 = bright selection line
    mov dword [hl_pass], 0
.pass:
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
    cmp dword [hl_pass], 0
    jne .hl_bright
    inc eax
    inc ebx
    inc ecx
    inc edx
    mov esi, 0x00141820
    call draw_line
    jmp .enext
.hl_bright:
    mov esi, 0x00F4FAFF
    call draw_line
.enext:
    inc dword [hl_idx]
    cmp dword [hl_idx], 12
    jl .edge
    inc dword [hl_pass]
    cmp dword [hl_pass], 2
    jl .pass
.ret:
    ret

; ---------------- held block viewmodel ----------------
; Textured parallelogram fill (affine inverse mapping) into current fb.
; [hp_ox/hp_oy] texture (0,0) corner in pixels
; [hp_ax/hp_ay] s edge vector in pixels (u: 0..1)
; [hp_bx/hp_by] t edge vector in pixels (v: 0..1)
; [hp_tex] 16x16 tile ptr, [hp_pal] 256-entry palette ptr
fill_para:
    pushad
    ; corners: P0=O, P1=O+A, P2=O+A+B, P3=O+B
    mov eax, [hp_ox]
    mov ebx, [hp_oy]
    mov [hp_pts+0], eax
    mov [hp_pts+4], ebx
    add eax, [hp_ax]
    add ebx, [hp_ay]
    mov [hp_pts+8], eax
    mov [hp_pts+12], ebx
    add eax, [hp_bx]
    add ebx, [hp_by]
    mov [hp_pts+16], eax
    mov [hp_pts+20], ebx
    mov eax, [hp_ox]
    mov ebx, [hp_oy]
    add eax, [hp_bx]
    add ebx, [hp_by]
    mov [hp_pts+24], eax
    mov [hp_pts+28], ebx

    ; det = ax*by - ay*bx (positive for all cube faces)
    mov eax, [hp_ax]
    imul dword [hp_by]
    mov ecx, eax
    mov edx, [hp_ay]
    imul edx, [hp_bx]
    sub ecx, edx
    ; inverse mapping coefficients (16.16 face coord per pixel)
    ; cux = (by<<16)/det ; cuy = -(bx<<16)/det
    ; cvx = -(ay<<16)/det ; cvy = (ax<<16)/det
    mov eax, [hp_by]
    shl eax, 16
    cdq
    idiv ecx
    mov [hp_cux], eax
    mov eax, [hp_bx]
    shl eax, 16
    neg eax
    cdq
    idiv ecx
    mov [hp_cuy], eax
    mov eax, [hp_ay]
    shl eax, 16
    neg eax
    cdq
    idiv ecx
    mov [hp_cvx], eax
    ; v is kept pre-shifted >>4 (like SCAN_SEG) so texel index = (dh<<4)|col
    sar eax, 4
    mov [hp_cvu], eax
    mov eax, [hp_ax]
    shl eax, 16
    cdq
    idiv ecx
    mov [hp_cvy], eax

    ; y bounds from the 4 corners
    mov eax, [hp_pts+4]
    mov [hp_ymin], eax
    mov [hp_ymax], eax
    mov edx, 1
.yb:
    mov eax, [hp_pts + edx*8 + 4]
    cmp eax, [hp_ymin]
    jge .yb_hi
    mov [hp_ymin], eax
.yb_hi:
    cmp eax, [hp_ymax]
    jle .yb_next
    mov [hp_ymax], eax
.yb_next:
    inc edx
    cmp edx, 4
    jl .yb

    mov eax, [hp_ymin]
    mov [hp_y], eax
.row:
    mov esi, [hp_y]
    cmp esi, [hp_ymax]
    jge .done
    mov dword [hp_xmin], 0x7FFFFFFF
    mov dword [hp_xmax], -0x7FFFFFFF
    mov dword [hp_i], 0
.edge:
    mov esi, [hp_y]                 ; reload scanline y (clobbered by intersect)
    mov edx, [hp_i]
    mov ecx, edx
    inc ecx
    and ecx, 3
    mov eax, [hp_pts + edx*8 + 4]   ; y0
    mov ebx, [hp_pts + ecx*8 + 4]   ; y1
    cmp eax, ebx
    je .edge_next
    jl .ord_ok
    xchg eax, ebx
    xchg edx, ecx
.ord_ok:
    cmp esi, eax
    jl .edge_next
    cmp esi, ebx
    jge .edge_next
    ; intersect edge at scanline y=esi
    sub esi, eax                    ; y - y0
    mov edi, [hp_pts + edx*8]       ; xlo
    mov ebp, [hp_pts + ecx*8]       ; xhi
    sub ebp, edi                    ; dx
    mov ecx, ebx
    sub ecx, eax                    ; dy edge
    mov eax, ebp
    shl eax, 16
    imul esi                        ; EDX:EAX = (dx<<16)*(y-y0) 64-bit
    idiv ecx
    mov ecx, edi
    shl ecx, 16
    add eax, ecx                    ; x in 16.16
    cmp eax, [hp_xmin]
    jge .no_min
    mov [hp_xmin], eax
.no_min:
    cmp eax, [hp_xmax]
    jle .edge_next
    mov [hp_xmax], eax
.edge_next:
    inc dword [hp_i]
    cmp dword [hp_i], 4
    jl .edge

    ; pixel span [x0,x1) whose centers lie inside [xmin,xmax]
    mov eax, [hp_xmin]
    add eax, 32767
    sar eax, 16
    test eax, eax
    jns .x0_ok
    xor eax, eax
.x0_ok:
    mov [hp_x0], eax
    mov eax, [hp_xmax]
    add eax, 32767
    sar eax, 16
    cmp eax, SCREEN_W
    jle .x1_ok
    mov eax, SCREEN_W
.x1_ok:
    mov [hp_x1], eax
    mov ebx, eax
    sub ebx, [hp_x0]
    jle .row_next

    ; face coords (16.16, 0..65536) at first pixel center
    mov esi, [hp_y]
    ; X16 = (x0<<16)+32768 - (ox<<16)
    mov eax, [hp_x0]
    shl eax, 16
    add eax, 32768
    mov ecx, [hp_ox]
    shl ecx, 16
    sub eax, ecx
    mov edi, eax                    ; X16
    mov esi, [hp_cux]
    imul esi
    shrd eax, edx, 16
    push ebx
    mov ebx, eax                    ; cux*X16
    ; Y16 = (y<<16)+32768 - (oy<<16)
    mov eax, [hp_y]
    shl eax, 16
    add eax, 32768
    mov ecx, [hp_oy]
    shl ecx, 16
    sub eax, ecx
    mov ebp, eax                    ; Y16
    mov esi, [hp_cuy]
    imul esi
    shrd eax, edx, 16
    add eax, ebx
    push eax                        ; u
    ; v = cvx*X16 + cvy*Y16
    mov eax, edi
    mov esi, [hp_cvx]
    imul esi
    shrd eax, edx, 16
    mov ebx, eax
    mov eax, ebp
    mov esi, [hp_cvy]
    imul esi
    shrd eax, edx, 16
    add eax, ebx
    sar eax, 4
    mov edx, eax                    ; v >> 4
    pop ecx                         ; u
    pop ebx                         ; count

    ; destination pointer
    mov eax, [hp_y]
    imul eax, eax, SCREEN_W
    add eax, [hp_x0]
    shl eax, 2
    add eax, [lfb_base]
    mov esi, eax
    mov ebp, [hp_pal]
.px:
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    mov eax, [ebp + eax*4]
    mov [esi], eax
    add esi, 4
    add ecx, [hp_cux]
    add edx, [hp_cvu]
    dec ebx
    jnz .px
.row_next:
    inc dword [hp_y]
    jmp .row
.done:
    popad
    ret

; ---------------- held viewmodel animation ----------------
; computes [hold_dx],[hold_dy] (walk bob + attack swing offset) and
; [hold_ang] (swing rotation delta, binary angle CCW+)
held_anim_calc:
    pushad
    mov dword [hold_dx], 0
    mov dword [hold_dy], 0
    mov dword [hold_ang], 0
    mov ecx, [bob_amp]
    test ecx, ecx
    jz .swing
    mov eax, [walk_phase]
    call sin16
    imul eax, ecx
    sar eax, 6
    imul eax, eax, 10
    sar eax, 16
    mov [hold_dx], eax
    mov eax, [walk_phase]
    add eax, eax
    call sin16
    imul eax, ecx
    sar eax, 6
    imul eax, eax, 4
    sar eax, 16
    mov [hold_dy], eax
.swing:
    mov eax, [swing_t]
    test eax, eax
    jz .done
    mov ecx, 18
    sub ecx, eax                     ; p 0..17
    imul ecx, ecx, 1820              ; 0..160 deg
    mov eax, ecx
    call sin16                       ; sp 0..65536
    mov [sp_fac], eax
    imul eax, eax, 52
    sar eax, 16
    sub [hold_dx], eax               ; dip left
    mov eax, [sp_fac]
    imul eax, eax, 64
    sar eax, 16
    add [hold_dy], eax               ; dip down
    mov eax, [sp_fac]
    imul eax, eax, 0x1100
    sar eax, 16
    add dword [hold_ang], eax        ; ~21 deg CCW
.done:
    popad
    ret

; 2D CCW-screen rotation (16.16 cos/sin in [hold_cos]/[hold_sin])
; EAX=x, EBX=y -> EAX=x', EBX=y'  (clobbers ecx,edx; preserves esi,edi)
rot2d:
    push esi
    push edi
    mov esi, eax
    mov edi, ebx
    mov eax, esi
    imul dword [hold_cos]
    shrd eax, edx, 16
    mov ecx, eax
    mov eax, edi
    imul dword [hold_sin]
    shrd eax, edx, 16
    add ecx, eax                     ; x' = x*c + y*s
    mov eax, esi
    imul dword [hold_sin]
    shrd eax, edx, 16
    mov ebx, eax
    mov eax, edi
    imul dword [hold_cos]
    shrd eax, edx, 16
    sub eax, ebx                     ; y' = y*c - x*s
    mov ebx, eax
    mov eax, ecx
    pop edi
    pop esi
    ret

; rotate point (EAX,EBX) around (hold_pivx,hold_pivy), then + (hold_dx,hold_dy)
hold_rot_pt:
    sub eax, [hold_pivx]
    sub ebx, [hold_pivy]
    call rot2d
    add eax, [hold_pivx]
    add ebx, [hold_pivy]
    add eax, [hold_dx]
    add ebx, [hold_dy]
    ret

; build 16x16 color grid [sp_grid] from ASCII icon [sp_icon] and [sp_fac]
build_sp_grid:
    pushad
    mov esi, [sp_icon]
    mov edi, sp_grid
    mov ebx, icon_idx_tab
    mov ebp, [sp_fac]
.loop:
    movzx eax, byte [esi]
    inc esi
    movzx eax, byte [ebx + eax]
    mov eax, [item_pal + eax*4]
    test eax, eax
    jz .store
    mov edx, eax
    shr edx, 16
    and edx, 255
    imul edx, ebp
    shr edx, 6
    shl edx, 16
    mov ecx, eax
    shr ecx, 8
    and ecx, 255
    imul ecx, ebp
    shr ecx, 6
    shl ecx, 8
    or edx, ecx
    and eax, 255
    imul eax, ebp
    shr eax, 6
    or eax, edx
.store:
    stosd
    cmp edi, sp_grid + 1024
    jl .loop
    popad
    ret

; affine sprite parallelogram: O + u*A + v*B, texels 0..15, transparent skip
; uses [sp_base],[sp_stride],[sp_w],[sp_h],[sp_grid] + sp_ox/oy/ax/ay/bx/by
sprite_para:
    pushad
    mov eax, [sp_ox]
    mov ebx, [sp_oy]
    mov [sp_pts+0], eax
    mov [sp_pts+4], ebx
    add eax, [sp_ax]
    add ebx, [sp_ay]
    mov [sp_pts+8], eax
    mov [sp_pts+12], ebx
    add eax, [sp_bx]
    add ebx, [sp_by]
    mov [sp_pts+16], eax
    mov [sp_pts+20], ebx
    mov eax, [sp_ox]
    mov ebx, [sp_oy]
    add eax, [sp_bx]
    add ebx, [sp_by]
    mov [sp_pts+24], eax
    mov [sp_pts+28], ebx

    mov eax, [sp_ax]
    imul dword [sp_by]
    mov ecx, eax
    mov edx, [sp_ay]
    imul edx, [sp_bx]
    sub ecx, edx
    jle .done
    mov eax, [sp_by]
    shl eax, 16
    cdq
    idiv ecx
    mov [sp_cux], eax
    mov eax, [sp_bx]
    shl eax, 16
    neg eax
    cdq
    idiv ecx
    mov [sp_cuy], eax
    mov eax, [sp_ay]
    shl eax, 16
    neg eax
    cdq
    idiv ecx
    mov [sp_cvx], eax
    mov eax, [sp_ax]
    shl eax, 16
    cdq
    idiv ecx
    mov [sp_cvy], eax

    mov eax, [sp_pts+4]
    mov [sp_ymin], eax
    mov [sp_ymax], eax
    mov edx, 1
.yb:
    mov eax, [sp_pts + edx*8 + 4]
    cmp eax, [sp_ymin]
    jge .yb_hi
    mov [sp_ymin], eax
.yb_hi:
    cmp eax, [sp_ymax]
    jle .yb_next
    mov [sp_ymax], eax
.yb_next:
    inc edx
    cmp edx, 4
    jl .yb
    cmp dword [sp_ymax], 0
    jle .done
    mov eax, [sp_h]
    cmp [sp_ymin], eax
    jge .done
    cmp dword [sp_ymin], 0
    jge .ymin_ok
    mov dword [sp_ymin], 0
.ymin_ok:
    mov eax, [sp_ymin]
    mov [sp_y], eax
.row:
    mov esi, [sp_y]
    cmp esi, [sp_ymax]
    jge .done
    mov dword [sp_xmin], 0x7FFFFFFF
    mov dword [sp_xmax], -0x7FFFFFFF
    mov dword [sp_i], 0
.edge:
    mov esi, [sp_y]
    mov edx, [sp_i]
    mov ecx, edx
    inc ecx
    and ecx, 3
    mov eax, [sp_pts + edx*8 + 4]
    mov ebx, [sp_pts + ecx*8 + 4]
    cmp eax, ebx
    je .edge_next
    jl .ord_ok
    xchg eax, ebx
    xchg edx, ecx
.ord_ok:
    cmp esi, eax
    jl .edge_next
    cmp esi, ebx
    jge .edge_next
    sub esi, eax
    mov edi, [sp_pts + edx*8]
    mov ebp, [sp_pts + ecx*8]
    sub ebp, edi
    mov ecx, ebx
    sub ecx, eax
    mov eax, ebp
    shl eax, 16
    imul esi                        ; EDX:EAX = (dx<<16)*(y-y0) 64-bit
    idiv ecx
    mov ecx, edi
    shl ecx, 16
    add eax, ecx
    cmp eax, [sp_xmin]
    jge .no_min
    mov [sp_xmin], eax
.no_min:
    cmp eax, [sp_xmax]
    jle .edge_next
    mov [sp_xmax], eax
.edge_next:
    inc dword [sp_i]
    cmp dword [sp_i], 4
    jl .edge

    mov eax, [sp_xmin]
    add eax, 32767
    sar eax, 16
    test eax, eax
    jns .x0_ok
    xor eax, eax
.x0_ok:
    mov [sp_x0], eax
    mov eax, [sp_xmax]
    add eax, 32767
    sar eax, 16
    cmp eax, [sp_w]
    jle .x1_ok
    mov eax, [sp_w]
.x1_ok:
    mov [sp_x1], eax
    mov ebx, eax
    sub ebx, [sp_x0]
    jle .row_next
    mov [sp_cnt], ebx

    ; X16 = (x0<<16)+32768 - (ox<<16) -> edi
    mov ecx, [sp_x0]
    shl ecx, 16
    add ecx, 32768
    mov eax, [sp_ox]
    shl eax, 16
    sub ecx, eax
    mov edi, ecx
    ; Y16 -> esi
    mov esi, [sp_y]
    shl esi, 16
    add esi, 32768
    mov eax, [sp_oy]
    shl eax, 16
    sub esi, eax
    ; U = cux*X16 + cuy*Y16
    mov eax, [sp_cux]
    imul edi
    shrd eax, edx, 16
    push eax
    mov eax, [sp_cuy]
    imul esi
    shrd eax, edx, 16
    pop ecx
    add eax, ecx
    push eax
    ; V = cvx*X16 + cvy*Y16
    mov eax, [sp_cvx]
    imul edi
    shrd eax, edx, 16
    push eax
    mov eax, [sp_cvy]
    imul esi
    shrd eax, edx, 16
    pop ebx
    add eax, ebx
    mov ecx, eax                     ; V
    pop edx                          ; U

    mov esi, [sp_y]
    imul esi, [sp_stride]
    mov eax, [sp_x0]
    shl eax, 2
    add esi, eax
    add esi, [sp_base]
    mov ebp, sp_grid
    mov edi, [sp_cnt]
.px:
    mov eax, ecx
    shr eax, 12
    shl eax, 4
    mov ebx, edx
    shr ebx, 12
    or eax, ebx
    cmp eax, 255
    ja .skip
    mov eax, [ebp + eax*4]
    test eax, eax
    jz .skip
    mov [esi], eax
.skip:
    add esi, 4
    add edx, [sp_cux]
    add ecx, [sp_cvx]
    dec edi
    jnz .px
.row_next:
    inc dword [sp_y]
    jmp .row
.done:
    popad
    ret

; draw held block cube / extruded item bottom-right above hotbar
HOLD_CX equ 850
HOLD_Y0 equ 505
HOLD_W  equ 60
HOLD_TH equ 30
HOLD_H  equ 88

draw_held:
    pushad
    movzx eax, byte [hotbar_sel]
    movzx eax, byte [hotbar + eax]
    mov [hp_blk], eax
    test eax, eax
    jz .done
    call held_anim_calc
    mov eax, [hp_blk]
    cmp eax, NUM_BLOCKS
    jb .block_model

    ; ---- held item: rotated extruded pixel-art sprite ----
    sub eax, ITEM_APPLE
    shl eax, 4
    add eax, hold_item_tab
    mov ecx, [eax + 4]               ; L16 (full icon edge length px)
    mov [sp_x1], ecx
    mov esi, [eax + 8]               ; anchor x
    mov edi, [eax + 12]              ; anchor y
    mov edx, [eax]                   ; base tilt
    add edx, [hold_ang]              ; + swing
    mov [hold_ang], edx
    mov eax, edx
    call sin16
    mov [hold_sin], eax
    mov eax, [hold_ang]
    call cos16
    mov [hold_cos], eax
    mov ecx, [sp_x1]
    mov eax, ecx
    imul dword [hold_cos]
    shrd eax, edx, 16
    mov [sp_ax], eax                 ; A = (L*cos, -L*sin)
    mov eax, ecx
    imul dword [hold_sin]
    shrd eax, edx, 16
    mov [sp_bx], eax                 ; B = (L*sin, L*cos)
    neg eax
    mov [sp_ay], eax
    mov eax, ecx
    imul dword [hold_cos]
    shrd eax, edx, 16
    mov [sp_by], eax
    add esi, [hold_dx]
    add edi, [hold_dy]
    mov eax, [sp_ax]
    add eax, [sp_bx]
    sar eax, 1                       ; (Ax+Bx)/2 = icon centre
    sub esi, eax
    mov eax, [sp_ay]
    add eax, [sp_by]
    sar eax, 1                       ; (Ay+By)/2
    sub edi, eax
    mov [hold_px], esi               ; icon (0,0) corner on screen
    mov [hold_py], edi
    mov eax, [lfb_base]
    mov [sp_base], eax
    mov dword [sp_stride], SCREEN_W * 4
    mov dword [sp_w], SCREEN_W
    mov dword [sp_h], SCREEN_H
    mov dword [sp_lp], 0
.layer:
    mov eax, [sp_lp]
    lea edx, [eax + eax*2]
    shl edx, 2
    add edx, hold_ext
    mov ecx, [edx]
    mov esi, [edx + 4]
    mov eax, [edx + 8]
    mov [sp_fac], eax
    add ecx, [hold_px]
    add esi, [hold_py]
    mov [sp_ox], ecx
    mov [sp_oy], esi
    mov eax, [hp_blk]
    sub eax, ITEM_APPLE
    shl eax, 8
    add eax, item_icons
    mov [sp_icon], eax
    call build_sp_grid
    call sprite_para
    inc dword [sp_lp]
    cmp dword [sp_lp], 4
    jl .layer
    jmp .done

.block_model:
    ; swing rotation (blocks have no base tilt)
    mov eax, [hold_ang]
    call sin16
    mov [hold_sin], eax
    mov eax, [hold_ang]
    call cos16
    mov [hold_cos], eax
    mov dword [hold_pivx], HOLD_CX
    mov dword [hold_pivy], HOLD_Y0 + 78

    ; ---- left face (-X shading) ----
    mov ecx, [hp_blk]
    movzx eax, byte [block_tile_side + ecx]
    shl eax, 10
    add eax, lut_pal + (DIR_NX * 8) * LUT_ROW_BYTES
    mov [hp_pal], eax
    mov eax, HOLD_CX - HOLD_W
    mov ebx, HOLD_Y0 + HOLD_TH
    call hold_rot_pt
    mov [hp_ox], eax
    mov [hp_oy], ebx
    mov eax, HOLD_W
    mov ebx, HOLD_TH
    call rot2d
    mov [hp_ax], eax
    mov [hp_ay], ebx
    xor eax, eax
    mov ebx, HOLD_H
    call rot2d
    mov [hp_bx], eax
    mov [hp_by], ebx
    call fill_para

    ; ---- right face (+Z shading) ----
    mov ecx, [hp_blk]
    movzx eax, byte [block_tile_side + ecx]
    shl eax, 10
    add eax, lut_pal + (DIR_PZ * 8) * LUT_ROW_BYTES
    mov [hp_pal], eax
    mov eax, HOLD_CX
    mov ebx, HOLD_Y0 + 2 * HOLD_TH
    call hold_rot_pt
    mov [hp_ox], eax
    mov [hp_oy], ebx
    mov eax, HOLD_W
    mov ebx, -HOLD_TH
    call rot2d
    mov [hp_ax], eax
    mov [hp_ay], ebx
    xor eax, eax
    mov ebx, HOLD_H
    call rot2d
    mov [hp_bx], eax
    mov [hp_by], ebx
    call fill_para

    ; ---- top face (+Y shading) ----
    mov ecx, [hp_blk]
    movzx eax, byte [block_tile_top + ecx]
    shl eax, 10
    add eax, lut_pal + (DIR_PY * 8) * LUT_ROW_BYTES
    mov [hp_pal], eax
    mov eax, HOLD_CX
    mov ebx, HOLD_Y0
    call hold_rot_pt
    mov [hp_ox], eax
    mov [hp_oy], ebx
    mov eax, HOLD_W
    mov ebx, HOLD_TH
    call rot2d
    mov [hp_ax], eax
    mov [hp_ay], ebx
    mov eax, -HOLD_W
    mov ebx, HOLD_TH
    call rot2d
    mov [hp_bx], eax
    mov [hp_by], ebx
    call fill_para
.done:
    popad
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

; draw_heart: EAX=x, EBX=y, ESI=color - 16x16 pixel heart
draw_heart:
    pushad
    mov [hh_x], eax
    mov [hh_y], ebx
    mov [hh_c], esi
    mov eax, [hh_x]
    add eax, 2
    mov ebx, [hh_y]
    add ebx, 2
    mov ecx, 5
    mov edx, 5
    mov esi, [hh_c]
    call fb_fill
    mov eax, [hh_x]
    add eax, 9
    mov ebx, [hh_y]
    add ebx, 2
    mov ecx, 5
    mov edx, 5
    mov esi, [hh_c]
    call fb_fill
    mov eax, [hh_x]
    add eax, 1
    mov ebx, [hh_y]
    add ebx, 5
    mov ecx, 14
    mov edx, 5
    mov esi, [hh_c]
    call fb_fill
    mov eax, [hh_x]
    add eax, 2
    mov ebx, [hh_y]
    add ebx, 10
    mov ecx, 12
    mov edx, 2
    mov esi, [hh_c]
    call fb_fill
    mov eax, [hh_x]
    add eax, 4
    mov ebx, [hh_y]
    add ebx, 12
    mov ecx, 8
    mov edx, 2
    mov esi, [hh_c]
    call fb_fill
    mov eax, [hh_x]
    add eax, 6
    mov ebx, [hh_y]
    add ebx, 14
    mov ecx, 4
    mov edx, 2
    mov esi, [hh_c]
    call fb_fill
    popad
    ret

; ---------------- HUD ----------------
draw_hud:
    pushad
    ; crosshair: dark outline for contrast, then bright arms
    mov eax, HALF_W - 10
    mov ebx, HALF_H - 1
    mov ecx, 21
    mov edx, 3
    mov esi, 0x0020242C
    call fb_fill
    mov eax, HALF_W - 1
    mov ebx, HALF_H - 10
    mov ecx, 3
    mov edx, 21
    mov esi, 0x0020242C
    call fb_fill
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
    mov eax, [faces_vis]
    mov ebx, [t_x]
    mov edx, 10
    mov ecx, 2
    mov esi, 0x00C8E8FF
    mov edi, 1
    call text_int

    ; XYZ line (below the scaled FPS/FACES line which spans y=10..42)
    mov esi, s_xyz
    mov ebx, 12
    mov edx, 44
    mov ecx, 1
    mov eax, 0x00E0F0FF
    mov edi, 1
    call text_out
    mov eax, [player_x]
    sar eax, 16
    mov ebx, [t_x]
    mov edx, 44
    mov ecx, 1
    mov esi, 0x00E0F0FF
    mov edi, 1
    call text_int
    mov eax, [player_y]
    sar eax, 16
    mov ebx, [t_x]
    add ebx, 8
    mov edx, 44
    mov ecx, 1
    mov esi, 0x00E0F0FF
    mov edi, 1
    call text_int
    mov eax, [player_z]
    sar eax, 16
    mov ebx, [t_x]
    add ebx, 8
    mov edx, 44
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
    mov edx, 44
    mov ecx, 1
    mov eax, 0x0080FF90
    mov edi, 1
    call text_out
    cmp byte [in_water], 0
    je .no_swim
    mov esi, s_water
    mov ebx, [t_x]
    add ebx, 8
    mov edx, 44
    mov ecx, 1
    mov eax, 0x0060C8FF
    mov edi, 1
    call text_out
.no_swim:

    ; hints (top-left small)
    mov esi, s_hint1
    mov ebx, 12
    mov edx, 58
    mov ecx, 1
    mov eax, 0x00D8E4F0
    mov edi, 1
    call text_out
    mov esi, s_hint2
    mov ebx, 12
    mov edx, 72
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

    ; ---- player health hearts (10 x 2 hp) ----
    mov dword [hh_i], 0
.hearts:
    mov ebx, [hh_i]
    shl ebx, 1
    inc ebx                         ; hp needed to fill this heart
    mov esi, 0x00501818             ; empty heart
    cmp [player_hp], ebx
    jl .heart_go
    mov esi, 0x00E03030             ; filled heart
.heart_go:
    mov eax, [hh_i]
    imul eax, eax, 18
    add eax, 296
    mov ebx, 668
    call draw_heart
    inc dword [hh_i]
    cmp dword [hh_i], 10
    jl .hearts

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
    ; icon (block tile or item art)
    mov eax, [hb_i]
    movzx eax, byte [hotbar + eax]
    test eax, eax
    jz .hb_icon_done
    cmp eax, NUM_BLOCKS
    jb .hb_blk_icon
    sub eax, ITEM_APPLE
    mov ebx, [hb_x]
    add ebx, 6
    mov edx, 718
    mov ecx, 2
    call draw_item_icon
    jmp .hb_icon_done
.hb_blk_icon:
    movzx eax, byte [block_tile_side + eax]
    mov ebx, [hb_x]
    add ebx, 6
    mov edx, 718
    mov ecx, 2
    mov esi, fog_pal + (DIR_PY * 8) * 1024
    call draw_tile_icon
.hb_icon_done:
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

    ; ---- hurt flash border ----
    cmp dword [player_hurt], 0
    je .no_hflash
    mov eax, 0
    mov ebx, 0
    mov ecx, SCREEN_W
    mov edx, 14
    mov esi, 0x00C02020
    call fb_fill
    mov eax, 0
    mov ebx, SCREEN_H - 14
    mov ecx, SCREEN_W
    mov edx, 14
    mov esi, 0x00C02020
    call fb_fill
    mov eax, 0
    mov ebx, 14
    mov ecx, 14
    mov edx, SCREEN_H - 28
    mov esi, 0x00C02020
    call fb_fill
    mov eax, SCREEN_W - 14
    mov ebx, 14
    mov ecx, 14
    mov edx, SCREEN_H - 28
    mov esi, 0x00C02020
    call fb_fill
.no_hflash:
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
