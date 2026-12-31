; =====================================================================
;  MINECRAFT 3D ASM - inventory screen (E): Steve preview, creative block
;  palette, 27 storage slots + 9 hotbar slots, virtual mouse cursor
; =====================================================================

; ---------------- reset / open / close ----------------
reset_inventory:
    pushad
    mov esi, inv_init
    mov edi, inv
    mov ecx, INV_SIZE
    rep movsb
    mov dword [hotbar_sel], 0
    mov dword [inv_hold], 0
    mov dword [inv_pal_scroll], 0
    mov dword [inv_dirty], 1
    popad
    ret

open_inventory:
    pushad
    mov dword [state], STATE_INV
    mov dword [cur_x], SCREEN_W / 2
    mov dword [cur_y], SCREEN_H / 2
    mov dword [inv_hold], 0
    mov dword [inv_pal_scroll], 0
    mov dword [inv_dirty], 1
    mov dword [hover_kind], 0
    mov dword [hover_blk], 0
    mov dword [hover_slot], 0
    mov dword [mouse_dx], 0
    mov dword [mouse_dy], 0
    mov dword [mouse_wheel], 0
    mov byte [mouse_lpress], 0
    mov byte [mouse_rpress], 0
    mov edi, keys_press
    xor eax, eax
    mov ecx, 64
    rep stosd
    popad
    ret

close_inventory:
    pushad
    mov dword [state], STATE_PLAY
    mov dword [inv_hold], 0
    mov dword [mouse_dx], 0
    mov dword [mouse_dy], 0
    mov dword [mouse_wheel], 0
    mov byte [mouse_lpress], 0
    mov byte [mouse_rpress], 0
    mov edi, keys_press
    xor eax, eax
    mov ecx, 64
    rep stosd
    call update_camera
    popad
    ret

; ---------------- slot click: pick / swap ----------------
; ECX = inventory index (0..35)
inv_click_slot:
    mov eax, [inv_hold]
    movzx edx, byte [inv + ecx]
    test eax, eax
    jnz .swap
    test edx, edx
    jz .ret
    mov [inv_hold], edx
    mov byte [inv + ecx], 0
    ret
.swap:
    mov [inv + ecx], al
    mov [inv_hold], edx
.ret:
    ret

; ---------------- grid hit test ----------------
; EAX=x0, EBX=y0, ECX=cols, EDX=rows (48 px pitch, 44 px slots, 9 cols)
; -> EAX = slot index or -1. Uses cur_x / cur_y.
hit_grid:
    push ebx
    push ecx
    push edx
    push esi
    push edi
    push ebp
    mov esi, eax                    ; x0
    mov edi, ebx                    ; y0
    mov ebp, ecx                    ; cols
    mov [hg_rows], edx
    mov eax, [cur_x]
    sub eax, esi
    js .none
    mov ecx, INV_PITCH
    xor edx, edx
    div ecx                         ; eax=col, edx=dx
    cmp eax, ebp
    jae .none
    cmp edx, INV_SLOT
    jae .none
    mov [hg_col], eax
    mov eax, [cur_y]
    sub eax, edi
    js .none
    xor edx, edx
    div ecx                         ; eax=row, edx=dy
    cmp eax, [hg_rows]
    jae .none
    cmp edx, INV_SLOT
    jae .none
    imul eax, eax, 9
    add eax, [hg_col]
    jmp .out
.none:
    mov eax, -1
.out:
    pop ebp
    pop edi
    pop esi
    pop edx
    pop ecx
    pop ebx
    ret

; ---------------- inventory input (per frame while open) ----------------
handle_inv_input:
    pushad
    ; ---- virtual cursor ----
    mov eax, [mouse_dx]
    mov dword [mouse_dx], 0
    imul eax, eax, INV_CUR_SPEED
    mov ebx, [mouse_dy]
    mov dword [mouse_dy], 0
    imul ebx, ebx, -INV_CUR_SPEED   ; screen y grows downward, mouse dy grows upward
    test eax, eax
    jnz .cur_move
    test ebx, ebx
    jz .cur_done
.cur_move:
    add [cur_x], eax
    add [cur_y], ebx
    cmp dword [cur_x], 0
    jge .cxh
    mov dword [cur_x], 0
