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
; Fast path: one reciprocal div (R46 = floor(2^46/dy)) + 4 imul/shrd.
; Clobbers eax, ecx, edx, esi, edi, ebp (ebp = reciprocal).
%macro EDGE_SETUP 0
    ; dy = bottom.y - top.y (always > 0)
    mov ecx, [edi+4]
    sub ecx, [esi+4]
    ; store top endpoint fields used by EDGE_INIT_ROW
    mov eax, [esi+4]
    mov [ebx+E_YTOP], eax
    mov eax, [esi+0]
    mov [ebx+E_X], eax
    mov eax, [esi+8]
    mov [ebx+E_IZ], eax
    mov eax, [esi+12]
    mov [ebx+E_U], eax
    mov eax, [esi+16]
    mov [ebx+E_V], eax
    cmp ecx, 32768
    jle %%slow
    ; reciprocal R = floor(2^46/dy), fits signed positive for dy >= 32769
    mov edx, 16384
    xor eax, eax
    div ecx
    mov ebp, eax
    ; dx = (dx_raw * R) >> 30 with saturation to +-0x7FFFFFFF
    mov eax, [edi+0]
    sub eax, [esi+0]
    imul ebp
    mov ecx, edx
    sar ecx, 30
    shrd eax, edx, 30
    mov edx, eax
    sar edx, 31
    cmp edx, ecx
    je %%dx_ok
    mov eax, 0x7FFFFFFF
    test ecx, ecx
    jns %%dx_ok
    neg eax
%%dx_ok:
    mov [ebx+E_DX], eax
    ; diz
    mov eax, [edi+8]
    sub eax, [esi+8]
    imul ebp
    shrd eax, edx, 30
    mov [ebx+E_DIZ], eax
    ; du
    mov eax, [edi+12]
    sub eax, [esi+12]
    imul ebp
    shrd eax, edx, 30
    mov [ebx+E_DU], eax
    ; dv
    mov eax, [edi+16]
    sub eax, [esi+16]
    imul ebp
    shrd eax, edx, 30
    mov [ebx+E_DV], eax
    jmp %%done
%%slow:
    ; sub-pixel height: raw diffs stored first (DIVSL clobbers esi/edi)
    mov eax, [edi+0]
    sub eax, [esi+0]
    mov [ebx+E_DX], eax
    mov eax, [edi+8]
    sub eax, [esi+8]
    mov [ebx+E_DIZ], eax
    mov eax, [edi+12]
    sub eax, [esi+12]
    mov [ebx+E_DU], eax
    mov eax, [edi+16]
    sub eax, [esi+16]
    mov [ebx+E_DV], eax
    mov eax, [ebx+E_DX]
    DIVSL
    mov [ebx+E_DX], eax
    mov eax, [ebx+E_DIZ]
    DIVSL
    mov [ebx+E_DIZ], eax
    mov eax, [ebx+E_DU]
    DIVSL
    mov [ebx+E_DU], eax
    mov eax, [ebx+E_DV]
    DIVSL
    mov [ebx+E_DV], eax
%%done:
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
; ESI = camera vertex, EDI = projected vertex. Clobbers eax, ebx, ecx, edx.
; One unsigned div yields iz8 = 2^40/z (16.16 inverse depth + 8 fractional
; bits, used for both the z-buffer and the screen projection):
;   sx = HALF_W + ((cx * iz8) >> 16)   sy = HALF_H - ((cy * iz8) >> 16)
%macro PROJ_VERT 0
    ; iz8 = 2^40 / z  (2^40 = 256 * 2^32; z >= NEAR_Z so quotient < 2^27)
    mov edx, 256
    xor eax, eax
    div dword [esi+8]
    mov [edi+8], eax
    ; sx
    mov eax, [esi]
    imul dword [edi+8]
    mov ecx, edx
    sar ecx, 16
    shrd eax, edx, 16
    mov edx, eax
    sar edx, 31
    cmp ecx, edx
    je %%sx_ok
    mov eax, 0x30000000
    test ecx, ecx
    jns %%sx_ok
    neg eax
%%sx_ok:
    add eax, RENDER_HALF_W * 65536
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
    imul dword [edi+8]
    mov ecx, edx
    sar ecx, 16
    shrd eax, edx, 16
    mov edx, eax
    sar edx, 31
    cmp ecx, edx
    je %%sy_ok
    mov eax, 0x30000000
    test ecx, ecx
    jns %%sy_ok
    neg eax
