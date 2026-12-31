; =====================================================================
;  MINECRAFT 3D ASM - precomputed sky image (3-stop gradient + clouds)
;  build_sky_img fills sky_img (RENDER_W x RENDER_H) once at boot.
;  clear_sky then blits the whole image with a single rep movsd.
; =====================================================================

SKY_TOP      equ 0x002C62C8          ; zenith deep blue
SKY_MID      equ 0x005C98E6          ; mid sky azure
SKY_HOR      equ 0x00B6DCF8          ; pale horizon
SKY_SPLIT    equ 36045               ; 0.55 * 65536 (MID stop position)
SKY_CLOUD_R  equ 242
SKY_CLOUD_G  equ 248
SKY_CLOUD_B  equ 255

; hash: EAX=gx, EBX=gy -> EAX = 0..65535. Clobbers ECX, EDX.
sky_hash:
    imul eax, eax, 374761393
    imul ebx, ebx, 668265263
    add eax, ebx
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

; bilinear value noise: EAX=gx, ECX=gy, [sk_fx],[sk_fy] frac 0..65535
; -> EAX = 0..65535. Clobbers EBX,ECX,EDX,EAX.
sky_lattice:
    mov [sk_gx], eax
    mov [sk_gy], ecx
    mov ebx, ecx
    call sky_hash
    mov [sk_h00], eax
    mov eax, [sk_gx]
    inc eax
    mov ebx, [sk_gy]
    call sky_hash
    mov [sk_h10], eax
    mov eax, [sk_gx]
    mov ebx, [sk_gy]
    inc ebx
    call sky_hash
    mov [sk_h01], eax
    mov eax, [sk_gx]
    inc eax
    mov ebx, [sk_gy]
    inc ebx
    call sky_hash
    mov [sk_h11], eax
    ; top = h00 + ((h10-h00)*fx >> 16)
    mov eax, [sk_h10]
    sub eax, [sk_h00]
    imul dword [sk_fx]
    shrd eax, edx, 16
    add eax, [sk_h00]
    mov [sk_topn], eax
    ; bot = h01 + ((h11-h01)*fx >> 16)
    mov eax, [sk_h11]
    sub eax, [sk_h01]
    imul dword [sk_fx]
    shrd eax, edx, 16
    add eax, [sk_h01]
    ; n = top + ((bot-top)*fy >> 16)
    sub eax, [sk_topn]
    imul dword [sk_fy]
    shrd eax, edx, 16
    add eax, [sk_topn]
    ret

build_sky_img:
    pushad
    mov dword [sk_y], 0
.row:
    ; ---- 3-stop vertical gradient ----
    mov eax, [sk_y]
    imul eax, eax, 65536
    mov ecx, 224
    xor edx, edx
    div ecx
    cmp eax, 65536
    jle .t_ok
    mov eax, 65536
.t_ok:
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
    mov ecx, SKY_HOR
    jmp .blendrow
.seg1:
    imul eax, eax, 65536
    mov ecx, SKY_SPLIT
    xor edx, edx
    div ecx
    mov [sk_f], eax
    mov eax, SKY_TOP
    mov ecx, SKY_MID
.blendrow:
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
    mov [sk_rowcol], eax
    ; ---- cloud band envelope 0..256 ----
    mov eax, [sk_y]
    cmp eax, 16
    jl .env0
    cmp eax, 48
    jl .env_in
    cmp eax, 151
    jl .env_full
    cmp eax, 215
    jge .env0
    mov ecx, 215
    sub ecx, eax
    shl ecx, 2
    mov [sk_env], ecx
    jmp .env_done
.env_in:
    sub eax, 16
    shl eax, 3
    mov [sk_env], eax
    jmp .env_done
.env_full:
    mov dword [sk_env], 256
    jmp .env_done
.env0:
    mov dword [sk_env], 0
.env_done:
    mov eax, [sk_y]
    imul eax, eax, RENDER_W
    shl eax, 2
    add eax, sky_img
    mov [sk_dst], eax
    cmp dword [sk_env], 0
    je .fill_plain
    ; ---- per-pixel clouds ----
    mov dword [sk_px], 0
.px:
    ; octave 1: lattice 32 x 16
    mov eax, [sk_px]
    mov ebx, eax
    shr eax, 5
    and ebx, 31
    shl ebx, 11
    mov [sk_fx], ebx
    mov ecx, [sk_y]
    mov edx, ecx
    shr ecx, 4
    and edx, 15
    shl edx, 12
    mov [sk_fy], edx
    call sky_lattice
    mov [sk_n1], eax
    ; octave 2: lattice 16 x 8, offset grid
    mov eax, [sk_px]
    mov ebx, eax
    shr eax, 4
    add eax, 53
    and ebx, 15
    shl ebx, 12
    mov [sk_fx], ebx
    mov ecx, [sk_y]
    mov edx, ecx
    shr ecx, 3
    add ecx, 29
    and edx, 7
    shl edx, 13
    mov [sk_fy], edx
    call sky_lattice
    mov ecx, [sk_n1]
    imul ecx, ecx, 3
    add ecx, eax
    shr ecx, 2
    cmp ecx, 36000
    jle .no_cloud
    sub ecx, 36000
    shr ecx, 7
    cmp ecx, 132
    jbe .a_ok
    mov ecx, 132
.a_ok:
    imul ecx, [sk_env]
    shr ecx, 8
    ; blend base row colour toward cloud white
    mov eax, SKY_CLOUD_R
    sub eax, [sk_r]
    imul eax, ecx
    sar eax, 8
    add eax, [sk_r]
    shl eax, 16
    mov [sk_pc], eax
    mov eax, SKY_CLOUD_G
    sub eax, [sk_g]
    imul eax, ecx
    sar eax, 8
    add eax, [sk_g]
    shl eax, 8
    or [sk_pc], eax
    mov eax, SKY_CLOUD_B
    sub eax, [sk_b]
    imul eax, ecx
    sar eax, 8
    add eax, [sk_b]
    or [sk_pc], eax
    mov eax, [sk_pc]
    jmp .store
.no_cloud:
    mov eax, [sk_rowcol]
.store:
    mov edi, [sk_dst]
    mov [edi], eax
    add dword [sk_dst], 4
    inc dword [sk_px]
    cmp dword [sk_px], RENDER_W
    jl .px
    jmp .row_next
.fill_plain:
    mov edi, [sk_dst]
    mov eax, [sk_rowcol]
    mov ecx, RENDER_W
    rep stosd
.row_next:
    inc dword [sk_y]
    cmp dword [sk_y], RENDER_H
    jl .row
    popad
    ret