.cxh:
    cmp dword [cur_x], SCREEN_W
    jl .cyh
    mov dword [cur_x], SCREEN_W - 1
.cyh:
    cmp dword [cur_y], 0
    jge .cyhh
    mov dword [cur_y], 0
.cyhh:
    cmp dword [cur_y], SCREEN_H
    jl .cur_dirty
    mov dword [cur_y], SCREEN_H - 1
.cur_dirty:
    mov dword [inv_dirty], 1
.cur_done:
    ; ---- wheel scrolls palette ----
    mov eax, [mouse_wheel]
    mov dword [mouse_wheel], 0
    test eax, eax
    jz .wheel_done
    mov ecx, [inv_pal_scroll]
.ws_lp:
    test eax, eax
    js .ws_down
    dec ecx
    jns .ws_ok
    xor ecx, ecx
    jmp .ws_ok
.ws_down:
    inc ecx
    cmp ecx, INV_PAL_MAX
    jle .ws_ok
    mov ecx, INV_PAL_MAX
.ws_ok:
    test eax, eax
    js .ws_inc
    dec eax
    jmp .ws_next
.ws_inc:
    inc eax
.ws_next:
    test eax, eax
    jnz .ws_lp
    cmp ecx, [inv_pal_scroll]
    je .wheel_done
    mov [inv_pal_scroll], ecx
    mov dword [inv_dirty], 1
.wheel_done:
    ; ---- hover test ----
    mov dword [hover_kind], 0
    mov dword [hover_blk], 0
    mov dword [hover_slot], 0
    mov eax, INV_GX
    mov ebx, INV_PAL_Y
    mov ecx, 9
    mov edx, INV_PAL_ROWS
    call hit_grid
    test eax, eax
    js .h_sto
    add eax, [inv_pal_scroll]
    cmp eax, PAL_N
    jge .h_done
    movzx eax, byte [inv_pal_ids + eax]
    mov dword [hover_kind], 1
    mov [hover_blk], eax
    jmp .h_done
.h_sto:
    mov eax, INV_GX
    mov ebx, INV_STO_Y
    mov ecx, 9
    mov edx, 3
    call hit_grid
    test eax, eax
    js .h_hot
    mov dword [hover_kind], 2
    add eax, 9
    mov [hover_slot], eax
    mov ecx, eax
    movzx edx, byte [inv + ecx]
    mov [hover_blk], edx
    jmp .h_done
.h_hot:
    mov eax, INV_GX
    mov ebx, INV_HOT_Y
    mov ecx, 9
    mov edx, 1
    call hit_grid
    test eax, eax
    js .h_done
    mov dword [hover_kind], 3
    mov [hover_slot], eax
    movzx edx, byte [inv + eax]
    mov [hover_blk], edx
.h_done:
    ; ---- left click ----
    cmp byte [mouse_lpress], 0
    je .no_lmb
    mov byte [mouse_lpress], 0
    mov dword [inv_dirty], 1
    mov eax, [hover_kind]
    cmp eax, 1
    jne .lmb_sto
    mov eax, [hover_blk]
    mov [inv_hold], eax
    jmp .no_lmb
.lmb_sto:
    cmp eax, 2
    je .lmb_slot
    cmp eax, 3
    jne .no_lmb
    ; hotbar slot
    mov ecx, [hover_slot]
    cmp dword [inv_hold], 0
    jne .lmb_slot
    cmp ecx, [hotbar_sel]
    jne .hb_sel
    ; click on already selected slot picks it up
    movzx eax, byte [inv + ecx]
    test eax, eax
    jz .no_lmb
    mov [inv_hold], eax
    mov byte [inv + ecx], 0
    jmp .no_lmb
.hb_sel:
    mov [hotbar_sel], ecx
    jmp .no_lmb
.lmb_slot:
    mov ecx, [hover_slot]
    call inv_click_slot
.no_lmb:
    ; ---- right click drops held item ----
    cmp byte [mouse_rpress], 0
    je .no_rmb
    mov byte [mouse_rpress], 0
    cmp dword [inv_hold], 0
    je .no_rmb
    mov dword [inv_hold], 0
    mov dword [inv_dirty], 1
