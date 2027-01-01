; =====================================================================
;  MINECRAFT 3D - PURE x86 NASM ASSEMBLY EDITION
;  Flat 32-bit kernel loaded at 0x10000 by boot.asm (protected mode)
;
;  Features: procedural 128x128x48 voxel world, textured software
;  rasterizer at 1024x768x32, z-buffer, fog, sky, sun, water,
;  walk/sprint/jump/swim/fly, block break/place, hotbar HUD, menu.
; =====================================================================
[BITS 32]
[ORG 0x10000]

section .text
%include "defs.inc"
    jmp _start

%include "hw.inc"
%include "gfx.inc"
%include "textures.inc"
%include "sky.inc"
%include "world.inc"
%include "village.inc"
%include "player.inc"
%include "water.inc"
%include "render.inc"
%include "particles.inc"
%include "items.inc"
%include "mobs.inc"
%include "hud.inc"
%include "inventory.inc"

; =====================================================================
;  entry point
; =====================================================================
_start:
    cli
    cld
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x8000

    ; enable SSE2 for the 2x upscaler: CR0.EM=0, CR0.MP=1, CR4.OSFXSR|OSXMMEXCPT
    mov eax, cr0
    and eax, ~(1 << 2)
    or eax, (1 << 1)
    mov cr0, eax
    mov eax, cr4
    or eax, (1 << 9) | (1 << 10)
    mov cr4, eax

    mov esi, msg_boot
    call debug_print

    call init_video
    call init_idt
    call init_pic
    call init_pit
    call init_mouse
    mov esi, msg_video
    call debug_print

    call gen_sin_tab
    call build_base_pal
    call build_sky_lut
    call build_cloud_map
    call build_atlas
    mov eax, COL_FOG_DAY
    call build_fog_pal
    mov esi, msg_tex
    call debug_print

    call reset_inventory
    mov dword [hotbar_sel], 0
    mov dword [menu_sel], 0
    mov dword [state], STATE_PLAY
    mov dword [fps], 0
    mov dword [frame_cnt], 0

    call new_world
    call update_camera
    mov esi, msg_ready
    call debug_print
    mov eax, [ticks]
    mov [last_ticks], eax
    mov [fps_mark], eax
    sti

; =====================================================================
;  main loop
; =====================================================================
main_loop:
    ; ---- F5 photo mode: freeze the last complete frame ----
    cmp byte [freeze], 0
    je .chk_freeze
    cmp byte [keys_press + 0x3F], 0
    je main_idle
    mov byte [keys_press + 0x3F], 0
    mov byte [freeze], 0
    jmp main_loop
.chk_freeze:
    cmp byte [keys_press + 0x3F], 0
    je .not_frozen
    mov byte [keys_press + 0x3F], 0
    mov byte [freeze], 1
    jmp main_idle
.not_frozen:
    mov eax, [ticks]
    mov ebx, [last_ticks]
    sub eax, ebx
    cmp eax, 2                     ; cap at ~50 fps (2 ticks): smooth, low CPU, no busy flipping
    jl main_idle
    mov ecx, eax
    cmp ecx, 10
    jle .cap_ok
    mov ecx, 10
.cap_ok:
    mov [elapsed], ecx
    mov eax, [ticks]
    mov [last_ticks], eax
    imul ecx, ecx, 10
    mov [frame_dt], ecx

    cmp dword [state], STATE_MENU
    je .menu
    cmp dword [state], STATE_INV
    je .inv

    ; ---- ESC opens menu ----
    cmp byte [keys_press + 0x01], 0
    je .no_esc
    mov byte [keys_press + 0x01], 0
    mov dword [state], STATE_MENU
    mov dword [menu_sel], 0
    mov dword [menu_shown], 0
    ; drop stale key edges from gameplay so they cannot skip menu items
    mov edi, keys_press
    xor eax, eax
    mov ecx, 64
    rep stosd
    jmp main_loop
.no_esc:
    ; ---- E opens inventory ----
    cmp byte [keys_press + 0x12], 0
    je .no_inv
    mov byte [keys_press + 0x12], 0
    call open_inventory
    jmp main_loop
