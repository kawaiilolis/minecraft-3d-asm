; =====================================================================
;  MINECRAFT 3D ASM - 3D engine: sky, sun, face transform, clip, raster
;  Hot paths are macro-inlined: in QEMU TCG a call/ret pair costs far
;  more than 1000 cycles, so no calls inside the per-face/per-row work.
; =====================================================================

NV_SIZE     equ 20                  ; sx,sy,iz,u,v / cx,cy,cz,u,v (dwords)
NEAR_Z      equ 10485               ; ~0.16 block, 16.16
CLAMP_SX    equ 0x20000000          ; +-8192 pixels in 16.16

; edge struct (40 bytes)
E_YTOP      equ 0
E_YBOT      equ 4
E_X         equ 8
E_IZ        equ 12
E_U         equ 16
E_V         equ 20
E_DX        equ 24
E_DIZ       equ 28
E_DU        equ 32
E_DV        equ 36
E_SIZE      equ 40

; ---------------- dot3 macro: EAX = (A.B)>>16 ----------------
; ESI = A ptr, EDI = B ptr. Clobbers eax, ebx, ecx, edx; keeps esi, edi.
%macro DOT3 0
    mov eax, [esi]
    imul dword [edi]
    mov ebx, eax
    mov ecx, edx
    mov eax, [esi+4]
    imul dword [edi+4]
    add ebx, eax
    adc ecx, edx
    mov eax, [esi+8]
    imul dword [edi+8]
    add ebx, eax
    adc ecx, edx
    mov eax, ebx
    shrd eax, ecx, 16
%endmacro

; ---------------- signed slope division macro ----------------
; EAX = diff (signed), ECX = denom (>0) -> EAX = clamp((diff<<16)/denom)
; Clobbers eax, edx, esi, edi; preserves ebx, ecx, ebp.
%macro DIVSL 0
    mov esi, eax
    mov edi, eax
    sar edi, 31
    xor eax, edi
    sub eax, edi                    ; |diff|
    mov edx, ecx
    shr edx, 17                     ; high 32 of (denom<<15)
    mov edi, ecx
    shl edi, 15                     ; low 32 of (denom<<15)
    test edx, edx
    jnz %%nosat
    cmp eax, edi
    jb %%nosat
    ; |diff| >= denom<<15  -> saturate
    test esi, esi
    js %%satneg
    mov eax, 0x7FFFFFFF
    jmp %%out
%%satneg:
    mov eax, -0x7FFFFFFF
    jmp %%out
%%nosat:
    mov eax, esi
    cdq
    shld edx, eax, 16
    shl eax, 16
    idiv ecx
%%out:
%endmacro

; ---------------- edge setup macro ----------------
; ESI = top vertex, EDI = bottom vertex, EBX = edge struct
; Clobbers eax, ecx, edx, esi, edi; preserves ebp. Requires ecx saved inside.
%macro EDGE_SETUP 0
    mov eax, [esi+4]
    mov [ebx+E_YTOP], eax
    mov eax, [edi+4]
    mov [ebx+E_YBOT], eax
    mov eax, [esi+0]
    mov [ebx+E_X], eax
    mov eax, [esi+8]
    mov [ebx+E_IZ], eax
    mov eax, [esi+12]
    mov [ebx+E_U], eax
    mov eax, [esi+16]
    mov [ebx+E_V], eax
    ; copy bottom vertex fields
    mov eax, [edi+0]
    mov [edge_tmp+0], eax
    mov eax, [edi+8]
    mov [edge_tmp+4], eax
    mov eax, [edi+12]
    mov [edge_tmp+8], eax
    mov eax, [edi+16]
    mov [edge_tmp+12], eax
    mov ecx, [edi+4]
    sub ecx, [esi+4]                ; dy > 0
    ; dx
    mov eax, [edge_tmp+0]
    sub eax, [ebx+E_X]
    DIVSL
    mov [ebx+E_DX], eax
    ; diz
    mov eax, [edge_tmp+4]
    sub eax, [ebx+E_IZ]
    DIVSL
    mov [ebx+E_DIZ], eax
    ; du
    mov eax, [edge_tmp+8]
    sub eax, [ebx+E_U]
    DIVSL
    mov [ebx+E_DU], eax
    ; dv
    mov eax, [edge_tmp+12]
    sub eax, [ebx+E_V]
    DIVSL
    mov [ebx+E_DV], eax