%%sy_ok:
    mov ebx, RENDER_HALF_H * 65536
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
    mov eax, [esi]
    mov [edi], eax
    mov eax, [esi+4]
    mov [edi+4], eax
    mov eax, [esi+8]
    mov [edi+8], eax
    mov eax, [esi+12]
    mov [edi+12], eax
    mov eax, [esi+16]
    mov [edi+16], eax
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
    mov eax, [esi]
    mov [edi], eax
    mov eax, [esi+4]
    mov [edi+4], eax
    mov eax, [esi+8]
    mov [edi+8], eax
    mov eax, [esi+12]
    mov [edi+12], eax
    mov eax, [esi+16]
    mov [edi+16], eax
    inc dword [clip_n]
%%no_emit:
    mov ecx, ebp
    inc ebp
    cmp ebp, 4
    jl %%edge
    popad
%endmacro

; ---------------- scan a triangle segment (macro) ----------------
; seg_e1, seg_e2, [seg_ys, seg_ye). Uses rt_tex (palette LUT row + tile ptr),
; rt_pass. Clobbers all GPRs (called only from raster_tri, which has pushad).
%macro SCAN_SEG 0
    mov eax, [seg_ys]
    cmp eax, [seg_ye]
    jge %%ret
    cmp eax, 0
    jge %%ys_ok
    xor eax, eax
%%ys_ok:
    mov [seg_ys], eax
    mov ebx, [seg_ye]
    cmp ebx, RENDER_H
    jle %%ye_ok
    mov ebx, RENDER_H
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

    ; edges of a triangle never cross inside a segment: order once (e1 = left).
    ; Both edges can meet exactly on the first scanline center at the shared
    ; apex (e1x == e2x, e.g. a vertex y sitting right on a row center): break
    ; the tie by slope so e1 is the edge with the smaller x on all later rows.
    ; Without this, e1/e2 stay swapped and every row is rejected (x1 < x0),
    ; leaving a see-through triangular hole in the face.
    mov eax, [e1x]
    cmp eax, [e2x]
    jl %%ordered
    jg %%swap
    mov ebx, [seg_e1]
    mov ecx, [seg_e2]
    mov edx, [ebx+E_DX]
    cmp edx, [ecx+E_DX]
    jle %%ordered
%%swap:
    mov eax, [seg_e1]
    mov ebx, [seg_e2]
    mov [seg_e1], ebx
    mov [seg_e2], eax
    mov eax, [e1x]
    mov ebx, [e2x]
    mov [e1x], ebx
    mov [e2x], eax
    mov eax, [e1iz]
    mov ebx, [e2iz]
    mov [e1iz], ebx
    mov [e2iz], eax
    mov eax, [e1u]
    mov ebx, [e2u]
    mov [e1u], ebx
    mov [e2u], eax
    mov eax, [e1v]
    mov ebx, [e2v]
    mov [e1v], ebx
    mov [e2v], eax
%%ordered:
    ; horizontal interpolation slopes are constant for an affine face: compute
    ; once per face from the first scanline's edge pair (not per row).
    cmp dword [tri_slopes], 0
    jne %%slopes_ok
    mov ecx, [e2x]
    sub ecx, [e1x]
    cmp ecx, 32768
    jle %%slopes_slow
    ; fast reciprocal: R46 = floor(2^46 / spanwidth)
    mov edx, 16384
    xor eax, eax
    div ecx
    mov esi, eax
    mov eax, [e2iz]
    sub eax, [e1iz]
    imul esi
    shrd eax, edx, 30
    mov [s_iz], eax
    mov eax, [e2u]
    sub eax, [e1u]
    imul esi
    shrd eax, edx, 30
    mov [s_u], eax
    mov eax, [e2v]
    sub eax, [e1v]
    imul esi
    shrd eax, edx, 30
    add eax, 8
    sar eax, 4
    mov [s_v], eax
    mov dword [tri_slopes], 1
    jmp %%slopes_ok
%%slopes_slow:
    mov eax, [e2iz]
    sub eax, [e1iz]
    DIVSL
    mov [s_iz], eax
    mov eax, [e2u]
    sub eax, [e1u]
    DIVSL
    mov [s_u], eax                  ; u kept in raw 16.16 units (texel in bits 12..15)
    mov eax, [e2v]
    sub eax, [e1v]
    DIVSL
    add eax, 8
    sar eax, 4
    mov [s_v], eax                  ; v scaled >>4 (texel in bits 8..11)
    mov dword [tri_slopes], 1
%%slopes_ok:
    ; edge walker state packed in XMM registers (x, iz, u, v = 4 dwords) so
    ; advancing both edges is 2 paddd instead of 8 load/add/store pairs.
    movdqu xmm4, [e1x]
    movdqu xmm5, [e2x]
    mov esi, [seg_e1]
    movdqu xmm6, [esi+E_DX]
    mov esi, [seg_e2]
    movdqu xmm7, [esi+E_DX]
    mov eax, [seg_ys]
    mov [seg_y], eax
    imul eax, eax, RENDER_W
    mov [s_rowbase], eax