.no_inv:

    call handle_input
    call update_camera

    mov ecx, [elapsed]
    cmp ecx, 10
    jle .ph_ok
    mov ecx, 10
.ph_ok:
    mov [ph_cnt], ecx
.ph_loop:
    call physics_tick
    call update_mobs
    call particles_tick
    call water_tick
    dec dword [ph_cnt]
    jnz .ph_loop

    ; ---- underwater flag (eye inside water) ----
    mov eax, [player_x]
    sar eax, 16
    mov ebx, [player_y]
    add ebx, 0x19EB8
    sar ebx, 16
    mov ecx, [player_z]
    sar ecx, 16
    call get_block
    xor edx, edx
    cmp al, BLK_WATER
    je .uw_yes
    cmp al, BLK_WFLOW
    jb .uw_ok
.uw_yes:
    mov edx, 1
.uw_ok:
    mov [underwater], dl
    cmp dl, [fog_state]
    je .no_fog_change
    mov [fog_state], dl
    test dl, dl
    jz .fog_day
    mov eax, COL_UNDERWATER
    jmp .fog_build
.fog_day:
    mov eax, COL_FOG_DAY
.fog_build:
    call build_fog_pal
.no_fog_change:

    call render_frame
    call fb_flip

    inc dword [frame_cnt]
    mov eax, [ticks]
    sub eax, [fps_mark]
    cmp eax, 100
    jl main_loop
    mov eax, [frame_cnt]
    mov [fps], eax
    mov dword [frame_cnt], 0
    mov eax, [ticks]
    mov [fps_mark], eax
    jmp main_loop

; ---------------- pause menu branch ----------------
.menu:
    ; ---- ESC closes ----
    cmp byte [keys_press + 0x01], 0
    je .menu_up
    mov byte [keys_press + 0x01], 0
    jmp .menu_resume
.menu_up:
    ; Up: arrow-up (ext 0x48) or W (0x11)
    cmp byte [keys_ext_press + 0x48], 0
    jne .menu_do_up
    cmp byte [keys_press + 0x11], 0
    je .menu_down
.menu_do_up:
    mov byte [keys_ext_press + 0x48], 0
    mov byte [keys_press + 0x11], 0
    cmp dword [menu_sel], 0
    je .menu_wrap_up
    dec dword [menu_sel]
    jmp .menu_changed
.menu_wrap_up:
    mov dword [menu_sel], 2
    jmp .menu_changed
.menu_down:
    ; Down: arrow-down (ext 0x50) or S (0x1F)
    cmp byte [keys_ext_press + 0x50], 0
    jne .menu_do_down
    cmp byte [keys_press + 0x1F], 0
    je .menu_enter
.menu_do_down:
    mov byte [keys_ext_press + 0x50], 0
    mov byte [keys_press + 0x1F], 0
    inc dword [menu_sel]
    cmp dword [menu_sel], 3
    jl .menu_changed
    mov dword [menu_sel], 0
    jmp .menu_changed
.menu_enter:
    ; Enter (0x1C) or Space (0x39)
    cmp byte [keys_press + 0x1C], 0
    jne .menu_do_enter
    cmp byte [keys_press + 0x39], 0
    je .menu_draw
.menu_do_enter:
    mov byte [keys_press + 0x1C], 0
    mov byte [keys_press + 0x39], 0
    mov eax, [menu_sel]
    cmp eax, 0
    je .menu_resume
    cmp eax, 1
    je .menu_new
    call qemu_exit
.menu_resume:
    mov dword [state], STATE_PLAY
    ; drop edges so a held key does not act in the world right after resume
    mov edi, keys_press
    xor eax, eax
    mov ecx, 64
    rep stosd
    call update_camera
    jmp main_loop
.menu_new:
    call new_world
    mov dword [state], STATE_PLAY
    jmp main_loop
.menu_changed:
    mov dword [menu_shown], 0
.menu_draw:
    ; redraw only when something changed; flip shows a complete frame
    cmp dword [menu_shown], 0
    jne main_loop
    call draw_menu
    call fb_flip
    mov dword [menu_shown], 1
    jmp main_loop

