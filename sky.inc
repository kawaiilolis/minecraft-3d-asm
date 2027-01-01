; =====================================================================
;  MINECRAFT 3D ASM - dynamic world-space sky
;  - pitch-correct gradient LUT (sky_lut, indexed by view ray height)
;  - flat cloud layer above the world: per-row ray/plane intersection,
;    linear texel steps across the row, drifting tileable cloud_map (64x64)
;  - clear_sky fills fb_half (RENDER_W x RENDER_H) or underwater colour
; =====================================================================

SKY_TOP      equ 0x002C62C8          ; zenith deep blue
SKY_MID      equ 0x005C98E6          ; mid sky azure
SKY_HOR      equ 0x00B6DCF8          ; pale horizon
SKY_SPLIT    equ 22938               ; 0.35 * 65536 (MID stop position)
SKY_CLOUD_R  equ 242
SKY_CLOUD_G  equ 248
SKY_CLOUD_B  equ 255
CLOUD_Y      equ (96 << 16)          ; cloud layer altitude (16.16)
CLOUD_DMAX   equ 230                 ; cloud fade-out distance (blocks)
CLOUD_MAP_N  equ 64

; ---------------- boot: sky gradient LUT (1024 entries) ----------------
build_sky_lut:
    pushad
    xor ebx, ebx
.row:
    ; t (16.16): 0 at/below horizon (index 512), 1 at zenith (index 768)
    mov eax, ebx
    sub eax, 512
    jle .t0
    shl eax, 8
    cmp eax, 65536
    jle .tok
    mov eax, 65536
    jmp .tok
.t0:
    xor eax, eax
.tok:
    mov [sk_t], eax
    cmp eax, SKY_SPLIT
    jl .seg1
    sub eax, SKY_SPLIT
    imul eax, eax, 65536
    mov ecx, 65536 - SKY_SPLIT
    xor edx, edx
    div ecx
    mov [sk_f], eax
    mov eax, SKY_MID
    mov ecx, SKY_TOP
    jmp .blend
.seg1:
    imul eax, eax, 65536
    mov ecx, SKY_SPLIT
    xor edx, edx
    div ecx
    mov [sk_f], eax
    mov eax, SKY_HOR
    mov ecx, SKY_MID
.blend:
    mov [sk_c0], eax
    mov [sk_c1], ecx
    ; r
    mov eax, [sk_c0]
    shr eax, 16
    and eax, 255
    mov ecx, [sk_c1]
    shr ecx, 16
    and ecx, 255
    sub ecx, eax
    imul ecx, [sk_f]
    sar ecx, 16
    add eax, ecx
    mov [sk_r], eax
    ; g
    mov eax, [sk_c0]
    shr eax, 8
    and eax, 255
    mov ecx, [sk_c1]
    shr ecx, 8
    and ecx, 255
    sub ecx, eax
    imul ecx, [sk_f]
    sar ecx, 16
    add eax, ecx
    mov [sk_g], eax
    ; b
    mov eax, [sk_c0]
    and eax, 255
    mov ecx, [sk_c1]
    and ecx, 255
    sub ecx, eax
    imul ecx, [sk_f]
    sar ecx, 16
    add eax, ecx
    mov [sk_b], eax
    mov eax, [sk_r]
    shl eax, 16
    mov ecx, [sk_g]
    shl ecx, 8
    or eax, ecx
    or eax, [sk_b]
    mov [sky_lut + ebx*4], eax
    inc ebx
    cmp ebx, 1024
    jl .row
    popad
    ret

; ---------------- boot: tileable cloud_map (64x64 alpha 0..63) ----------------
; cloud_hash: EAX=x, ECX=y, EDX=seed -> EAX = 0..65535. Clobbers ECX, EDX.
cloud_hash:
    imul eax, eax, 374761393
    imul ecx, ecx, 668265263
    add eax, ecx
    imul edx, edx, 1442695041
    add eax, edx
    add eax, 0x9E3779B9
    mov ecx, eax
    shr ecx, 13
    xor eax, ecx
    imul eax, eax, 1274126177
    mov ecx, eax
    shr ecx, 16
    xor eax, ecx
    and eax, 255
    imul eax, eax, 257
    ret