%%row:
    mov eax, [seg_y]
    cmp eax, [seg_ye]
    jge %%ret
    ; span x0..x1 (e1 left, e2 right)
    mov eax, [e1x]
    add eax, 32767
    sar eax, 16
    test eax, eax
    jns %%x0ok
    xor eax, eax
%%x0ok:
    mov [sx0], eax
    cmp eax, RENDER_W
    jge %%advrow
    mov ebx, [e2x]
    add ebx, 32767
    sar ebx, 16
    cmp ebx, RENDER_W
    jle %%x1ok
    mov ebx, RENDER_W
%%x1ok:
    cmp ebx, eax
    jle %%advrow
    mov [sx1], ebx

    ; dxc = center(x0) - lx
    shl eax, 16
    add eax, 32768
    sub eax, [e1x]
    mov [dxc], eax

    ; values at first pixel center of the span
    mov eax, [s_iz]
    imul dword [dxc]
    shrd eax, edx, 16
    add eax, [e1iz]
    mov [c_iz], eax
    mov eax, [s_u]
    imul dword [dxc]
    shrd eax, edx, 16
    add eax, [e1u]
    mov ecx, eax
    mov eax, [s_v]
    imul dword [dxc]
    shrd eax, edx, 16
    add eax, [e1v]
    sar eax, 4
    mov edx, eax

    ; pixel pointers
    mov ebp, [rt_tex]
    mov eax, [s_rowbase]
    add eax, [sx0]
    shl eax, 2
    mov edi, eax
    add edi, zbuf
    mov esi, eax
    add esi, [lfb_base]
    mov ebx, [sx1]
    sub ebx, [sx0]
    mov [pix_cnt], ebx

    ; texture index from u/v: ecx raw u (16.16), edx v>>4; index in low byte
    ; solid faces have v in [0,1) so dh high nibble is 0 -> upper bits 0
    mov ebx, [c_iz]
    cmp byte [rt_pass], 0
    jne %%water_loop4
%%solid_loop4:
    cmp dword [pix_cnt], 4
    jl %%solid_tail
    ; pixel 0
    cmp ebx, [edi]
    jle %%s0
    mov [edi], ebx
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    mov eax, [ebp + eax*4]
    mov [esi], eax
%%s0:
    add ecx, [s_u]
    add edx, [s_v]
    add ebx, [s_iz]
    ; pixel 1
    cmp ebx, [edi+4]
    jle %%s1
    mov [edi+4], ebx
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    mov eax, [ebp + eax*4]
    mov [esi+4], eax
%%s1:
    add ecx, [s_u]
    add edx, [s_v]
    add ebx, [s_iz]
    ; pixel 2
    cmp ebx, [edi+8]
    jle %%s2
    mov [edi+8], ebx
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    mov eax, [ebp + eax*4]
    mov [esi+8], eax
%%s2:
    add ecx, [s_u]
    add edx, [s_v]
    add ebx, [s_iz]
    ; pixel 3
    cmp ebx, [edi+12]
    jle %%s3
    mov [edi+12], ebx
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    mov eax, [ebp + eax*4]
    mov [esi+12], eax
%%s3:
    add ecx, [s_u]
    add edx, [s_v]
    add ebx, [s_iz]
    add edi, 16
    add esi, 16
    sub dword [pix_cnt], 4
    jmp %%solid_loop4
%%solid_tail:
    cmp dword [pix_cnt], 0
    jle %%advrow
%%solid_tail1:
    cmp ebx, [edi]
    jle %%st_next
    mov [edi], ebx
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    mov eax, [ebp + eax*4]
    mov [esi], eax
%%st_next:
    add edi, 4
    add esi, 4
    add ecx, [s_u]
    add edx, [s_v]
    add ebx, [s_iz]
    dec dword [pix_cnt]
    jnz %%solid_tail1
    jmp %%advrow
%%water_loop4:
    cmp dword [pix_cnt], 4
    jl %%water_tail
    ; pixel 0
    cmp ebx, [edi]
    jle %%w0
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    movzx eax, al
    mov eax, [ebp + eax*4]
    and eax, 0x00FEFEFE
    mov [rt_wtmp], eax
    and dword [esi], 0x00FCFCFC
    shr dword [esi], 2
    add [esi], eax
    mov eax, [rt_wtmp]
    and eax, 0x00FCFCFC
    shr eax, 2
    sub [esi], eax
%%w0:
    add ecx, [s_u]
    add edx, [s_v]
    add ebx, [s_iz]
    ; pixel 1
    cmp ebx, [edi+4]
    jle %%w1
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    movzx eax, al
    mov eax, [ebp + eax*4]
    and eax, 0x00FEFEFE
    mov [rt_wtmp], eax
    and dword [esi+4], 0x00FCFCFC
    shr dword [esi+4], 2
    add [esi+4], eax
    mov eax, [rt_wtmp]
    and eax, 0x00FCFCFC
    shr eax, 2
    sub [esi+4], eax