; ---------------- inventory branch ----------------
.inv:
    ; close on E or ESC
    cmp byte [keys_press + 0x12], 0
    jne .inv_close
    cmp byte [keys_press + 0x01], 0
    je .inv_work
.inv_close:
    mov byte [keys_press + 0x12], 0
    mov byte [keys_press + 0x01], 0
    call close_inventory
    jmp main_loop
.inv_work:
    call handle_inv_input
    cmp dword [inv_dirty], 0
    je main_loop
    call draw_inventory
    call fb_flip
    mov dword [inv_dirty], 0
    jmp main_loop

main_idle:
    hlt
    jmp main_loop

; =====================================================================
;  new world: generate terrain, faces, spawn, reset player
; =====================================================================
new_world:
    pushad
    call generate_world
    call build_faces
    call water_init
    call part_clear
    call find_spawn
    call reset_inventory
    call spawn_mobs
    mov dword [player_vy], 0
    mov dword [player_yaw], 0
    mov dword [player_pitch], 0
    mov byte [fly_mode], 0
    mov byte [on_ground], 0
    mov byte [in_water], 0
    mov byte [underwater], 0
    mov byte [fog_state], 0
    ; clear keys / presses
    mov edi, keys
    xor eax, eax
    mov ecx, 512 / 4
    rep stosd
    mov dword [mouse_dx], 0
    mov dword [mouse_dy], 0
    mov dword [mouse_wheel], 0
    mov byte [mouse_lpress], 0
    mov byte [mouse_rpress], 0
    mov dword [player_hp], PLAYER_HP_MAX
    mov dword [player_hurt], 0
    mov dword [player_iframe], 0
    mov eax, COL_FOG_DAY
    call build_fog_pal
    call update_camera
    mov esi, msg_world
    call debug_print
    popad
    ret

; =====================================================================
;  initialized data (kept in .text so the flat image is contiguous and
;  listing addresses are file offsets + 0x10000)
; =====================================================================
%include "data.inc"
%include "font8x16.inc"

; =====================================================================
;  bss at fixed absolute address 0x100000 (zeroed RAM, not in file)
; =====================================================================
absolute 0x100000

; ---- hardware ----
ticks:          resd 1
e0_flag:        resb 1
ps2_conf:       resb 1
                resb 2
idt_table:      resb 2048
idtp:           resb 6
mouse_state:    resb 1
                resb 3
mouse_pkt:      resb 4
mouse_len:      resd 1
mouse_id:       resd 1
mouse_wheel:    resd 1
mouse_dx:       resd 1
mouse_dy:       resd 1
mouse_lbtn:     resb 1
mouse_rbtn:     resb 1
mouse_lpress:   resb 1
mouse_rpress:   resb 1
lfb_base:       resd 1
lfb0:           resd 1
fb_page:        resd 1
fb_pages:       resd 1
fb_bpp:         resd 1
keys:           resb 128
keys_ext:       resb 128
keys_press:     resb 128
keys_ext_press: resb 128

; ---- 2D gfx ----
sin_a:          resd 1
sin_tab:        resd 1024
t_str:          resd 1
t_x:            resd 1
t_y:            resd 1
t_scale:        resd 1
t_color:        resd 1
t_shadow:       resd 1
dcs_glyph:      resd 1
gb_glyph:       resd 1
gb_x:           resd 1
gb_y:           resd 1
gb_color:       resd 1
gb_scale:       resd 1
gb_bits:        resd 1
gb_rowptr:      resd 1
num_buf:        resb 16
dti_tex:        resd 1
dti_x:          resd 1
dti_y:          resd 1
dti_scale:      resd 1
dti_pal:        resd 1
dti_color:      resd 1

; ---- textures / palettes ----
bp_r:           resd 1
bp_g:           resd 1
bp_b:           resd 1
fp_fog:         resd 1
fp_fr:          resd 1
fp_fg:          resd 1
fp_fb:          resd 1
fp_bs:          resd 1
fp_w:           resd 1
fp_out:         resd 1
tp_px:          resd 1
tp_rng:         resd 1
tp_tile:        resd 1
cur_fog:        resd 1
base_pal:       resd 256
fog_pal:        resd 6*8*256
lut_pal:        resd 6*8*NTILES*256      ; 48 pal rows x 96 tiles (fine + mip1 + mip2) x 256 colors (4608 KB)
tex_atlas:      resb NTILES * 256        ; 24 KB