%endmacro

; ---------------- edge value at scanline Yc ----------------
; ESI = edge, EAX = Yc -> ei_x, ei_iz, ei_u, ei_v. Clobbers eax, ecx, edx.
%macro EDGE_INIT_ROW 0
    sub eax, [esi+E_YTOP]
    mov ecx, eax
    mov eax, [esi+E_DX]
    imul ecx
    shrd eax, edx, 16
    add eax, [esi+E_X]
    mov [ei_x], eax
    mov eax, [esi+E_DIZ]
    imul ecx
    shrd eax, edx, 16
    add eax, [esi+E_IZ]
    mov [ei_iz], eax
    mov eax, [esi+E_DU]
    imul ecx
    shrd eax, edx, 16
    add eax, [esi+E_U]
    mov [ei_u], eax
    mov eax, [esi+E_DV]
    imul ecx
    shrd eax, edx, 16
    add eax, [esi+E_V]
    mov [ei_v], eax
%endmacro

; ---------------- project camera vertex macro ----------------
; ESI = camera vertex, EDI = projected vertex. Clobbers eax, ebx, edx.
%macro PROJ_VERT 0
    ; sx
    mov eax, [esi]
    cdq
    shld edx, eax, 16
    shl eax, 16
    idiv dword [esi+8]
    mov ebx, FOCAL
    imul ebx
    shrd eax, edx, 16
    add eax, HALF_W * 65536
    cmp eax, CLAMP_SX
    jle %%xlo
    mov eax, CLAMP_SX
%%xlo:
    cmp eax, -CLAMP_SX
    jge %%xok
    mov eax, -CLAMP_SX
%%xok:
    mov [edi], eax
    ; sy
    mov eax, [esi+4]
    cdq
    shld edx, eax, 16
    shl eax, 16
    idiv dword [esi+8]
    mov ebx, FOCAL
    imul ebx
    shrd eax, edx, 16
    mov ebx, HALF_H * 65536
    sub ebx, eax
    mov eax, ebx
    cmp eax, CLAMP_SX
    jle %%ylo
    mov eax, CLAMP_SX
%%ylo:
    cmp eax, -CLAMP_SX
    jge %%yok
    mov eax, -CLAMP_SX
%%yok:
    mov [edi+4], eax
    ; iz = 2^32 / z
    mov edx, 1
    xor eax, eax
    div dword [esi+8]
    mov [edi+8], eax
    ; u, v
    mov eax, [esi+12]
    mov [edi+12], eax
    mov eax, [esi+16]
    mov [edi+16], eax
%endmacro

; ---------------- near-plane clip macro ----------------
; clip_in (4 verts) -> clip_buf, count in clip_n
%macro CLIP_POLY 0
    pushad
    mov dword [clip_n], 0
    mov ecx, 3                      ; prev index
    xor ebp, ebp                    ; cur index
%%edge:
    imul esi, ecx, NV_SIZE
    add esi, clip_in
    imul edi, ebp, NV_SIZE
    add edi, clip_in
    xor eax, eax
    cmp dword [esi+8], NEAR_Z
    setge al
    mov [ci_prev], al
    xor eax, eax
    cmp dword [edi+8], NEAR_Z
    setge al
    mov [ci_cur], al
    cmp al, [ci_prev]
    je %%no_cross
    mov eax, NEAR_Z
    sub eax, [esi+8]
    cdq
    shld edx, eax, 16
    shl eax, 16
    mov ecx, [edi+8]
    sub ecx, [esi+8]
    idiv ecx
    mov [ci_t], eax
    xor ecx, ecx
%%interp:
    mov eax, [edi + ecx*4]
    sub eax, [esi + ecx*4]
    imul dword [ci_t]
    shrd eax, edx, 16
    add eax, [esi + ecx*4]
    mov [clip_tmp + ecx*4], eax
    inc ecx
    cmp ecx, 5
    jl %%interp
    mov eax, [clip_n]
    imul edi, eax, NV_SIZE
    add edi, clip_buf
    mov esi, clip_tmp
    mov ecx, 5
    rep movsd
    inc dword [clip_n]