%%w1:
    add ecx, [s_u]
    add edx, [s_v]
    add ebx, [s_iz]
    ; pixel 2
    cmp ebx, [edi+8]
    jle %%w2
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    movzx eax, al
    mov eax, [ebp + eax*4]
    and eax, 0x00FEFEFE
    mov [rt_wtmp], eax
    and dword [esi+8], 0x00FCFCFC
    shr dword [esi+8], 2
    add [esi+8], eax
    mov eax, [rt_wtmp]
    and eax, 0x00FCFCFC
    shr eax, 2
    sub [esi+8], eax
%%w2:
    add ecx, [s_u]
    add edx, [s_v]
    add ebx, [s_iz]
    ; pixel 3
    cmp ebx, [edi+12]
    jle %%w3
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    movzx eax, al
    mov eax, [ebp + eax*4]
    and eax, 0x00FEFEFE
    mov [rt_wtmp], eax
    and dword [esi+12], 0x00FCFCFC
    shr dword [esi+12], 2
    add [esi+12], eax
    mov eax, [rt_wtmp]
    and eax, 0x00FCFCFC
    shr eax, 2
    sub [esi+12], eax
%%w3:
    add ecx, [s_u]
    add edx, [s_v]
    add ebx, [s_iz]
    add edi, 16
    add esi, 16
    sub dword [pix_cnt], 4
    jmp %%water_loop4
%%water_tail:
    cmp dword [pix_cnt], 0
    jle %%advrow
%%water_tail1:
    cmp ebx, [edi]
    jle %%w_next
    movzx eax, ch
    mov ah, dh
    shr eax, 4
    movzx eax, al
    mov eax, [ebp + eax*4]
    and eax, 0x00FEFEFE
    mov [rt_wtmp], eax
    and dword [esi], 0x00FCFCFC
    shr dword [esi], 2
    add [esi], eax
    mov eax, [rt_wtmp]
    and eax, 0x00FCFCFC
    shr eax, 2
    sub [esi], eax
%%w_next:
    add edi, 4
    add esi, 4
    add ecx, [s_u]
    add edx, [s_v]
    add ebx, [s_iz]
    dec dword [pix_cnt]
    jnz %%water_tail1
%%advrow:
    paddd xmm4, xmm6
    paddd xmm5, xmm7
    movdqu [e1x], xmm4
    movdqu [e2x], xmm5
    add dword [s_rowbase], RENDER_W
    inc dword [seg_y]
    jmp %%row
%%ret:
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
    ; 3D scene is rendered into the half-res buffer; HUD/held draw full-res
    mov eax, [lfb_base]
    mov [rt_lfb_save], eax
    mov dword [lfb_base], fb_half
    call clear_zbuf
    ; cloud drift (16.16 map texels; ~1.2 blocks/s along +X, slight +Z)
    mov eax, [elapsed]
    imul eax, eax, 96
    add [cloud_u], eax
    mov eax, [elapsed]
    imul eax, eax, 32
    add [cloud_v], eax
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
    call render_mobs
    mov byte [rt_pass], 1
    call render_pass
    call draw_highlight
    ; restore display target and upscale 512x384 -> 1024x768
    mov eax, [rt_lfb_save]
    mov [lfb_base], eax
    call upscale_half
    call particles_draw
    call draw_held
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

    ; cx = RENDER_HALF_W + ((sx<<16)/sz * RENDER_FOCAL)>>16
    mov eax, [sun_sx]
    cdq
    shld edx, eax, 16
    shl eax, 16
    idiv dword [sun_sz]
    mov ebx, RENDER_FOCAL
    imul ebx
    shrd eax, edx, 16
    sar eax, 16
    add eax, RENDER_HALF_W
    mov [sun_cx], eax
    ; cy = RENDER_HALF_H - ...
    mov eax, [sun_sy]
    cdq
    shld edx, eax, 16
    shl eax, 16
    idiv dword [sun_sz]
    mov ebx, RENDER_FOCAL
    imul ebx
    shrd eax, edx, 16
    sar eax, 16
    mov ebx, RENDER_HALF_H
    sub ebx, eax
    mov [sun_cy], ebx

    mov dword [sun_row], -62
.row:
    mov dword [sun_col], -62