.no_rmb:
    popad
    ret

; ---------------- 2D rectangle outline ----------------
; EAX=x, EBX=y, ECX=w, EDX=h, ESI=thickness, EDI=color. Clobbers all.
draw_frame:
    pushad
    mov [df_x], eax
    mov [df_y], ebx
    mov [df_w], ecx
    mov [df_h], edx
    mov [df_t], esi
    mov [df_c], edi
    ; top
    mov eax, [df_x]
    mov ebx, [df_y]
    mov ecx, [df_w]
    mov edx, [df_t]
    mov esi, [df_c]
    call fb_fill
    ; bottom
    mov eax, [df_x]
    mov ebx, [df_y]
    add ebx, [df_h]
    sub ebx, [df_t]
    mov ecx, [df_w]
    mov edx, [df_t]
    mov esi, [df_c]
    call fb_fill
    ; left
    mov eax, [df_x]
    mov ebx, [df_y]
    mov ecx, [df_t]
    mov edx, [df_h]
    mov esi, [df_c]
    call fb_fill
    ; right
    mov eax, [df_x]
    add eax, [df_w]
    sub eax, [df_t]
    mov ebx, [df_y]
    mov ecx, [df_t]
    mov edx, [df_h]
    mov esi, [df_c]
    call fb_fill
    popad
    ret

; ---------------- one inventory slot ----------------
; EAX=x, EBX=y, EDX=block id (0=empty)
draw_slot:
    pushad
    mov [ds_x], eax
    mov [ds_y], ebx
    mov [ds_blk], edx
    ; border 44x44
    mov eax, [ds_x]
    mov ebx, [ds_y]
    mov ecx, INV_SLOT
    mov edx, INV_SLOT
    mov esi, 0x00545E76
    call fb_fill
    ; background 42x42
    mov eax, [ds_x]
    inc eax
    mov ebx, [ds_y]
    inc ebx
    mov ecx, INV_SLOT - 2
    mov edx, INV_SLOT - 2
    mov esi, 0x00323644
    call fb_fill
    mov eax, [ds_blk]
    test eax, eax
    jz .done
    cmp eax, NUM_BLOCKS
    jb .is_block
    sub eax, ITEM_APPLE
    mov ebx, [ds_x]
    add ebx, 6
    mov edx, [ds_y]
    add edx, 6
    mov ecx, 2
    call draw_item_icon
    jmp .done
.is_block:
    movzx eax, byte [block_tile_side + eax]
    mov ebx, [ds_x]
    add ebx, 6
    mov edx, [ds_y]
    add edx, 6
    mov ecx, 2
    mov esi, fog_pal + (DIR_PY * 8) * 1024
    call draw_tile_icon
.done:
    popad
    ret

; ---------------- draw full inventory screen ----------------
draw_inventory:
    pushad
    ; backdrop
    mov eax, 0
    mov ebx, 0
    mov ecx, SCREEN_W
    mov edx, SCREEN_H
    mov esi, 0x00161A22
    call fb_fill
    ; panel rim
    mov eax, INV_PANEL_X
    mov ebx, INV_PANEL_Y
    mov ecx, INV_PANEL_W
    mov edx, INV_PANEL_H
    mov esi, 0x004E8A3A
    call fb_fill
    mov eax, INV_PANEL_X + 2
    mov ebx, INV_PANEL_Y + 2
    mov ecx, INV_PANEL_W - 4
    mov edx, INV_PANEL_H - 4
    mov esi, 0x00262E42
    call fb_fill
    mov eax, INV_PANEL_X + 5
    mov ebx, INV_PANEL_Y + 5
    mov ecx, INV_PANEL_W - 10
    mov edx, INV_PANEL_H - 10
    mov esi, 0x001E2536
    call fb_fill

    ; title
    mov esi, s_inv_title
    mov ebx, 156
    mov edx, 82
    mov ecx, 3
    mov eax, 0x00FFE070
    mov edi, 1
    call text_out

    ; ---- left Steve panel ----
    mov eax, INV_STEVE_PX
    mov ebx, INV_STEVE_PY
    mov ecx, INV_STEVE_PW
    mov edx, INV_STEVE_PH
    mov esi, 0x005E7A9A
    call fb_fill
    mov eax, INV_STEVE_PX + 2
    mov ebx, INV_STEVE_PY + 2
    mov ecx, INV_STEVE_PW - 4
    mov edx, INV_STEVE_PH - 4
    mov esi, 0x002C3446
    call fb_fill
    ; Steve sprite rects
    mov dword [di_i], 0