%%no_cross:
    mov al, [ci_cur]
    test al, al
    jz %%no_emit
    mov eax, [clip_n]
    imul edi, eax, NV_SIZE
    add edi, clip_buf
    imul esi, ebp, NV_SIZE
    add esi, clip_in
    mov ecx, 5
    rep movsd
    inc dword [clip_n]
%%no_emit:
    mov ecx, ebp
    inc ebp
    cmp ebp, 4
    jl %%edge
    popad
%endmacro

; ---------------- scan a triangle segment (macro) ----------------
; seg_e1, seg_e2, [seg_ys, seg_ye). Uses rt_tex (tile base tex ptr),
; rt_paloff (palette index offset), rt_pass.
%macro SCAN_SEG 0
    pushad
    mov eax, [seg_ys]
    cmp eax, [seg_ye]
    jge %%ret
    cmp eax, 0
    jge %%ys_ok
    xor eax, eax
%%ys_ok:
    mov [seg_ys], eax
    mov ebx, [seg_ye]
    cmp ebx, SCREEN_H
    jle %%ye_ok
    mov ebx, SCREEN_H
    mov [seg_ye], ebx
%%ye_ok:
    cmp eax, ebx
    jge %%ret

    ; init edge1 and edge2 at first scanline center
    shl eax, 16
    add eax, 32768
    mov [seg_yc], eax
    mov esi, [seg_e1]
    EDGE_INIT_ROW
    mov eax, [ei_x]
    mov [e1x], eax
    mov eax, [ei_iz]
    mov [e1iz], eax
    mov eax, [ei_u]
    mov [e1u], eax
    mov eax, [ei_v]
    mov [e1v], eax
    mov esi, [seg_e2]
    mov eax, [seg_yc]
    EDGE_INIT_ROW
    mov eax, [ei_x]
    mov [e2x], eax
    mov eax, [ei_iz]
    mov [e2iz], eax
    mov eax, [ei_u]
    mov [e2u], eax
    mov eax, [ei_v]
    mov [e2v], eax

    mov eax, [seg_ys]
    mov [seg_y], eax
%%row:
    mov eax, [seg_y]
    cmp eax, [seg_ye]
    jge %%ret
    ; left = e1, right = e2, swap if lx > rx
    mov eax, [e1x]
    mov [lx], eax
    mov eax, [e1iz]
    mov [liz], eax
    mov eax, [e1u]
    mov [lu], eax
    mov eax, [e1v]
    mov [lv], eax
    mov eax, [e2x]
    mov [rx], eax
    mov eax, [e2iz]
    mov [riz], eax
    mov eax, [e2u]
    mov [ru], eax
    mov eax, [e2v]
    mov [rv], eax
    mov eax, [lx]
    cmp eax, [rx]
    jle %%no_swap
    mov ebx, [rx]
    mov [lx], ebx
    mov [rx], eax
    mov eax, [liz]
    mov ebx, [riz]
    mov [liz], ebx
    mov [riz], eax
    mov eax, [lu]
    mov ebx, [ru]
    mov [lu], ebx
    mov [ru], eax
    mov eax, [lv]
    mov ebx, [rv]
    mov [lv], ebx
    mov [rv], eax
%%no_swap:
    ; span x0..x1
    mov eax, [lx]
    add eax, 32767
    sar eax, 16
    test eax, eax
    jns %%x0ok
    xor eax, eax
%%x0ok:
    mov [sx0], eax
    cmp eax, SCREEN_W
    jge %%advrow
    mov ebx, [rx]
    add ebx, 32767
    sar ebx, 16
    cmp ebx, SCREEN_W
    jle %%x1ok
    mov ebx, SCREEN_W