.col:
    mov eax, [sun_col]
    mov ebx, eax
    imul eax, eax                   ; dx^2
    mov ecx, [sun_row]
    mov edx, ecx
    imul ecx, ecx
    add eax, ecx                    ; d2
    cmp eax, 62*62
    jge .skip
    mov ecx, eax                    ; d2
    mov eax, [sun_cx]
    add eax, ebx
    test eax, eax
    js .skip
    cmp eax, RENDER_W
    jge .skip
    mov esi, [sun_cy]
    add esi, edx
    test esi, esi
    js .skip
    cmp esi, RENDER_H
    jge .skip
    imul esi, esi, RENDER_W
    add esi, eax
    shl esi, 2
    add esi, [lfb_base]
    cmp ecx, 12*12
    jge .not_disc
    mov dword [esi], 0x00FFF7D8
    jmp .skip
.not_disc:
    cmp ecx, 37*37
    jge .halo
    ; inner warm corona: w = (37^2 - d2) * 112 >> 8, clamped 200
    mov eax, 37*37
    sub eax, ecx
    imul eax, eax, 112
    shr eax, 8
    cmp eax, 200
    jbe .gwok
    mov eax, 200
.gwok:
    mov edi, 0x00FFF4BE             ; warm sunlight tint
    jmp .blend
.halo:
    ; outer soft halo: quadratic falloff w = (62^2 - d2)^2 >> 16, clamped 44
    mov eax, 62*62
    sub eax, ecx
    imul eax, eax
    shr eax, 16
    cmp eax, 44
    jbe .hwok
    mov eax, 44
.hwok:
    mov edi, 0x00FFE6B4             ; pale golden haze
.blend:
    mov ecx, eax                    ; w
    mov ebx, [esi]
    ; R
    mov edx, ebx
    shr edx, 16
    and edx, 255
    mov eax, edi
    shr eax, 16
    and eax, 255
    sub eax, edx
    imul eax, ecx
    sar eax, 8
    add edx, eax
    shl edx, 16
    mov [sun_tr], edx
    ; G
    mov edx, ebx
    shr edx, 8
    and edx, 255
    mov eax, edi
    shr eax, 8
    and eax, 255
    sub eax, edx
    imul eax, ecx
    sar eax, 8
    add edx, eax
    shl edx, 8
    or [sun_tr], edx
    ; B
    mov edx, ebx
    and edx, 255
    mov eax, edi
    and eax, 255
    sub eax, edx
    imul eax, ecx
    sar eax, 8
    add edx, eax
    or [sun_tr], edx
    mov edx, [sun_tr]
    mov [esi], edx
.skip:
    inc dword [sun_col]
    cmp dword [sun_col], 63
    jl .col
    inc dword [sun_row]
    cmp dword [sun_row], 63
    jl .row
.done:
    popad
    ret

; ---------------- render pass over faces ----------------
FOG_FULL_Z  equ FOG_FULL_Y * 65536
CH_Z_BACK   equ -12 * 65536
CH_Z_FAR    equ (FOG_FULL_Y + 10) * 65536
CH_MARGIN_X equ 20 * 65536
CH_MARGIN_Y equ 18 * 65536
SLOPE_X16   equ 0x10000                 ; tan(HFOV/2)  (512/512)
SLOPE_Y16   equ 0x0C000                 ; tan(VFOV/2)  (384/512)
LAT_MARGIN  equ 0x1999A                 ; 1.6 blocks

; ---------------- per-frame face corner constructor tables ----------------
; Corners of an axis-aligned face = camera-space face center + offsets from
; precomputed per-direction vectors (see face_ctor_desc in data.inc), which
; removes 12 DOT3 products per drawn face.
build_face_ctors:
    ; world axis columns in camera space: X=(rx,ux,fx) Y=(ry,uy,fy) Z=(rz,uz,fz)
    mov eax, [cam_rx]
    mov [axis_full+0], eax
    mov eax, [cam_ux]
    mov [axis_full+4], eax
    mov eax, [cam_fx]
    mov [axis_full+8], eax
    mov eax, [cam_ry]
    mov [axis_full+12], eax
    mov eax, [cam_uy]
    mov [axis_full+16], eax
    mov eax, [cam_fy]
    mov [axis_full+20], eax
    mov eax, [cam_rz]
    mov [axis_full+24], eax
    mov eax, [cam_uz]
    mov [axis_full+28], eax
    mov eax, [cam_fz]
    mov [axis_full+32], eax
    xor ecx, ecx
.bhalf:
    mov eax, [axis_full + ecx*4]
    sar eax, 1
    mov [axis_half + ecx*4], eax
    inc ecx
    cmp ecx, 9
    jl .bhalf
    xor ebp, ebp
.bdir:
    mov esi, ebp
    shl esi, 3
    add esi, face_ctor_desc
    imul edi, ebp, 36
    add edi, face_ctor_tab
    xor ecx, ecx
.bc0:
    movzx eax, byte [esi+0]         ; a1
    imul eax, eax, 12
    mov edx, [axis_half + eax + ecx*4]
    cmp byte [esi+1], 0             ; s1
    je .bc0a
    neg edx