; ---- world ----
seed:           resd 1
gen_counter:    resd 1
gw_rng:         resd 1
gw_z:           resd 1
gw_x:           resd 1
gw_h:           resd 1
gw_n2:          resd 1
gw_n3:          resd 1
gw_base:        resd 1
gw_ty:          resd 1
gw_trunk:       resd 1
gw_top:         resd 1
gw_ly:          resd 1
gw_dz:          resd 1
gw_dx:          resd 1
nz_x:           resd 1
nz_z:           resd 1
nz_ix:          resd 1
nz_iz:          resd 1
nz_fx:          resd 1
nz_fz:          resd 1
nz_v00:         resd 1
nz_v10:         resd 1
nz_v01:         resd 1
nz_v11:         resd 1
nz_v0:          resd 1
bf_blk:         resd 1
bf_y:           resd 1
bf_dir:         resd 1
sp_r:           resd 1
sp_z:           resd 1
sp_z0:          resd 1
sp_z1:          resd 1
sp_x:           resd 1
sp_x0:          resd 1
sp_x1:          resd 1
sp_tx:          resd 1
sp_dx:          resd 1
sp_dz:          resd 1
sp_colx:        resd 1
sp_colz:        resd 1
gw_cz:          resd 1
gw_cx:          resd 1
gw_cyc:         resd 1
gw_ci:          resd 1
gw_zb:          resd 1
gw_xb:          resd 1
gw_yb:          resd 1
gw_zc:          resd 1
gw_xc:          resd 1
gw_fend:        resd 1
gw_hgt:         resd 1
gw_hgb:         resd 1
gw_yc:          resd 1
gw_whs:         resd 1
gw_hw:          resd 1
gw_he:          resd 1
gw_hno:         resd 1
gw_hso:         resd 1
gw_cnw:         resd 1
gw_csw:         resd 1
gw_cse:         resd 1
gw_cne:         resd 1
gw_dnw:         resd 1
gw_dsw:         resd 1
gw_dse:         resd 1
gw_dne:         resd 1
wh_tmpa:        resd 1
wh_tmpb:        resd 1
wh_sum:         resd 1
wh_w:           resd 1
wh_ddx:         resd 1
wh_ddz:         resd 1
mdb_x:          resd 1
mdb_y:          resd 1
mdb_z:          resd 1
rd_left:        resd 1
rd_i:           resd 1
rd_scan:        resd 1
rd_seen:        resd 1
; ---- caves / village (round 5) ----
cv_xc:          resd 1
cv_zc:          resd 1
sm_tab:         resb 16
gc_ytop:        resd 1
gc_ix:          resd 1
gc_iy:          resd 1
gc_iz:          resd 1
gc_wx:          resd 1
gc_wz:          resd 1
gc_xa:          resd 1
gc_xb:          resd 1
gc_xc:          resd 1
gc_xd:          resd 1
gc_y:           resd 1
gc_x:           resd 1
vs_i:           resd 1
vil_x0:         resd 1
vil_x1:         resd 1
vil_z0:         resd 1
vil_z1:         resd 1
vil_cx:         resd 1
vil_cz:         resd 1
vil_h:          resd 1
vil_tx:         resd 1
vil_tz:         resd 1
vil_i:          resd 1
vil_w:          resd 1
vil_hi:         resd 1
vil_hx:         resd 1
vil_hz:         resd 1
vil_door:       resd 1
vil_lx:         resd 1
vil_lz:         resd 1
vil_wy:         resd 1
alignb 16
cave_lat:       resb 32 * 9 * 32
; ---- flowing water ----
wk_x:           resd 1
wk_y:           resd 1
wk_z:           resd 1
wtr_left:       resd 1
wtr_idx:        resd 1
wtr_x:          resd 1
wtr_y:          resd 1
wtr_z:          resd 1
wtr_lvl:        resd 1
wtr_nid:        resd 1
wq_head:        resd 1
wq_tail:        resd 1
wq_cnt:         resd 1
alignb 16
wq_buf:         resd WQ_SIZE
alignb 16
chunk_start:    resd NCHUNKS
chunk_cnt:      resd NCHUNKS
chunk_wx:       resd NCHUNKS
chunk_wy:       resd NCHUNKS
chunk_wz:       resd NCHUNKS
dirty_chk:      resb NCHUNKS
alignb 16
world:          resb WORLD_SIZE
alignb 16
face_count:     resd 1
alignb 16
face_buf:       resb MAX_FACES * FACE_SIZE
alignb 16
wcor_buf:       resb MAX_FACES * 4      ; per-face water corner lowering deltas (1/128 block)