%%x1ok:
    cmp ebx, eax
    jle %%advrow
    mov [sx1], ebx

    ; denom in ecx
    mov ecx, [rx]
    sub ecx, [lx]
    ; dxc = center(x0) - lx
    shl eax, 16
    add eax, 32768
    sub eax, [lx]
    mov [dxc], eax

    ; iz slope and start
    mov eax, [riz]
    sub eax, [liz]
    DIVSL
    mov [s_iz], eax
    imul dword [dxc]
    shrd eax, edx, 16
    add eax, [liz]
    mov [c_iz], eax
    ; u slope and start
    mov eax, [ru]
    sub eax, [lu]
    DIVSL
    mov [s_u], eax
    imul dword [dxc]
    shrd eax, edx, 16
    add eax, [lu]
    mov [c_u], eax
    ; v slope and start
    mov eax, [rv]
    sub eax, [lv]
    DIVSL
    mov [s_v], eax
    imul dword [dxc]
    shrd eax, edx, 16
    add eax, [lv]
    mov [c_v], eax

    ; pre-shift u/v to texel units (>>4 keeps 8 frac bits per texel)
    mov ecx, [c_u]
    sar ecx, 4
    mov edx, [c_v]
    sar edx, 4
    mov eax, [s_u]
    add eax, 8
    sar eax, 4
    mov [s_u], eax
    mov eax, [s_v]
    add eax, 8
    sar eax, 4
    mov [s_v], eax

    ; pixel pointers
    mov ebp, [rt_tex]
    mov eax, [seg_y]
    imul eax, eax, SCREEN_W
    add eax, [sx0]
    mov edi, eax
    shl edi, 2
    add edi, zbuf
    mov esi, eax
    shl esi, 2
    add esi, [lfb_base]
    mov ebx, [sx1]
    sub ebx, [sx0]
    mov [pix_cnt], ebx
    inc dword [pf_spans]
    add [pf_px], ebx

    cmp byte [rt_pass], 0
    jne %%water_loop
%%solid_loop:
    mov ebx, [c_iz]
    cmp ebx, [edi]
    jle %%s_next
    mov [edi], ebx
    mov eax, ecx
    shr eax, 8
    and eax, 15
    mov ebx, edx
    shr ebx, 4
    and ebx, 0xF0
    add eax, ebx
    movzx eax, byte [ebp + eax]
    add eax, [rt_paloff]
    mov eax, [fog_pal + eax*4]
    mov [esi], eax
%%s_next:
    add edi, 4
    add esi, 4
    add ecx, [s_u]
    add edx, [s_v]
    mov eax, [s_iz]
    add [c_iz], eax
    dec dword [pix_cnt]
    jnz %%solid_loop
    jmp %%advrow
%%water_loop:
    mov ebx, [c_iz]
    cmp ebx, [edi]
    jle %%w_next
    mov eax, ecx
    shr eax, 8
    and eax, 15
    mov ebx, edx
    shr ebx, 4
    and ebx, 0xF0
    add eax, ebx
    movzx eax, byte [ebp + eax]
    add eax, [rt_paloff]
    mov eax, [fog_pal + eax*4]
    mov ebx, [esi]
    and eax, 0x00FEFEFE
    and ebx, 0x00FEFEFE
    shr eax, 1
    shr ebx, 1
    add eax, ebx
    mov [esi], eax
%%w_next:
    add edi, 4
    add esi, 4
    add ecx, [s_u]
    add edx, [s_v]
    mov eax, [s_iz]
    add [c_iz], eax
    dec dword [pix_cnt]
    jnz %%water_loop
%%advrow:
    mov esi, [seg_e1]
    mov eax, [esi+E_DX]
    add [e1x], eax
    mov eax, [esi+E_DIZ]
    add [e1iz], eax
    mov eax, [esi+E_DU]
    add [e1u], eax
    mov eax, [esi+E_DV]
    add [e1v], eax
    mov esi, [seg_e2]
    mov eax, [esi+E_DX]
    add [e2x], eax
    mov eax, [esi+E_DIZ]
    add [e2iz], eax
    mov eax, [esi+E_DU]
    add [e2u], eax
    mov eax, [esi+E_DV]
    add [e2v], eax
    inc dword [seg_y]
    jmp %%row
%%ret:
    popad
%endmacro

