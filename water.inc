; =====================================================================
;  MINECRAFT 3D ASM - flowing water simulation
;  Ring queue of wake cells; flow amounts 1..7 stored as block ids 25..31
;  (id = amount + BLK_WFLOW - 1). Sources (BLK_WATER=7) have amount 8 and
;  never decay; flows decay when unsupported. Water with water above spreads
;  at full strength (falling column landing), like vanilla.
;  Requires: nbr_off, mark_dirty_block, rebuild_dirty_step (world.inc)
; =====================================================================
WQ_BITS     equ 16
WQ_SIZE     equ 1 << WQ_BITS
WQ_MASK     equ WQ_SIZE - 1
WTR_BUDGET  equ 48                  ; cells processed per physics tick
WTR_CHUNKS  equ 3                   ; dirty chunks rebuilt per tick

; wq_push: EAX = world cell index -> append to ring (drop if full)
wq_push:
    cmp dword [wq_cnt], WQ_SIZE
    jge .full
    mov edx, [wq_tail]
    mov [wq_buf + edx*4], eax
    inc edx
    and edx, WQ_MASK
    mov [wq_tail], edx
    inc dword [wq_cnt]
.full:
    ret

; wq_pop: -> EAX = cell index or -1 if empty
wq_pop:
    cmp dword [wq_cnt], 0
    je .empty
    mov edx, [wq_head]
    mov eax, [wq_buf + edx*4]
    inc edx
    and edx, WQ_MASK
    mov [wq_head], edx
    dec dword [wq_cnt]
    ret
.empty:
    mov eax, -1
    ret

; water_wake: EAX=x, EBX=y, ECX=z -> enqueue cell + 6 neighbors
water_wake:
    pushad
    mov [wk_x], eax
    mov [wk_y], ebx
    mov [wk_z], ecx
    xor ebp, ebp
.lp:
    cmp ebp, 7
    jge .done
    mov esi, ebp
    imul esi, esi, 3
    movsx eax, byte [nbr_off + esi]
    add eax, [wk_x]
    test eax, eax
    js .next
    cmp eax, WORLD_X
    jge .next
    movsx ebx, byte [nbr_off + esi + 1]
    add ebx, [wk_y]
    test ebx, ebx
    js .next
    cmp ebx, WORLD_Y
    jge .next
    movsx ecx, byte [nbr_off + esi + 2]
    add ecx, [wk_z]
    test ecx, ecx
    js .next
    cmp ecx, WORLD_Z
    jge .next
    mov edx, ecx
    shl edx, 14                     ; z * 16384
    mov esi, eax
    shl esi, 6                      ; x * 64
    or edx, esi
    or edx, ebx
    mov eax, edx
    call wq_push
.next:
    inc ebp
    jmp .lp
.done:
    popad
    ret

; wtr_sup: EDX = neighbor cell index, ECX = my flow level -> EAX=1 if it supports me
; (source water, flow with strictly higher amount, or any falling column cell
; with water directly above - those behave at full strength like vanilla)
wtr_sup:
    movzx eax, byte [world + edx]
    cmp eax, BLK_WATER
    je .yes
    cmp eax, BLK_WFLOW
    jb .no
    cmp eax, BLK_WFLOW + WFLOW_MAX - 1
    ja .no
    sub eax, BLK_WFLOW - 1
    cmp eax, ecx
    jg .yes
    ; same/lower amount: only a falling cell (water above) still supports
    mov eax, edx
    and eax, WORLD_Y - 1
    cmp eax, WORLD_Y - 1
    jge .no
    movzx eax, byte [world + edx + 1]
    cmp eax, BLK_WATER
    je .yes
    cmp eax, BLK_WFLOW
    jb .no
    cmp eax, BLK_WFLOW + WFLOW_MAX - 1
    ja .no
.yes:
    mov eax, 1
    ret
.no:
    xor eax, eax
    ret