; cloud_oct: EAX=u, ECX=v (0..63) toroidal bilinear value noise
; uses [cm_shift] (cell log2), [cm_mask], [cm_seed]. -> EAX 0..65535
cloud_oct:
    mov [co_u], eax
    mov [co_v], ecx
    ; ix / fx
    mov ecx, [cm_shift]
    mov eax, [co_u]
    shr eax, cl
    mov [co_ix], eax
    mov edx, [co_u]
    and edx, [cm_mask]
    mov ecx, 16
    sub ecx, [cm_shift]
    shl edx, cl
    mov [co_fx], edx
    ; iy / fy
    mov ecx, [cm_shift]
    mov eax, [co_v]
    shr eax, cl
    mov [co_iy], eax
    mov edx, [co_v]
    and edx, [cm_mask]
    mov ecx, 16
    sub ecx, [cm_shift]
    shl edx, cl
    mov [co_fy], edx
    ; lattice wrap mask = period - 1
    mov eax, CLOUD_MAP_N
    mov ecx, [cm_shift]
    shr eax, cl
    dec eax
    mov [co_pm], eax
    ; h00
    mov eax, [co_ix]
    mov ecx, [co_iy]
    mov edx, [cm_seed]
    call cloud_hash
    mov [co_h00], eax
    ; h10
    mov eax, [co_ix]
    inc eax
    and eax, [co_pm]
    mov ecx, [co_iy]
    mov edx, [cm_seed]
    call cloud_hash
    mov [co_h10], eax
    ; h01
    mov eax, [co_ix]
    mov ecx, [co_iy]
    inc ecx
    and ecx, [co_pm]
    mov edx, [cm_seed]
    call cloud_hash
    mov [co_h01], eax
    ; h11
    mov eax, [co_ix]
    inc eax
    and eax, [co_pm]
    mov ecx, [co_iy]
    inc ecx
    and ecx, [co_pm]
    mov edx, [cm_seed]
    call cloud_hash
    mov [co_h11], eax
    ; top = h00 + ((h10 - h00) * fx >> 16)
    mov eax, [co_h10]
    sub eax, [co_h00]
    imul dword [co_fx]
    shrd eax, edx, 16
    add eax, [co_h00]
    mov [co_top], eax
    ; bot = h01 + ((h11 - h01) * fx >> 16)
    mov eax, [co_h11]
    sub eax, [co_h01]
    imul dword [co_fx]
    shrd eax, edx, 16
    add eax, [co_h01]
    ; n = top + ((bot - top) * fy >> 16)
    sub eax, [co_top]
    imul dword [co_fy]
    shrd eax, edx, 16
    add eax, [co_top]
    ret

build_cloud_map:
    pushad
    xor ebp, ebp                    ; v
.cv:
    xor esi, esi                    ; u
.cu:
    ; octave 1: lattice 16x16 (cell 4 texels)
    mov dword [cm_shift], 2
    mov dword [cm_mask], 3
    mov dword [cm_seed], 1
    mov eax, esi
    mov ecx, ebp
    call cloud_oct
    imul edi, eax, 35
    ; octave 2: lattice 32x32 (cell 2 texels)
    mov dword [cm_shift], 1
    mov dword [cm_mask], 1
    mov dword [cm_seed], 8
    mov eax, esi
    mov ecx, ebp
    call cloud_oct
    imul eax, eax, 19
    add edi, eax
    ; octave 3: lattice 64x64 (per-texel detail)
    mov dword [cm_shift], 0
    mov dword [cm_mask], 0
    mov dword [cm_seed], 14
    mov eax, esi
    mov ecx, ebp
    call cloud_oct
    imul eax, eax, 10
    add edi, eax
    shr edi, 6                      ; n 0..65535 (weights 35/19/10 / 64)
    ; alpha = clamp((n - 37028) * 63 / 2294, 0, 63): crisp MC-style puffs
    sub edi, 37028
    jle .a0
    imul eax, edi, 63
    xor edx, edx
    mov ecx, 2294
    div ecx
    cmp eax, 63
    jle .aok
    mov eax, 63
    jmp .aok