; ---------------- swap two 5-dword vertices (macro) ----------------
; ESI = A, EDI = B. Clobbers eax, ecx, esi, edi.
%macro SWAPV 0
    mov ecx, 5
%%sw:
    mov eax, [esi]
    xchg eax, [edi]
    mov [esi], eax
    add esi, 4
    add edi, 4
    dec ecx
    jnz %%sw
%endmacro

; ---------------- render frame ----------------
render_frame:
    mov dword [pf_faces], 0
    mov dword [pf_tris], 0
    mov dword [pf_spans], 0
    mov dword [pf_px], 0
    call clear_zbuf
    call clear_sky
    cmp byte [underwater], 0
    jne .no_sun
    call draw_sun
.no_sun:
    mov eax, [water_off_u]
    add eax, 140
    mov [water_off_u], eax
    mov eax, [water_off_v]
    add eax, 60
    mov [water_off_v], eax
    mov byte [rt_pass], 0
    call render_pass
    mov byte [rt_pass], 1
    call render_pass
    call draw_highlight
    call draw_hud
    ret

; ---------------- dot product function (for hud.inc etc.) ----------------
; ESI = A ptr, EDI = B ptr -> EAX; preserves ebx,ecx,edx,esi,edi
dot3:
    push ebx
    push ecx
    push edx
    DOT3
    pop edx
    pop ecx
    pop ebx
    ret

; ---------------- sun ----------------
draw_sun:
    pushad
    ; solar direction projected to camera basis
    mov esi, sun_dir
    mov edi, cam_R
    call dot3
    mov [sun_sx], eax
    mov esi, sun_dir
    mov edi, cam_U
    call dot3
    mov [sun_sy], eax
    mov esi, sun_dir
    mov edi, cam_F
    call dot3
    mov [sun_sz], eax
    cmp eax, 0x4000                 ; behind / too close to horizon plane
    jle .done

    ; cx = HALF_W + ((sx<<16)/sz * FOCAL)>>16
    mov eax, [sun_sx]
    cdq
    shld edx, eax, 16
    shl eax, 16
    idiv dword [sun_sz]
    mov ebx, FOCAL
    imul ebx
    shrd eax, edx, 16
    sar eax, 16
    add eax, HALF_W
    mov [sun_cx], eax
    ; cy = HALF_H - ...
    mov eax, [sun_sy]
    cdq
    shld edx, eax, 16
    shl eax, 16
    idiv dword [sun_sz]
    mov ebx, FOCAL
    imul ebx
    shrd eax, edx, 16
    sar eax, 16
    mov ebx, HALF_H
    sub ebx, eax
    mov [sun_cy], ebx

    mov dword [sun_row], -74
.row:
    mov dword [sun_col], -74
.col:
    mov eax, [sun_col]
    mov ebx, eax
    imul eax, eax                   ; dx^2
    mov ecx, [sun_row]
    mov edx, ecx
    imul ecx, ecx
    add eax, ecx                    ; d2
    cmp eax, 74*74
    jge .skip
    mov ecx, eax                    ; d2
    mov eax, [sun_cx]
    add eax, ebx
    test eax, eax
    js .skip
    cmp eax, SCREEN_W
    jge .skip
    mov esi, [sun_cy]
    add esi, edx
    test esi, esi
    js .skip
    cmp esi, SCREEN_H
    jge .skip
    imul esi, esi, SCREEN_W
    add esi, eax
    shl esi, 2
    add esi, [lfb_base]
    cmp ecx, 24*24
    jge .glow
    mov dword [esi], 0x00FFF7D8
    jmp .skip
.glow:
    ; w = (74^2 - d2) * 28 >> 8  (~0..560, clamped 200)
    mov eax, 74*74
    sub eax, ecx
    imul eax, eax, 28
    shr eax, 8
    cmp eax, 200
    jbe .wok
    mov eax, 200