; wtr_flow_into: EDX = target cell index, [wtr_nid] = new flow id (25..27)
; Set target if air, or upgrade flow if its level is lower.
wtr_flow_into:
    movzx ebx, byte [world + edx]
    test ebx, ebx
    jz .set
    cmp ebx, BLK_WFLOW
    jb .skip
    cmp ebx, [wtr_nid]
    jge .skip
.set:
    mov esi, edx
    mov eax, [wtr_nid]
    mov [world + esi], al
    ; coords from idx
    mov eax, esi
    and eax, WORLD_Y - 1            ; y
    mov ecx, eax
    mov eax, esi
    shr eax, 6
    mov ebx, eax
    and ebx, WORLD_X - 1            ; x
    shr eax, WORLD_XS               ; z
    mov edx, eax
    mov eax, ebx                    ; x
    mov ebx, ecx                    ; y
    mov ecx, edx                    ; z
    call mark_dirty_block
    mov eax, esi
    jmp wq_push
.skip:
    ret

; ---------------- one water simulation step (budgeted) ----------------
water_tick:
    pushad
    mov dword [wtr_left], WTR_BUDGET
.loop:
    call wq_pop
    test eax, eax
    js .after
    mov [wtr_idx], eax
    ; decode
    mov edx, eax
    and edx, WORLD_Y - 1
    mov [wtr_y], edx
    mov ecx, eax
    shr ecx, 6
    mov edx, ecx
    and edx, WORLD_X - 1
    mov [wtr_x], edx
    shr ecx, WORLD_XS
    mov [wtr_z], ecx
    ; block
    movzx ebx, byte [world + eax]
    test ebx, ebx
    jz .next
    mov dword [wtr_lvl], WFLOW_SRC
    cmp ebx, BLK_WATER
    je .lvl_ok
    cmp ebx, BLK_WFLOW
    jb .next
    mov ecx, ebx
    sub ecx, BLK_WFLOW - 1
    mov [wtr_lvl], ecx
    ; ---- support check for flow cell ----
    ; Any water directly above (source or flow) turns this cell into a
    ; falling column cell, which is always supported from above (vanilla).
    mov ecx, [wtr_lvl]
    mov eax, [wtr_idx]
    mov edx, [wtr_y]
    cmp edx, WORLD_Y - 1
    jge .chk_side
    movzx edx, byte [world + eax + 1]
    cmp edx, BLK_WATER
    je .lvl_ok
    cmp edx, BLK_WFLOW
    jb .chk_side
    cmp edx, BLK_WFLOW + WFLOW_MAX - 1
    jbe .lvl_ok
.chk_side:
    ; -X
    cmp dword [wtr_x], 0
    jle .s_xp
    mov edx, [wtr_idx]
    sub edx, WORLD_Y
    call wtr_sup
    test eax, eax
    jnz .lvl_ok
.s_xp:
    cmp dword [wtr_x], WORLD_X - 1
    jge .s_zn
    mov edx, [wtr_idx]
    add edx, WORLD_Y
    call wtr_sup
    test eax, eax
    jnz .lvl_ok
.s_zn:
    cmp dword [wtr_z], 0
    jle .s_zp
    mov edx, [wtr_idx]
    sub edx, WORLD_X * WORLD_Y
    call wtr_sup
    test eax, eax
    jnz .lvl_ok
.s_zp:
    cmp dword [wtr_z], WORLD_Z - 1
    jge .decay
    mov edx, [wtr_idx]
    add edx, WORLD_X * WORLD_Y
    call wtr_sup
    test eax, eax
    jnz .lvl_ok
.decay:
    ; unsupported flow: lower level, or vanish
    mov ecx, [wtr_lvl]
    dec ecx
    mov edx, ecx
    test ecx, ecx
    jz .decay_air
    add edx, BLK_WFLOW - 1
    jmp .decay_set
.decay_air:
    xor edx, edx
.decay_set:
    mov eax, [wtr_idx]
    mov [world + eax], dl
    mov eax, [wtr_x]
    mov ebx, [wtr_y]
    mov ecx, [wtr_z]
    call mark_dirty_block
    mov eax, [wtr_x]
    mov ebx, [wtr_y]
    mov ecx, [wtr_z]
    call water_wake
    jmp .next