.a0:
    xor eax, eax
.aok:
    mov ecx, ebp
    shl ecx, 6
    add ecx, esi
    mov [cloud_map + ecx], al
    inc esi
    cmp esi, CLOUD_MAP_N
    jl .cu
    inc ebp
    cmp ebp, CLOUD_MAP_N
    jl .cv
    popad
    ret

; ---------------- clear_sky: gradient + cloud layer ----------------
; EDI = row pointer (advances contiguously across all rows).
clear_sky:
    pushad
    mov edi, [lfb_base]
    cmp byte [underwater], 0
    je .sky
    mov eax, COL_UNDERWATER
    mov ecx, RENDER_W * RENDER_H
    rep stosd
    popad
    ret
.sky:
    ; eye position (same as render_pass: player + 1.62 eye height)
    mov eax, [player_x]
    mov [cs_eye_x], eax
    mov eax, [player_z]
    mov [cs_eye_z], eax
    mov eax, [player_y]
    add eax, 0x19EB8
    mov [cs_eye_y], eax
    ; altitude above cloud plane
    mov eax, CLOUD_Y
    sub eax, [cs_eye_y]
    mov [cs_alt], eax
    ; minimum ray_y for clouds: alt / CLOUD_DMAX (limits lambda/distance)
    mov dword [cs_ymin], 0x7FFFFFFF
    test eax, eax
    jle .no_cloud
    mov ecx, CLOUD_DMAX
    xor edx, edx
    div ecx
    test eax, eax
    jnz .ymin_ok
    inc eax
.ymin_ok:
    mov [cs_ymin], eax
.no_cloud:
    mov dword [cs_y], 0
.row:
    ; t16 = ((192 - (y + 0.5)) / 256) in 16.16 = (383 - 2*y) << 7
    mov ebx, [cs_y]
    mov eax, 383
    sub eax, ebx
    sub eax, ebx
    shl eax, 7
    mov [cs_t16], eax
    ; ray_y = cam_fy + (t16 * cam_uy) >> 16
    imul dword [cam_uy]
    shrd eax, edx, 16
    add eax, [cam_fy]
    mov [cs_rayy], eax
    ; gradient colour from pitch-correct LUT
    mov ecx, eax
    sar ecx, 8
    add ecx, 512
    test ecx, ecx
    jns .gi0
    xor ecx, ecx
.gi0:
    cmp ecx, 1023
    jle .gi1
    mov ecx, 1023
.gi1:
    mov eax, [sky_lut + ecx*4]
    mov [cs_col], eax
    ; clouds only in rows whose ray reaches the cloud plane in range
    mov edx, [cs_rayy]
    cmp edx, [cs_ymin]
    jl .plain_row
    ; lambda16 = (alt << 16) / ray_y  (64-bit numerator: alt_i : alt_f<<16)
    mov eax, [cs_alt]
    and eax, 0FFFFh
    shl eax, 16
    mov edx, [cs_alt]
    shr edx, 16
    idiv dword [cs_rayy]
    test eax, eax
    jle .plain_row
    mov [cs_lam], eax
    ; distance fade
    mov ecx, eax
    shr ecx, 16                     ; dist in blocks (approx)
    mov eax, CLOUD_DMAX
    sub eax, ecx
    jle .plain_row
    imul eax, eax, 51
    shr eax, 6                      ; 0..63 over 80 blocks
    cmp eax, 64
    jle .fade_ok
    mov eax, 64