.wok:
    mov ecx, eax                    ; w
    mov ebx, [esi]
    ; R
    mov edx, ebx
    shr edx, 16
    and edx, 255
    mov edi, 255
    sub edi, edx
    imul edi, ecx
    shr edi, 8
    add edx, edi
    shl edx, 16
    mov [sun_tr], edx
    ; G
    mov edx, ebx
    shr edx, 8
    and edx, 255
    mov edi, 244
    sub edi, edx
    imul edi, ecx
    shr edi, 8
    add edx, edi
    shl edx, 8
    or [sun_tr], edx
    ; B
    mov edx, ebx
    and edx, 255
    mov edi, 190
    sub edi, edx
    imul edi, ecx
    shr edi, 8
    add edx, edi
    or [sun_tr], edx
    mov edx, [sun_tr]
    mov [esi], edx
.skip:
    inc dword [sun_col]
    cmp dword [sun_col], 75
    jl .col
    inc dword [sun_row]
    cmp dword [sun_row], 75
    jl .row
.done:
    popad
    ret

; ---------------- render pass over faces ----------------
render_pass:
    cmp byte [rt_pass], 0
    je .no_snap
    mov eax, [pf_faces]
    mov [pf1_faces], eax
    mov eax, [pf_tris]
    mov [pf1_tris], eax
    mov eax, [pf_spans]
    mov [pf1_spans], eax
    mov eax, [pf_px]
    mov [pf1_px], eax
    mov dword [pf_faces], 0
    mov dword [pf_tris], 0
    mov dword [pf_spans], 0
    mov dword [pf_px], 0
.no_snap:
    mov eax, [player_x]
    mov [r_eye_x], eax
    mov eax, [player_y]
    add eax, 0x19EB8                ; eye 1.62
    mov [r_eye_y], eax
    mov eax, [player_z]
    mov [r_eye_z], eax
    mov dword [r_i], 0
    mov eax, [face_count]
    mov [r_count], eax
.face:
    mov eax, [r_i]
    cmp eax, [r_count]
    jge .done
    imul eax, eax, FACE_SIZE
    add eax, face_buf
    mov [fb_faceptr], eax
    movzx edx, byte [eax+F_BLK]
    cmp byte [rt_pass], 0
    jne .want_water
    cmp edx, BLK_WATER
    je .next_face
    jmp .blk_ok
.want_water:
    cmp edx, BLK_WATER
    jne .next_face
.blk_ok:
    inc dword [pf_faces]
    ; direction
    movzx ecx, byte [eax+F_DIR]
    mov [fb_dir], ecx
    ; V = face center - eye
    imul eax, ecx, 12
    mov ebx, [fb_faceptr]
    mov edx, [center_off + eax]
    movzx esi, byte [ebx+F_X]
    shl esi, 16
    add esi, edx
    sub esi, [r_eye_x]
    mov [fb_v], esi
    mov edx, [center_off + eax + 4]
    movzx esi, byte [ebx+F_Y]
    shl esi, 16
    add esi, edx
    sub esi, [r_eye_y]
    mov [fb_v+4], esi
    mov edx, [center_off + eax + 8]
    movzx esi, byte [ebx+F_Z]
    shl esi, 16
    add esi, edx
    sub esi, [r_eye_z]
    mov [fb_v+8], esi

    ; backface cull
    mov eax, ecx
    shr eax, 1
    mov esi, [fb_v + eax*4]
    test ecx, 1
    jnz .bf_odd
    test esi, esi
    jns .next_face
    jmp .bf_ok
.bf_odd:
    test esi, esi
    jle .next_face