; ---- player / input ----
cam_sy:         resd 1
cam_cy:         resd 1
cam_sp:         resd 1
cam_cp:         resd 1
cam_rx:         resd 1
cam_ry:         resd 1
cam_rz:         resd 1
cam_ux:         resd 1
cam_uy:         resd 1
cam_uz:         resd 1
cam_fx:         resd 1
cam_fy:         resd 1
cam_fz:         resd 1
player_yaw:     resd 1
player_pitch:   resd 1
player_x:       resd 1
player_y:       resd 1
player_z:       resd 1
player_vy:      resd 1
player_hp:      resd 1
player_hurt:    resd 1
player_iframe:  resd 1
pl_vx:          resd 1
pl_vz:          resd 1
pl_nx:          resd 1
pl_nz:          resd 1
pl_ny:          resd 1
pl_speed:       resd 1
in_f:           resd 1
in_r:           resd 1
col_x:          resd 1
col_y:          resd 1
col_z:          resd 1
col_x0:         resd 1
col_x1:         resd 1
col_y0:         resd 1
col_y1:         resd 1
col_z0:         resd 1
col_z1:         resd 1
fly_mode:       resb 1
freeze:         resb 1
on_ground:      resb 1
in_water:       resb 1
underwater:     resb 1
fog_state:      resb 1
                resb 3
hotbar_sel:     resd 1
inv:            resb INV_SIZE
hit_x:          resd 1
hit_y:          resd 1
hit_z:          resd 1
hit_dir:        resd 1
hit_blk:        resd 1
hit_t:          resd 1
pk_t:           resd 1
pk_ok:          resd 1
mob_hit_t:      resd 1
; ---- inventory UI state ----
cur_x:          resd 1
cur_y:          resd 1
inv_hold:       resd 1
inv_pal_scroll: resd 1
inv_dirty:      resd 1
hover_kind:     resd 1
hover_slot:     resd 1
hover_blk:      resd 1
hg_rows:        resd 1
hg_col:         resd 1
ds_x:           resd 1
ds_y:           resd 1
ds_blk:         resd 1
df_x:           resd 1
df_y:           resd 1
df_w:           resd 1
df_h:           resd 1
df_t:           resd 1
df_c:           resd 1
di_i:           resd 1
di_blk:         resd 1
; ---- particles ----
particles:      resb PART_N * PART_STRIDE
part_head:      resd 1
part_live:      resd 1
part_rng:       resd 1
pb_x:           resd 1
pb_y:           resd 1
pb_z:           resd 1
pb_blk:         resd 1
pb_r:           resd 1
pb_g:           resd 1
pb_b:           resd 1
pb_cx:          resd 1
pb_cy:          resd 1
pb_cz:          resd 1
pb_i:           resd 1
pb_cnt:         resd 1
pb_cols:        resd 1
pb_ptr:         resd 1
pb_col:         resd 1
pb_f:           resd 1
pt_i:           resd 1
pt_any:         resd 1
pt_ptr:         resd 1
pt_nx:          resd 1
pt_ny:          resd 1
pd_i:           resd 1
pd_ptr:         resd 1
pd_sx:          resd 1
pd_sy:          resd 1
pd_c:           resd 1
pd_x:           resd 1
pd_w:           resd 1
pd_h:           resd 1
pd_row:         resd 1
pd_dy:          resd 1