.fade_ok:
    mov [cs_fade], eax
    test eax, eax
    jz .plain_row
    ; ---- per-row blend LUT: cloud alpha 0..63 -> colour ----
    mov eax, [cs_col]
    mov edx, eax
    shr edx, 16
    and edx, 255
    mov [cs_sr], edx
    mov edx, eax
    shr edx, 8
    and edx, 255
    mov [cs_sg], edx
    mov edx, eax
    and edx, 255
    mov [cs_sb], edx
    xor ebx, ebx
.lut:
    mov eax, ebx
    imul eax, [cs_fade]
    shr eax, 6
    mov [cs_a], eax
    mov edx, SKY_CLOUD_R
    sub edx, [cs_sr]
    imul edx, eax
    sar edx, 6
    add edx, [cs_sr]
    shl edx, 16
    mov [cs_tmp], edx
    mov edx, SKY_CLOUD_G
    sub edx, [cs_sg]
    imul edx, eax
    sar edx, 6
    add edx, [cs_sg]
    shl edx, 8
    or [cs_tmp], edx
    mov edx, SKY_CLOUD_B
    sub edx, [cs_sb]
    imul edx, eax
    sar edx, 6
    add edx, [cs_sb]
    or [cs_tmp], edx
    mov edx, [cs_tmp]
    mov [cs_lut + ebx*4], edx
    inc ebx
    cmp ebx, 64
    jl .lut
    ; ---- ray direction at x = 0 (s16 = -65408) ----
    ; rx0 = cam_fx + ((t16*cam_ux)>>16) + ((-65408)*cam_rx >> 16)
    mov eax, [cs_t16]
    imul dword [cam_ux]
    shrd eax, edx, 16
    add eax, [cam_fx]
    mov ebx, eax
    mov eax, -65408
    imul dword [cam_rx]
    shrd eax, edx, 16
    add eax, ebx
    mov [cs_rx0], eax
    ; rz0 = cam_fz + ((t16*cam_uz)>>16) + ((-65408)*cam_rz >> 16)
    mov eax, [cs_t16]
    imul dword [cam_uz]
    shrd eax, edx, 16
    add eax, [cam_fz]
    mov ebx, eax
    mov eax, -65408
    imul dword [cam_rz]
    shrd eax, edx, 16
    add eax, ebx
    mov [cs_rz0], eax
    ; u0 (cell units 16.16) = ((eye_x + (lam*rx0>>16)) >> 3) + cloud_u
    mov eax, [cs_lam]
    imul dword [cs_rx0]
    shrd eax, edx, 16
    add eax, [cs_eye_x]
    sar eax, 3
    add eax, [cloud_u]
    mov [cs_u], eax
    ; du = (lam * cam_rx) >> 27
    mov eax, [cs_lam]
    imul dword [cam_rx]
    shrd eax, edx, 27
    mov [cs_du], eax
    ; v0
    mov eax, [cs_lam]
    imul dword [cs_rz0]
    shrd eax, edx, 16
    add eax, [cs_eye_z]
    sar eax, 3
    add eax, [cloud_v]
    mov [cs_v], eax
    ; dv = (lam * cam_rz) >> 27
    mov eax, [cs_lam]
    imul dword [cam_rz]
    shrd eax, edx, 27
    mov [cs_dv], eax
    ; ---- per-pixel cloud row ----
    mov esi, [cs_u]
    mov ebp, [cs_v]
    mov ecx, RENDER_W
.px:
    mov eax, esi
    shr eax, 16
    and eax, CLOUD_MAP_N - 1
    shl eax, 6
    mov edx, ebp
    shr edx, 16
    and edx, CLOUD_MAP_N - 1
    or eax, edx
    movzx eax, byte [cloud_map + eax]
    mov eax, [cs_lut + eax*4]
    stosd
    add esi, [cs_du]
    add ebp, [cs_dv]
    dec ecx
    jnz .px
    jmp .row_next
.plain_row:
    mov eax, [cs_col]
    mov ecx, RENDER_W
    rep stosd
.row_next:
    inc dword [cs_y]
    cmp dword [cs_y], RENDER_H
    jl .row
    popad
    ret