.bc0a:
    movzx eax, byte [esi+2]         ; a2
    imul eax, eax, 12
    mov eax, [axis_half + eax + ecx*4]
    cmp byte [esi+3], 0             ; s2
    je .bc0b
    neg eax
.bc0b:
    add eax, edx
    mov [edi + ecx*4], eax
    inc ecx
    cmp ecx, 3
    jl .bc0
    xor ecx, ecx
.be1:
    movzx eax, byte [esi+4]         ; e1 axis
    imul eax, eax, 12
    mov eax, [axis_full + eax + ecx*4]
    cmp byte [esi+5], 0
    je .be1a
    neg eax
.be1a:
    mov [edi + 12 + ecx*4], eax
    movzx eax, byte [esi+6]         ; e3 axis
    imul eax, eax, 12
    mov eax, [axis_full + eax + ecx*4]
    cmp byte [esi+7], 0
    je .be3a
    neg eax
.be3a:
    mov [edi + 24 + ecx*4], eax
    inc ecx
    cmp ecx, 3
    jl .be1
    inc ebp
    cmp ebp, 6
    jl .bdir
    ret

; ---------------- render pass over faces ----------------
; rt_pass = 0: solid + lava faces; water faces are queued into wlist.
; rt_pass = 1: water faces only, iterating wlist (no second full scan).
render_pass:
    call build_face_ctors
    mov eax, [player_x]
    mov [r_eye_x], eax
    mov eax, [player_y]
    add eax, 0x19EB8                ; eye 1.62
    mov [r_eye_y], eax
    mov eax, [player_z]
    mov [r_eye_z], eax
    cmp byte [rt_pass], 0
    jne .water_start
    mov dword [wlist_n], 0
    mov dword [r_ci], 0
.chunk:
    mov eax, [r_ci]
    cmp eax, NCHUNKS
    jge .done
    cmp dword [chunk_cnt + eax*4], 0
    je .next_chunk
    ; chunk center - eye -> fb_v
    mov edx, [chunk_wx + eax*4]
    sub edx, [r_eye_x]
    mov [fb_v], edx
    mov edx, [chunk_wy + eax*4]
    sub edx, [r_eye_y]
    mov [fb_v+4], edx
    mov edx, [chunk_wz + eax*4]
    sub edx, [r_eye_z]
    mov [fb_v+8], edx
    ; camera-space F depth first: most chunks are behind the camera / too far
    mov esi, cam_F
    mov edi, fb_v
    DOT3
    ; range cull: behind camera or fully fogged away
    cmp eax, CH_Z_BACK
    jl .next_chunk
    cmp eax, CH_Z_FAR
    jg .next_chunk
    mov [fb_ccz], eax
    mov esi, cam_R
    mov edi, fb_v
    DOT3
    mov [fb_ccx], eax
    mov esi, cam_U
    mov edi, fb_v
    DOT3
    mov [fb_ccy], eax
    mov eax, [fb_ccz]
    ; |ccz| in eax, save in ebp? use ebx
    mov ebx, eax
    sar ebx, 31
    xor eax, ebx
    sub eax, ebx                    ; |ccz|
    ; lateral X: |ccx| > |ccz|*SLOPE_X + CH_MARGIN_X
    mov edx, eax
    add edx, CH_MARGIN_X
    mov ecx, [fb_ccx]
    mov ebx, ecx
    sar ebx, 31
    xor ecx, ebx
    sub ecx, ebx
    cmp ecx, edx
    jg .next_chunk
    ; lateral Y: |ccy| > |ccz|*SLOPE_Y + CH_MARGIN_Y
    mov esi, SLOPE_Y16
    imul esi
    shrd eax, edx, 16
    add eax, CH_MARGIN_Y
    mov ecx, [fb_ccy]
    mov ebx, ecx
    sar ebx, 31
    xor ecx, ebx
    sub ecx, ebx
    cmp ecx, eax
    jg .next_chunk
    ; face range for this chunk
    mov eax, [r_ci]
    mov edx, [chunk_start + eax*4]
    mov [r_i], edx
    add edx, [chunk_cnt + eax*4]
    mov [r_end], edx
.face:
    mov eax, [r_i]
    cmp eax, [r_end]
    jge .next_chunk
    mov [fb_fidx], eax
    imul eax, eax, FACE_SIZE
    add eax, face_buf
    mov [fb_faceptr], eax
    movzx edx, byte [eax+F_BLK]
    cmp edx, BLK_WATER
    je .queue_water
    cmp edx, BLK_WFLOW
    jb .face_have_ptr
.queue_water:
    ; remember water face for the water pass (solid pass still has the
    ; chunk frustum cull applied, so the set matches the old second scan)
    mov edx, [wlist_n]
    cmp edx, WLIST_MAX
    jge .next_face
    mov ecx, [r_i]
    mov [wlist + edx*4], ecx
    inc dword [wlist_n]
    jmp .next_face