; ---- items ----
ui_id:          resd 1
ui_d:           resd 1
ui_d16:         resd 1
ui_tx:          resd 1
ui_tz:          resd 1
ui_cx:          resd 1
ui_cy:          resd 1
ui_cz:          resd 1
ui_dx:          resd 1
ui_dy:          resd 1
ui_dz:          resd 1
ui_bx:          resd 1
ui_by:          resd 1
ui_bz:          resd 1
ui_i:           resd 1
ui_mptr:        resd 1
dii_icon:       resd 1
dii_x:          resd 1
dii_y:          resd 1
dii_s:          resd 1
dii_x0:         resd 1
dii_y0:         resd 1
dii_x1:         resd 1
dii_y1:         resd 1
dii_tx:         resd 1
dii_ty:         resd 1
dii_cx0:        resd 1
dii_cx1:        resd 1
dii_row:        resd 1

; ---- dynamic sky / clouds ----
alignb 16
sky_lut:        resd 1024               ; pitch-correct gradient LUT
cloud_map:      resb CLOUD_MAP_N * CLOUD_MAP_N
cloud_u:        resd 1
cloud_v:        resd 1
cs_y:           resd 1
cs_t16:         resd 1
cs_rayy:        resd 1
cs_col:         resd 1
cs_alt:         resd 1
cs_ymin:        resd 1
cs_lam:         resd 1
cs_fade:        resd 1
cs_eye_x:       resd 1
cs_eye_y:       resd 1
cs_eye_z:       resd 1
cs_rx0:         resd 1
cs_rz0:         resd 1
cs_u:           resd 1
cs_v:           resd 1
cs_du:          resd 1
cs_dv:          resd 1
cs_sr:          resd 1
cs_sg:          resd 1
cs_sb:          resd 1
cs_a:           resd 1
cs_tmp:         resd 1
alignb 16
cs_lut:         resd 64                 ; per-row cloud alpha blend LUT
cm_shift:       resd 1
cm_mask:        resd 1
cm_seed:        resd 1
co_u:           resd 1
co_v:           resd 1
co_ix:          resd 1
co_iy:          resd 1
co_fx:          resd 1
co_fy:          resd 1
co_pm:          resd 1
co_h00:         resd 1
co_h10:         resd 1
co_h01:         resd 1
co_h11:         resd 1
co_top:         resd 1
sk_t:           resd 1
sk_f:           resd 1
sk_c0:          resd 1
sk_c1:          resd 1
sk_r:           resd 1
sk_g:           resd 1
sk_b:           resd 1

; ---- mobs ----
mobs:           resb MOB_N * MOB_STRIDE
mob_rng:        resd 1
mob_face_col:   resd 1
mc_col:         resd 1
mc_fogc:        resd 1
mc_sh:          resd 1
mc_fw:          resd 1
mc_hw:          resd 1
mc_out:         resd 1
mc_ch:          resd 1
rm_i:           resd 1
rm_mob:         resd 1
rm_bp:          resd 1
rm_bn:          resd 1
rm_x0:          resd 1
rm_x1:          resd 1
rm_y0:          resd 1
rm_y1:          resd 1
rm_z0:          resd 1
rm_z1:          resd 1
rm_col:         resd 1
rm_dir:         resd 1
rm_c:           resd 1
rm_fz:          resd 1
rm_sw:          resd 1
rm_swd:         resd 1
rm_swx:         resd 1
rm_swz:         resd 1
rm_ccx:         resd 1
rm_ccy:         resd 1
rm_ccz:         resd 1
rm_ax:          resd 3
rm_ay:          resd 3
rm_az:          resd 3
at2_x:          resd 1
at2_y:          resd 1
at2_z:          resd 1
um_i:           resd 1
um_ptr:         resd 1
um_vx:          resd 1
um_vz:          resd 1
um_nx:          resd 1
um_ny:          resd 1
um_dx:          resd 1
um_dz:          resd 1
um_d2:          resd 1
um_moved:       resd 1
mpr_ptr:        resd 1
mpr_try:        resd 1
mpr_x:          resd 1
mpr_z:          resd 1
mpr_y:          resd 1
mpr_hc:         resd 1
um_spd:         resd 1
rc_ox:          resd 1
rc_oy:          resd 1
rc_oz:          resd 1
rc_t:           resd 1
rc_px:          resd 1
rc_py:          resd 1
rc_pz:          resd 1
rc_step:        resd 1
rc_i:           resd 1
rc_ptr:         resd 1
rc_ret:         resd 1
atk_ptr:        resd 1
pk_x:           resd 1
pk_y:           resd 1
pk_z:           resd 1
pk_cx:          resd 1
pk_cy:          resd 1
pk_cz:          resd 1
pk_d:           resd 1
pk_step:        resd 1
pk_tmax:        resd 1
pk_tdel:        resd 1
pk_tmx:         resd 1
pk_tdx:         resd 1
pk_sx:          resd 1
pk_tmy:         resd 1
pk_tdy:         resd 1
pk_sy2:         resd 1
pk_tmz:         resd 1
pk_tdz:         resd 1
pk_sz:          resd 1
pk_face:        resd 1
pk_hi:          resd 1
pl_tx:          resd 1
pl_ty:          resd 1
pl_tz:          resd 1

