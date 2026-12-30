; =====================================================================
;  MINECRAFT 3D ASM - initialized data (section .data)
; =====================================================================

; ---- per-direction face corners: dx,dy,dz (0/1), du,dv (0/1), pad x3 ----
corner_tab:
    ; +X
    db 1,1,0, 0,0, 0,0,0
    db 1,1,1, 1,0, 0,0,0
    db 1,0,1, 1,1, 0,0,0
    db 1,0,0, 0,1, 0,0,0
    ; -X
    db 0,1,1, 0,0, 0,0,0
    db 0,1,0, 1,0, 0,0,0
    db 0,0,0, 1,1, 0,0,0
    db 0,0,1, 0,1, 0,0,0
    ; +Y (top)
    db 0,1,0, 0,0, 0,0,0
    db 0,1,1, 0,1, 0,0,0
    db 1,1,1, 1,1, 0,0,0
    db 1,1,0, 1,0, 0,0,0
    ; -Y (bottom)
    db 0,0,0, 0,0, 0,0,0
    db 1,0,0, 1,0, 0,0,0
    db 1,0,1, 1,1, 0,0,0
    db 0,0,1, 0,1, 0,0,0
    ; +Z
    db 0,1,1, 0,0, 0,0,0
    db 1,1,1, 1,0, 0,0,0
    db 1,0,1, 1,1, 0,0,0
    db 0,0,1, 0,1, 0,0,0
    ; -Z
    db 1,1,0, 0,0, 0,0,0
    db 0,1,0, 1,0, 0,0,0
    db 0,0,0, 1,1, 0,0,0
    db 1,0,0, 0,1, 0,0,0

; face center offset from block origin in 16.16: (block + 0.5 + n*0.5)
center_off:                 ; per dir: 3 dwords dx,dy,dz
    dd 65536, 32768, 32768  ; +X
    dd 0,     32768, 32768  ; -X
    dd 32768, 65536, 32768  ; +Y
    dd 32768, 0,     32768  ; -Y
    dd 32768, 32768, 65536  ; +Z
    dd 32768, 32768, 0      ; -Z

; face shading brightness per dir (16.16)
face_shade32:
    dd 0x0CCCC   ; +X
    dd 0x0B333   ; -X
    dd 0x10000   ; +Y
    dd 0x08A3D   ; -Y
    dd 0x0E148   ; +Z
    dd 0x09EB8   ; -Z

fog_w:
    dd 0, 6554, 13107, 20972, 29491, 38011, 47186, 56361

; block -> tile lookup (ids 0..14)
block_tile_top: db 0, 3, 2, 0, 7, 8, 5, 10, 11, 4, 9, 12, 13, 14, 15
block_tile_side: db 0, 3, 2, 1, 6, 8, 5, 10, 11, 4, 9, 12, 13, 14, 15
block_tile_bot: db 0, 3, 2, 2, 7, 8, 5, 10, 11, 4, 9, 12, 13, 14, 15

; material base RGB (16 materials)
mat_rgb:
    db 132,132,134   ; 0 stone
    db 134, 96, 67   ; 1 dirt
    db  96,168, 60   ; 2 grass
    db 112, 82, 48   ; 3 wood
    db  58,134, 44   ; 4 leaves
    db 222,208,150   ; 5 sand
    db  46,110,209   ; 6 water
    db 176,138, 86   ; 7 planks
    db 128,128,130   ; 8 cobble
    db  56, 56, 60   ; 9 bedrock
    db 236,242,248   ; 10 snow
    db 168, 74, 62   ; 11 brick
    db 240,200, 60   ; 12 gold
    db  80,222,214   ; 13 diamond
    db  60, 60, 70   ; 14 unused
    db 255,255,255   ; 15 white

; default hotbar (9 block ids)
hotbar_init: db BLK_GRASS, BLK_DIRT, BLK_STONE, BLK_COBBLE, BLK_PLANKS, BLK_WOOD, BLK_LEAVES, BLK_SAND, BLK_BRICK

block_names:
    dd s_blk_air
    dd s_blk_stone
    dd s_blk_dirt
    dd s_blk_grass
    dd s_blk_wood
    dd s_blk_leaves
    dd s_blk_sand
    dd s_blk_water
    dd s_blk_bedrock
    dd s_blk_cobble
    dd s_blk_planks
    dd s_blk_snow
    dd s_blk_brick
    dd s_blk_gold
    dd s_blk_diamond

; CORDIC atan table for 16 iterations, angle units: 65536 = 360 deg
atan_tab: dd 8192, 4836, 2555, 1297, 651, 326, 163, 81, 41, 20, 10, 5, 3, 1, 1, 0

; sun direction (world, 16.16)
SUN_X equ 29491
SUN_Y equ 36045
SUN_Z equ 45875
sun_dir: dd SUN_X, SUN_Y, SUN_Z

; wireframe box edges (corner indices 0..7: bit0=dx, bit1=dy, bit2=dz)
hl_edges:
    db 0,1, 2,3, 4,5, 6,7
    db 0,2, 1,3, 4,6, 5,7
    db 0,4, 1,5, 2,6, 3,7

; ---- strings ----
s_title      db "MINECRAFT 3D", 0
s_subtitle   db "PURE x86 ASSEMBLY EDITION", 0
s_fps        db "FPS ", 0
s_xyz        db "XYZ ", 0
s_blocks     db "FACES ", 0
s_mode_fly   db "FLY", 0
s_mode_walk  db "WALK", 0
s_water      db "SWIM", 0
s_hint1      db "WASD MOVE  SPACE JUMP  SHIFT SPRINT  F FLY  MOUSE/ARROWS LOOK", 0
s_hint2      db "LMB/Q BREAK  RMB/E PLACE  1-9 HOTBAR  ESC MENU", 0
s_paused     db "PAUSED", 0
s_menu0      db "RESUME", 0
s_menu1      db "NEW WORLD", 0
s_menu2      db "QUIT", 0
s_menu_hint  db "ARROWS / W S  +  ENTER", 0
menu_strs    dd s_menu0, s_menu1, s_menu2
s_blk_air    db "AIR", 0
s_blk_stone  db "STONE", 0
s_blk_dirt   db "DIRT", 0
s_blk_grass  db "GRASS", 0
s_blk_wood   db "WOOD", 0
s_blk_leaves db "LEAVES", 0
s_blk_sand   db "SAND", 0
s_blk_water  db "WATER", 0
s_blk_bedrock db "BEDROCK", 0
s_blk_cobble db "COBBLE", 0
s_blk_planks db "PLANKS", 0
s_blk_snow   db "SNOW", 0
s_blk_brick  db "BRICK", 0
s_blk_gold   db "GOLD", 0
s_blk_diamond db "DIAMOND", 0
s_hex        db "0123456789ABCDEF", 0

msg_boot     db "[MC] boot", 10, 0
msg_video    db "[MC] video ok", 10, 0
msg_tex      db "[MC] textures ok", 10, 0
msg_world    db "[MC] world ok", 10, 0
msg_faces    db "[MC] faces built", 10, 0
msg_ready    db "[MC] ready", 10, 0