.water_start:
    mov dword [r_wi], 0
.wl_loop:
    mov eax, [r_wi]
    cmp eax, [wlist_n]
    jge .done
    mov eax, [wlist + eax*4]
    mov [fb_fidx], eax
    imul eax, eax, FACE_SIZE
    add eax, face_buf
    mov [fb_faceptr], eax
.face_have_ptr:
    ; direction
    movzx ecx, byte [eax+F_DIR]
    mov [fb_dir], ecx
    ; direct backface cull: eye must lie on the outer side of the face plane
    mov edx, ecx
    shr edx, 1                      ; axis 0/1/2
    movzx esi, byte [eax + edx + F_X]
    shl esi, 16
    mov edi, [r_eye_x + edx*4]
    test ecx, 1
    jnz .bf_neg
    add esi, 65536                  ; +axis face plane at block + 1
    cmp edi, esi
    jle .next_face
    jmp .bf_ok
.bf_neg:
    cmp edi, esi                    ; -axis face plane at block
    jge .next_face
.bf_ok:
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

    ; camera-space center: F depth first (cull far/behind before R,U dots)
    mov esi, cam_F
    mov edi, fb_v
    DOT3
    mov [fb_ccz], eax
    cmp eax, -0x10000
    jl .next_face
    cmp eax, FOG_FULL_Z
    jge .next_face
    mov esi, cam_R
    mov edi, fb_v
    DOT3
    mov [fb_ccx], eax
    mov esi, cam_U
    mov edi, fb_v
    DOT3
    mov [fb_ccy], eax

    ; lateral cull X: |ccx| > ccz*SLOPE_X + 1.6 blocks
    mov eax, [fb_ccz]
    mov esi, SLOPE_X16
    imul esi
    shrd eax, edx, 16
    add eax, LAT_MARGIN
    mov [fb_thr], eax
    mov eax, [fb_ccx]
    cdq
    xor eax, edx
    sub eax, edx
    cmp eax, [fb_thr]
    jg .next_face
    ; lateral cull Y: |ccy| > ccz*SLOPE_Y + 1.6 blocks
    mov eax, [fb_ccz]
    mov esi, SLOPE_Y16
    imul esi
    shrd eax, edx, 16
    add eax, LAT_MARGIN
    mov [fb_thr], eax
    mov eax, [fb_ccy]
    cdq
    xor eax, edx
    sub eax, edx
    cmp eax, [fb_thr]
    jg .next_face

    ; palette LUT base pointer: lut_pal + (dir*8 + fog)*LUT_ROW_BYTES + slot*1024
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
    add edx, eax                    ; palette row 0..47
    imul edx, edx, LUT_ROW_BYTES
    mov ebx, [fb_faceptr]
    movzx eax, byte [ebx+F_TILE]
    ; texture LOD by camera-space depth: far faces sample the box-filtered
    ; mip copies of the tile (removes minification shimmer when flying)
    cmp dword [fb_ccz], MIP2_Z
    jge .mip2
    cmp dword [fb_ccz], MIP1_Z
    jl .mip_ok
    add eax, TILE_MIP1
    jmp .mip_ok
.mip2:
    add eax, TILE_MIP2
.mip_ok:
    shl eax, 10                     ; * 1024 bytes (256 texel colors * 4)
    add eax, edx
    add eax, lut_pal
    mov [rt_tex], eax

    ; ---- transform 4 corners to camera-space clip_in ----
    ; Face center camera coords are already in fb_ccx/ccy/ccz; corners come
    ; from the per-frame offset table (c0, c0+e1, c0+e1+e3, c0+e3).
    mov ecx, [fb_dir]
    imul ebp, ecx, 36
    add ebp, face_ctor_tab
    mov eax, [fb_ccx]
    add eax, [ebp+0]
    mov [clip_in+0], eax
    mov eax, [fb_ccy]
    add eax, [ebp+4]
    mov [clip_in+4], eax
    mov eax, [fb_ccz]
    add eax, [ebp+8]
    mov [clip_in+8], eax
    ; c1 = c0 + e1
    mov eax, [clip_in+0]
    add eax, [ebp+12]
    mov [clip_in+20], eax
    mov eax, [clip_in+4]
    add eax, [ebp+16]
    mov [clip_in+24], eax
    mov eax, [clip_in+8]
    add eax, [ebp+20]
    mov [clip_in+28], eax
    ; c3 = c0 + e3
    mov eax, [clip_in+0]
    add eax, [ebp+24]
    mov [clip_in+60], eax
    mov eax, [clip_in+4]
    add eax, [ebp+28]
    mov [clip_in+64], eax
    mov eax, [clip_in+8]
    add eax, [ebp+32]
    mov [clip_in+68], eax
    ; c2 = c1 + e3
    mov eax, [clip_in+20]
    add eax, [ebp+24]
    mov [clip_in+40], eax
    mov eax, [clip_in+24]
    add eax, [ebp+28]
    mov [clip_in+44], eax
    mov eax, [clip_in+28]
    add eax, [ebp+32]
    mov [clip_in+48], eax
    ; u, v (corner 0/1 -> 0/65536) from corner_tab bytes 3 and 4
    shl ecx, 5                      ; dir * 4 corners * 8 bytes
    add ecx, corner_tab
    xor ebx, ebx