; ---- renderer ----
rt_pass:        resd 1
rt_pal:         resd 1
rt_tex:         resd 1
rt_wtmp:        resd 1
rt_lfb_save:    resd 1
edge_tmp:       resd 4

r_eye_x:        resd 1
r_eye_y:        resd 1
r_eye_z:        resd 1
r_i:            resd 1
r_end:          resd 1
r_ci:           resd 1
r_count:        resd 1
r_wi:           resd 1
wlist_n:        resd 1
axis_full:      resd 9
axis_half:      resd 9
face_ctor_tab:  resd 6 * 9
fb_faceptr:     resd 1
fb_fidx:        resd 1
fb_dir:         resd 1
fb_v:           resd 3
fb_ccx:         resd 1
fb_ccy:         resd 1
fb_ccz:         resd 1
fb_thr:         resd 1
fb_c:           resd 1
fb_cptr:        resd 1
fb_cdst:        resd 1
clip_in:        resb 4 * NV_SIZE
clip_buf:       resb 6 * NV_SIZE
clip_tmp:       resd 5
clip_n:         resd 1
ci_prev:        resd 1
ci_cur:         resd 1
ci_t:           resd 1
proj_buf:       resb 6 * NV_SIZE
tri_buf:        resb 3 * NV_SIZE
tri_sorted:     resb 3 * NV_SIZE
edge_01:        resb E_SIZE
edge_02:        resb E_SIZE
edge_12:        resb E_SIZE
seg_ys:         resd 1
seg_ye:         resd 1
seg_e1:         resd 1
seg_e2:         resd 1
seg_y:          resd 1
seg_yc:         resd 1
s_rowbase:      resd 1
ei_x:           resd 1
ei_iz:          resd 1
ei_u:           resd 1
ei_v:           resd 1
e1x:            resd 1
e1iz:           resd 1
e1u:            resd 1
e1v:            resd 1
e2x:            resd 1
e2iz:           resd 1
e2u:            resd 1
e2v:            resd 1
lx:             resd 1
liz:            resd 1
lu:             resd 1
lv:             resd 1
rx:             resd 1
riz:            resd 1
ru:             resd 1
rv:             resd 1
sx0:            resd 1
sx1:            resd 1
dxc:            resd 1
tri_slopes:     resd 1
s_iz:           resd 1
s_u:            resd 1
s_v:            resd 1
c_iz:           resd 1
c_u:            resd 1
c_v:            resd 1
pix_cnt:        resd 1
sun_sx:         resd 1
sun_sy:         resd 1
sun_sz:         resd 1
sun_cx:         resd 1
sun_cy:         resd 1
sun_row:        resd 1
sun_col:        resd 1
sun_tr:         resd 1
tsc100:         resd 2
tsc200:         resd 2
water_off_u:    resd 1
water_off_v:    resd 1
hgt_dy:         resd 1
hgt_dz:         resd 1
hgb_dy:         resd 1
hgb_dz:         resd 1