.sr:
    mov eax, [di_i]
    imul eax, eax, 20
    add eax, steve_rects
    mov ebp, eax
    mov ecx, [ebp+8]                ; w
    mov edx, [ebp+12]               ; h
    mov esi, [ebp+16]               ; color
    mov ebx, [ebp+4]                ; dy
    add ebx, INV_STEVE_Y
    mov eax, [ebp+0]                ; dx
    add eax, INV_STEVE_X
    call fb_fill
    inc dword [di_i]
    cmp dword [di_i], STEVE_RECTS
    jl .sr
    ; labels under Steve
    mov esi, s_inv_steve
    mov ebx, 220
    mov edx, 412
    mov ecx, 2
    mov eax, 0x00FFE070
    mov edi, 1
    call text_out
    mov esi, s_inv_hint2
    mov ebx, 180
    mov edx, 452
    mov ecx, 1
    mov eax, 0x00A8B8D0
    mov edi, 1
    call text_out

    ; ---- right column labels ----
    mov esi, s_inv_blocks
    mov ebx, INV_GX
    mov edx, 112
    mov ecx, 2
    mov eax, 0x009FD8FF
    mov edi, 1
    call text_out
    mov esi, s_inv_storage
    mov ebx, INV_GX
    mov edx, 248
    mov ecx, 2
    mov eax, 0x009FD8FF
    mov edi, 1
    call text_out
    mov esi, s_inv_hotbar
    mov ebx, INV_GX
    mov edx, 432
    mov ecx, 2
    mov eax, 0x009FD8FF
    mov edi, 1
    call text_out

    ; ---- palette grid (18 visible, scrollable) ----
    mov dword [di_i], 0
.pal:
    mov eax, [di_i]
    add eax, [inv_pal_scroll]
    cmp eax, PAL_N
    jge .pal_next
    movzx eax, byte [inv_pal_ids + eax]
    mov [di_blk], eax
    mov eax, [di_i]
    xor edx, edx
    mov ecx, 9
    div ecx                         ; eax=row, edx=col
    imul eax, eax, INV_PITCH
    add eax, INV_PAL_Y
    mov ebx, eax                    ; y
    imul edx, edx, INV_PITCH
    add edx, INV_GX
    mov eax, edx                    ; x
    mov edx, [di_blk]
    call draw_slot
.pal_next:
    inc dword [di_i]
    cmp dword [di_i], INV_PAL_VIS
    jl .pal

    ; palette scrollbar
    mov eax, 848
    mov ebx, INV_PAL_Y
    mov ecx, 6
    mov edx, 92
    mov esi, 0x002E3648
    call fb_fill
    mov eax, [inv_pal_scroll]
    shl eax, 2
    add eax, INV_PAL_Y
    mov ebx, eax
    mov eax, 848
    mov ecx, 6
    mov edx, 72
    mov esi, 0x00A8D8FF
    call fb_fill

    ; ---- storage 27 slots ----
    mov dword [di_i], 9
.sto:
    mov eax, [di_i]
    sub eax, 9
    xor edx, edx
    mov ecx, 9
    div ecx
    imul eax, eax, INV_PITCH
    add eax, INV_STO_Y
    mov ebx, eax
    imul edx, edx, INV_PITCH
    add edx, INV_GX
    mov eax, edx
    mov ecx, [di_i]
    movzx edx, byte [inv + ecx]
    call draw_slot
    inc dword [di_i]
    cmp dword [di_i], INV_SIZE
    jl .sto

    ; ---- hotbar 9 slots ----
    mov dword [di_i], 0