.bf_ok:
    ; camera-space center: R, U, F
    mov esi, cam_R
    mov edi, fb_v
    DOT3
    mov [fb_ccx], eax
    mov esi, cam_U
    mov edi, fb_v
    DOT3
    mov [fb_ccy], eax
    mov esi, cam_F
    mov edi, fb_v
    DOT3
    mov [fb_ccz], eax
    cmp eax, -0x10000
    jl .next_face

    ; lateral cull X: |ccx| > ccz*0.72 + 1.6 blocks (conservative, never clips visible faces)
    mov eax, [fb_ccz]
    mov esi, 0x0B852
    imul esi
    shrd eax, edx, 16
    add eax, 0x1999A
    mov [fb_thr], eax
    mov eax, [fb_ccx]
    cdq
    xor eax, edx
    sub eax, edx
    cmp eax, [fb_thr]
    jg .next_face
    ; lateral cull Y: |ccy| > ccz*0.56 + 1.6 blocks
    mov eax, [fb_ccz]
    mov esi, 0x08F5C
    imul esi
    shrd eax, edx, 16
    add eax, 0x1999A
    mov [fb_thr], eax
    mov eax, [fb_ccy]
    cdq
    xor eax, edx
    sub eax, edx
    cmp eax, [fb_thr]
    jg .next_face

    ; fog palette offset and texture tile base
    mov eax, [fb_ccz]
    sar eax, 16
    sub eax, 14
    jle .fog0
    imul eax, eax, 43
    shr eax, 8
    cmp eax, 7
    jle .fog_ok
    mov eax, 7
    jmp .fog_ok
.fog0:
    xor eax, eax
.fog_ok:
    mov edx, [fb_dir]
    shl edx, 3
    add edx, eax                    ; palette row = dir*8 + fog
    shl edx, 8                      ; index offset * 256
    mov [rt_paloff], edx
    mov ebx, [fb_faceptr]
    movzx edx, byte [ebx+F_TILE]
    shl edx, 8
    add edx, tex_atlas
    mov [rt_tex], edx

    ; ---- transform 4 corners to camera-space clip_in ----
    mov dword [fb_c], 0
.corner:
    mov eax, [fb_c]
    mov ecx, [fb_dir]
    shl ecx, 2
    add ecx, eax
    shl ecx, 3
    add ecx, corner_tab
    mov [fb_cptr], ecx
    mov ebx, [fb_faceptr]
    ; world corner - eye
    movzx edx, byte [ecx+0]
    movzx esi, byte [ebx+F_X]
    add esi, edx
    shl esi, 16
    sub esi, [r_eye_x]
    mov [fb_v], esi
    movzx edx, byte [ecx+1]
    movzx esi, byte [ebx+F_Y]
    add esi, edx
    shl esi, 16
    sub esi, [r_eye_y]
    mov [fb_v+4], esi
    movzx edx, byte [ecx+2]
    movzx esi, byte [ebx+F_Z]
    add esi, edx
    shl esi, 16
    sub esi, [r_eye_z]
    mov [fb_v+8], esi
    ; dst camera vertex
    mov eax, [fb_c]
    imul eax, eax, NV_SIZE
    add eax, clip_in
    mov [fb_cdst], eax
    ; cx = V . R
    mov esi, cam_R
    mov edi, fb_v
    DOT3
    mov edi, [fb_cdst]
    mov [edi], eax
    mov esi, cam_U
    mov edi, fb_v
    DOT3
    mov edi, [fb_cdst]
    mov [edi+4], eax
    mov esi, cam_F
    mov edi, fb_v
    DOT3
    mov edi, [fb_cdst]
    mov [edi+8], eax
    ; u, v (corner 0/1 -> 0/65536)
    mov eax, [fb_cptr]
    movzx edx, byte [eax+3]
    shl edx, 16
    mov [edi+12], edx
    movzx edx, byte [eax+4]
    shl edx, 16
    mov [edi+16], edx
    inc dword [fb_c]
    cmp dword [fb_c], 4
    jl .corner

    ; ---- near clip ----
    CLIP_POLY
    cmp dword [clip_n], 3
    jl .next_face

    ; ---- project clipped vertices ----
    mov dword [fb_c], 0
.proj:
    mov eax, [fb_c]
    imul eax, eax, NV_SIZE
    lea esi, [clip_buf + eax]
    lea edi, [proj_buf + eax]
    PROJ_VERT
    ; water uv scroll
    cmp byte [rt_pass], 0
    je .no_scroll
    mov ecx, [fb_c]
    imul ecx, ecx, NV_SIZE
    mov eax, [water_off_u]
    add [proj_buf + ecx + 12], eax
    mov eax, [water_off_v]
    add [proj_buf + ecx + 16], eax
.no_scroll:
    inc dword [fb_c]
    mov eax, [fb_c]
    cmp eax, [clip_n]
    jl .proj

    ; ---- triangulate fan ----
    mov dword [fb_c], 2