; ---- hud ----
hl_pts:         resb 8 * 12
hl_idx:         resd 1
hl_pass:        resd 1
hl_tmp:         resd 1
hl_v:           resd 3
hl_eye:         resd 3
hl_cam:         resd 5
hl_proj:        resd 5
pp_sx:          resd 1
pp_sy:          resd 1
dl_x0:          resd 1
dl_y0:          resd 1
dl_x1:          resd 1
dl_y1:          resd 1
dl_color:       resd 1
dl_dx:          resd 1
dl_dy:          resd 1
dl_sx:          resd 1
dl_sy:          resd 1
dl_err:         resd 1
dl_e2:          resd 1
dl_x:           resd 1
dl_y:           resd 1
hb_i:           resd 1
hb_x:           resd 1
hh_i:           resd 1
hh_x:           resd 1
hh_y:           resd 1
hh_c:           resd 1
faces_vis:      resd 1
mn_i:           resd 1

; ---- held block viewmodel (parallelogram textured fill) ----
hp_ox:          resd 1
hp_oy:          resd 1
hp_ax:          resd 1
hp_ay:          resd 1
hp_bx:          resd 1
hp_by:          resd 1
hp_tex:         resd 1
hp_pal:         resd 1
hp_cux:         resd 1
hp_cuy:         resd 1
hp_cvx:         resd 1
hp_cvy:         resd 1
hp_cvu:         resd 1
hp_ymin:        resd 1
hp_ymax:        resd 1
hp_y:           resd 1
hp_xmin:        resd 1
hp_xmax:        resd 1
hp_i:           resd 1
hp_x0:          resd 1
hp_x1:          resd 1
hp_u:           resd 1
hp_v:           resd 1
hp_n:           resd 1
hp_pts:         resd 8
hp_blk:         resd 1
; ---- held viewmodel animation / extruded item sprite ----
hold_dx:        resd 1
hold_dy:        resd 1
hold_ang:       resd 1
hold_sin:       resd 1
hold_cos:       resd 1
hold_px:        resd 1
hold_py:        resd 1
hold_pivx:      resd 1
hold_pivy:      resd 1
hold_tx:        resd 1
hold_ty:        resd 1
swing_t:        resd 1
walk_phase:     resd 1
bob_amp:        resd 1
sp_icon:        resd 1
sp_ox:          resd 1
sp_oy:          resd 1
sp_ax:          resd 1
sp_ay:          resd 1
sp_bx:          resd 1
sp_by:          resd 1
sp_cux:         resd 1
sp_cuy:         resd 1
sp_cvx:         resd 1
sp_cvy:         resd 1
sp_pts:         resd 8
sp_ymin:        resd 1
sp_ymax:        resd 1
sp_y:           resd 1
sp_xmin:        resd 1
sp_xmax:        resd 1
sp_i:           resd 1
sp_lp:          resd 1
sp_cnt:         resd 1
sp_fac:         resd 1
sp_base:        resd 1
sp_stride:      resd 1
sp_w:           resd 1
sp_h:           resd 1
alignb 16
sp_grid:        resd 256                ; 16x16 color grid for current layer

; ---- game vars ----
last_ticks:     resd 1
fps:            resd 1
frame_cnt:      resd 1
fps_mark:       resd 1
tri_v0:         resd 1
tri_v1:         resd 1
tri_v2:         resd 1
clip_src:       resd 1
frame_dt:       resd 1
state:          resd 1
menu_sel:       resd 1
menu_shown:     resd 1
elapsed:        resd 1
ph_cnt:         resd 1

; ---- big buffers ----
alignb 16
zbuf:           resd RENDER_W * RENDER_H
alignb 16
fb_half:        resd RENDER_W * RENDER_H  ; 3D scene buffer (upscaled 2x to the display page)
alignb 16
wlist:          resd WLIST_MAX           ; water face indices gathered during solid pass
alignb 16
fb_shadow:      resd SCREEN_W * SCREEN_H ; 32bpp software frame buffer (24bpp VBE fallback)