.uv_c:
    movzx eax, byte [ecx+3]
    shl eax, 16
    mov [clip_in + ebx + 12], eax
    movzx eax, byte [ecx+4]
    shl eax, 16
    mov [clip_in + ebx + 16], eax
    add ecx, 8
    add ebx, NV_SIZE
    cmp ebx, 4 * NV_SIZE
    jl .uv_c

    ; ---- water faces: lower each corner by its stored delta (1/128 block) ----
    ; wcor_buf[face index] holds 4 deltas in corner_tab vertex order (top /
    ; side-top corners only; zeros for base vertices). Camera-space delta for
    ; world offset -d/128 along Y = -(d * cam_uy >> 7) on Y, same with cam_fy on Z.
    cmp byte [rt_pass], 0
    je .hgt_done
    mov edx, [fb_fidx]
    shl edx, 2
    add edx, wcor_buf
    ; side faces: crop texture V to [delta/128 .. 1] so low water shows a
    ; thin slice of the flow texture instead of squashing the whole tile
    mov ecx, [fb_dir]
    cmp ecx, DIR_PY
    je .wc_nouv
    cmp ecx, DIR_NY
    je .wc_nouv
    movzx ecx, byte [edx]
    shl ecx, 9
    mov [clip_in + 16], ecx
    movzx ecx, byte [edx+1]
    shl ecx, 9
    mov [clip_in + 36], ecx
.wc_nouv:
    xor eax, eax                    ; vertex byte offset into clip_in
.wc_lp:
    movzx ecx, byte [edx]
    test ecx, ecx
    jz .wc_next
    imul ecx, dword [cam_uy]
    sar ecx, 7
    neg ecx
    add [clip_in + eax + 4], ecx
    movzx ecx, byte [edx]
    imul ecx, dword [cam_fy]
    sar ecx, 7
    neg ecx
    add [clip_in + eax + 8], ecx
.wc_next:
    inc edx
    add eax, NV_SIZE
    cmp eax, 4 * NV_SIZE
    jl .wc_lp
.hgt_done:

    ; ---- near clip (fast path: all corners in front) ----
    cmp dword [clip_in+8], NEAR_Z
    jl .do_clip
    cmp dword [clip_in+28], NEAR_Z
    jl .do_clip
    cmp dword [clip_in+48], NEAR_Z
    jl .do_clip
    cmp dword [clip_in+68], NEAR_Z
    jl .do_clip
    mov dword [clip_n], 4
    mov dword [clip_src], clip_in
    jmp .clip_done
.do_clip:
    CLIP_POLY
    cmp dword [clip_n], 3
    jl .next_face
    mov dword [clip_src], clip_buf
.clip_done:

    ; ---- project clipped vertices ----
    mov dword [fb_c], 0
.proj:
    mov eax, [fb_c]
    imul eax, eax, NV_SIZE
    mov esi, [clip_src]
    add esi, eax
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

    ; ---- triangulate fan + inline rasterizer (no call/ret, no pushad) ----
    mov dword [fb_c], 2
.tri:
    mov eax, [fb_c]
    cmp eax, [clip_n]
    jge .next_face
    ; vertex pointers: esi = proj[0], edi = proj[i-1], ebp = proj[i]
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
    jge .tnext                    ; degenerate y0 == y2
    mov [tri_v0], esi
    mov [tri_v1], edi
    mov [tri_v2], ebp
    mov dword [tri_slopes], 0

    ; e02 always
    mov edi, ebp
    mov ebx, edge_02
    EDGE_SETUP

    ; upper segment if y0 < y1: e01 + e02 over [y0,y1)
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
    ; lower segment if y1 < y2: e12 + e02 over [y1,y2)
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
.next_face:
    cmp byte [rt_pass], 0
    jne .wl_next
    inc dword [r_i]
    jmp .face
.wl_next:
    inc dword [r_wi]
    jmp .wl_loop
.next_chunk:
    inc dword [r_ci]
    jmp .chunk
.done:
    ret

; ---------------- project camera vertex function (for hud.inc) ----------------
; ESI = camera vertex, EDI = projected vertex
project_vertex:
    push ebx
    PROJ_VERT
    pop ebx
    ret