.hot:
    mov eax, [di_i]
    imul eax, eax, INV_PITCH
    add eax, INV_GX
    mov ebx, INV_HOT_Y
    mov ecx, [di_i]
    movzx edx, byte [inv + ecx]
    call draw_slot
    inc dword [di_i]
    cmp dword [di_i], HOTBAR_N
    jl .hot
    ; selected hotbar slot frame
    mov eax, [hotbar_sel]
    imul eax, eax, INV_PITCH
    add eax, INV_GX
    mov ebx, INV_HOT_Y
    mov ecx, INV_SLOT
    mov edx, INV_SLOT
    mov esi, 3
    mov edi, 0x00FFD24A
    call draw_frame

    ; ---- hovered slot frame ----
    mov eax, [hover_kind]
    test eax, eax
    jz .no_hover
    cmp eax, 1
    jne .hf_slot
    mov eax, [hover_blk]
    dec eax
    sub eax, [inv_pal_scroll]
    xor edx, edx
    mov ecx, 9
    div ecx
    imul eax, eax, INV_PITCH
    add eax, INV_PAL_Y
    mov ebx, eax
    imul edx, edx, INV_PITCH
    add edx, INV_GX
    mov eax, edx
    jmp .hf_draw
.hf_slot:
    mov ecx, [hover_slot]
    cmp eax, 2
    jne .hf_hot
    mov eax, ecx
    sub eax, 9
    xor edx, edx
    mov ecx, 9
    div ecx
    imul eax, eax, INV_PITCH
    add eax, INV_STO_Y
    mov ebx, eax
    imul edx, edx, INV_PITCH
    add edx, INV_GX
    mov eax, edx
    jmp .hf_draw
.hf_hot:
    mov eax, ecx
    imul eax, eax, INV_PITCH
    add eax, INV_GX
    mov ebx, INV_HOT_Y
.hf_draw:
    mov ecx, INV_SLOT
    mov edx, INV_SLOT
    mov esi, 2
    mov edi, 0x00FFFFFF
    call draw_frame
.no_hover:

    ; ---- hovered block name ----
    mov eax, [hover_blk]
    test eax, eax
    jz .no_name
    mov esi, [block_names + eax*4]
    mov edx, 556
    mov ecx, 2
    mov eax, 0x00FFFFFF
    mov edi, 1
    call text_center
.no_name:
    ; hint line
    mov esi, s_inv_hint
    mov edx, 644
    mov ecx, 1
    mov eax, 0x00A8B8D0
    mov edi, 0
    call text_center

    ; ---- cursor ----
    mov eax, [cur_x]
    sub eax, 1
    mov ebx, [cur_y]
    sub ebx, 1
    mov ecx, 8
    mov edx, 8
    mov esi, 0x00101010
    call fb_fill
    mov eax, [cur_x]
    mov ebx, [cur_y]
    mov ecx, 6
    mov edx, 6
    mov esi, 0x00FFFFFF
    call fb_fill
    ; ---- held item follows cursor ----
    mov eax, [inv_hold]
    test eax, eax
    jz .done
    cmp eax, NUM_BLOCKS
    jb .hold_blk
    sub eax, ITEM_APPLE
    mov ebx, [cur_x]
    add ebx, 12
    mov edx, [cur_y]
    add edx, 12
    mov ecx, 2
    call draw_item_icon
    jmp .hold_nm
.hold_blk:
    movzx eax, byte [block_tile_side + eax]
    mov ebx, [cur_x]
    add ebx, 12
    mov edx, [cur_y]
    add edx, 12
    mov ecx, 2
    mov esi, fog_pal + (DIR_PY * 8) * 1024
    call draw_tile_icon
.hold_nm:
    mov eax, [inv_hold]
    mov esi, [block_names + eax*4]
    xor ecx, ecx
    mov edi, esi
.hl:
    cmp byte [edi], 0
    je .hld
    inc edi
    inc ecx
    jmp .hl
.hld:
    shl ecx, 3
    mov ebx, [cur_x]
    add ebx, 48
    mov eax, SCREEN_W - 8
    sub eax, ecx
    cmp ebx, eax
    jle .hx_ok
    mov ebx, eax
.hx_ok:
    mov edx, [cur_y]
    add edx, 20
    mov ecx, 1
    mov eax, 0x00FFE070
    mov edi, 1
    call text_out
.done:
    popad
    ret