.tri:
    mov eax, [fb_c]
    cmp eax, [clip_n]
    jge .next_face
    ; tri_buf[0] = proj[0], [1] = proj[i-1], [2] = proj[i]
    mov esi, proj_buf
    mov edi, tri_buf
    mov ecx, 5
    rep movsd
    mov eax, [fb_c]
    dec eax
    imul eax, eax, NV_SIZE
    lea esi, [proj_buf + eax]
    mov edi, tri_buf + NV_SIZE
    mov ecx, 5
    rep movsd
    mov eax, [fb_c]
    imul eax, eax, NV_SIZE
    lea esi, [proj_buf + eax]
    mov edi, tri_buf + NV_SIZE * 2
    mov ecx, 5
    rep movsd
    inc dword [pf_tris]
    mov esi, tri_buf
    call raster_tri
    inc dword [fb_c]
    jmp .tri

.next_face:
    inc dword [r_i]
    jmp .face
.done:
    ret

; ---------------- triangle rasterizer ----------------
; ESI = 3 vertices (NV_SIZE each)
raster_tri:
    pushad
    ; sort copied vertices by sy ascending
    mov edi, tri_sorted
    mov ecx, 15
    rep movsd
    ; v0 > v1 ?
    mov esi, tri_sorted
    mov edi, tri_sorted + NV_SIZE
    mov eax, [esi+4]
    cmp eax, [edi+4]
    jle .s01_done
    SWAPV
.s01_done:
    ; v1 > v2 ?
    mov esi, tri_sorted + NV_SIZE
    mov edi, tri_sorted + NV_SIZE * 2
    mov eax, [esi+4]
    cmp eax, [edi+4]
    jle .s12_done
    SWAPV
.s12_done:
    ; v0 > v1 ?
    mov esi, tri_sorted
    mov edi, tri_sorted + NV_SIZE
    mov eax, [esi+4]
    cmp eax, [edi+4]
    jle .s01b_done
    SWAPV
.s01b_done:

    ; degenerate if y0 == y2
    mov eax, [tri_sorted+4]
    cmp eax, [tri_sorted+40+4]
    jge .ret

    ; e02 always
    mov esi, tri_sorted
    mov edi, tri_sorted + NV_SIZE * 2
    mov ebx, edge_02
    EDGE_SETUP

    ; upper segment if y0 < y1: e01 + e02 over [y0,y1)
    mov eax, [tri_sorted+4]
    cmp eax, [tri_sorted+NV_SIZE+4]
    jge .no_upper
    mov esi, tri_sorted
    mov edi, tri_sorted + NV_SIZE
    mov ebx, edge_01
    EDGE_SETUP
    mov eax, [tri_sorted+4]
    add eax, 32767
    sar eax, 16
    mov [seg_ys], eax
    mov eax, [tri_sorted+NV_SIZE+4]
    add eax, 32767
    sar eax, 16
    mov [seg_ye], eax
    mov dword [seg_e1], edge_01
    mov dword [seg_e2], edge_02
    SCAN_SEG
.no_upper:
    ; lower segment if y1 < y2: e12 + e02 over [y1,y2)
    mov eax, [tri_sorted+NV_SIZE+4]
    cmp eax, [tri_sorted+NV_SIZE*2+4]
    jge .ret
    mov esi, tri_sorted + NV_SIZE
    mov edi, tri_sorted + NV_SIZE * 2
    mov ebx, edge_12
    EDGE_SETUP
    mov eax, [tri_sorted+NV_SIZE+4]
    add eax, 32767
    sar eax, 16
    mov [seg_ys], eax
    mov eax, [tri_sorted+NV_SIZE*2+4]
    add eax, 32767
    sar eax, 16
    mov [seg_ye], eax
    mov dword [seg_e1], edge_12
    mov dword [seg_e2], edge_02
    SCAN_SEG
.ret:
    popad
    ret

; ---------------- project camera vertex function (for hud.inc) ----------------
; ESI = camera vertex, EDI = projected vertex
project_vertex:
    push ebx
    PROJ_VERT
    pop ebx
    ret