.lvl_ok:
    mov ecx, [wtr_lvl]
    mov eax, [wtr_idx]
    mov edx, [wtr_y]
    test edx, edx
    jz .side
    cmp byte [world + eax - 1], 0
    jne .side
    ; fall down at full flow strength (vanilla falling water is level 8/8)
    mov ebx, BLK_WFLOW + WFLOW_MAX - 1
    mov [world + eax - 1], bl
    mov eax, [wtr_x]
    mov ebx, [wtr_y]
    dec ebx
    mov ecx, [wtr_z]
    call mark_dirty_block
    mov eax, [wtr_idx]
    dec eax
    call wq_push
    jmp .next
.side:
    mov ecx, [wtr_lvl]
    ; water directly above -> falling column / landing cell: spread at full
    ; strength (source amount 8), like vanilla falling water
    mov edx, [wtr_y]
    cmp edx, WORLD_Y - 1
    jge .spread_chk
    mov eax, [wtr_idx]
    movzx edx, byte [world + eax + 1]
    cmp edx, BLK_WATER
    je .spread_full
    cmp edx, BLK_WFLOW
    jb .spread_chk
.spread_full:
    mov ecx, WFLOW_SRC
.spread_chk:
    cmp ecx, 2
    jl .next
    dec ecx
    add ecx, BLK_WFLOW - 1
    mov [wtr_nid], ecx
    ; -X
    cmp dword [wtr_x], 0
    jle .f_xp
    mov edx, [wtr_idx]
    sub edx, WORLD_Y
    call wtr_flow_into
.f_xp:
    cmp dword [wtr_x], WORLD_X - 1
    jge .f_zn
    mov edx, [wtr_idx]
    add edx, WORLD_Y
    call wtr_flow_into
.f_zn:
    cmp dword [wtr_z], 0
    jle .f_zp
    mov edx, [wtr_idx]
    sub edx, WORLD_X * WORLD_Y
    call wtr_flow_into
.f_zp:
    cmp dword [wtr_z], WORLD_Z - 1
    jge .next
    mov edx, [wtr_idx]
    add edx, WORLD_X * WORLD_Y
    call wtr_flow_into
.next:
    dec dword [wtr_left]
    jg .loop
.after:
    mov eax, WTR_CHUNKS
    call rebuild_dirty_step
    popad
    ret

; ---------------- reset queue + seed sources next to air ----------------
water_init:
    pushad
    mov dword [wq_head], 0
    mov dword [wq_tail], 0
    mov dword [wq_cnt], 0
    mov dword [wtr_idx], 0
.scan:
    mov eax, [wtr_idx]
    cmp eax, WORLD_SIZE
    jge .done
    cmp byte [world + eax], BLK_WATER
    jne .snxt
    ; decode x,y,z
    mov edx, eax
    and edx, WORLD_Y - 1            ; y
    mov ecx, eax
    shr ecx, 6
    mov ebx, ecx
    and ebx, WORLD_X - 1            ; x
    shr ecx, WORLD_XS               ; z
    ; below air?
    test edx, edx
    jz .chk_x
    cmp byte [world + eax - 1], 0
    je .push
.chk_x:
    test ebx, ebx
    jz .chk_xp
    cmp byte [world + eax - WORLD_Y], 0
    je .push
.chk_xp:
    cmp ebx, WORLD_X - 1
    jge .chk_z
    cmp byte [world + eax + WORLD_Y], 0
    je .push
.chk_z:
    test ecx, ecx
    jz .chk_zp
    cmp byte [world + eax - WORLD_X * WORLD_Y], 0
    je .push
.chk_zp:
    cmp ecx, WORLD_Z - 1
    jge .snxt
    cmp byte [world + eax + WORLD_X * WORLD_Y], 0
    jne .snxt
.push:
    mov eax, [wtr_idx]
    call wq_push
.snxt:
    inc dword [wtr_idx]
    jmp .scan
.done:
    popad
    ret
