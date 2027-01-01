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

; corner constructor per dir: c0 = center + s1*half[a1] + s2*half[a2],
; c1 = c0 + e1, c3 = c0 + e3, c2 = c0 + e1 + e3 (world axes 0=X,1=Y,2=Z;
; signs 0=+1, 1=-1). Matches corner_tab ordering above.
face_ctor_desc:
    db 1,0, 2,1,  2,0, 1,1   ; +X: c0 (+Y,-Z)  e1 +Z  e3 -Y
    db 1,0, 2,0,  2,1, 1,1   ; -X: c0 (+Y,+Z)  e1 -Z  e3 -Y
    db 0,1, 2,1,  2,0, 0,0   ; +Y: c0 (-X,-Z)  e1 +Z  e3 +X
    db 0,1, 2,1,  0,0, 2,0   ; -Y: c0 (-X,-Z)  e1 +X  e3 +Z
    db 0,1, 1,0,  0,0, 1,1   ; +Z: c0 (-X,+Y)  e1 +X  e3 -Y
    db 0,0, 1,0,  0,1, 1,1   ; -Z: c0 (+X,+Y)  e1 -X  e3 -Y

; face shading brightness per dir (16.16)
face_shade32:
    dd 0x0CCCC   ; +X
    dd 0x0B333   ; -X
    dd 0x10000   ; +Y
    dd 0x08A3D   ; -Y
    dd 0x0E148   ; +Z
    dd 0x09EB8   ; -Z

fog_w:
    dd 0, 6554, 13107, 20972, 29491, 38011, 47186, 65536

; block/item -> tile lookup (ids 0..35; 25..31 = flowing water, 32..35 = item icons)
block_tile_top: db 0, 3, 2, 0, 7, 8, 5, 10, 11, 4, 9, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 24, 25, 26, 10, 10, 10, 10, 10, 10, 10, 27, 28, 29, 30
block_tile_side: db 0, 3, 2, 1, 6, 8, 5, 10, 11, 4, 9, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 25, 26, 10, 10, 10, 10, 10, 10, 10, 27, 28, 29, 30
block_tile_bot: db 0, 3, 2, 2, 7, 8, 5, 10, 11, 4, 9, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 24, 25, 26, 10, 10, 10, 10, 10, 10, 10, 27, 28, 29, 30
; block id -> material index (for debris particle colors; 25..31 flow water -> water mat)
block_mat: db 0, 0, 1, 2, 3, 4, 5, 6, 9, 8, 7, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 24, 6, 6, 6, 6, 6, 6, 6, 0, 0, 0, 0

; material base RGB (24 materials)
mat_rgb:
    db 126,126,128   ; 0 stone
    db 134, 96, 67   ; 1 dirt
    db 118,176, 62   ; 2 grass
    db 106, 82, 50   ; 3 wood
    db  54,118, 40   ; 4 leaves
    db 220,208,158   ; 5 sand
    db  62,117,228   ; 6 water
    db 176,138, 86   ; 7 planks
    db 128,128,128   ; 8 cobble
    db  78, 78, 82   ; 9 bedrock
    db 236,242,248   ; 10 snow
    db 160, 72, 60   ; 11 brick
    db 238,198, 58   ; 12 gold
    db  86,220,215   ; 13 diamond
    db  46, 36, 76   ; 14 obsidian
    db 224,182, 92   ; 15 glowstone
    db 150,205,240   ; 16 ice
    db 158,164,172   ; 17 clay
    db  92,142, 68   ; 18 moss
    db 168, 50, 44   ; 19 red wool
    db  60, 78,180   ; 20 blue wool
    db 204,124, 30   ; 21 pumpkin
    db 120, 82, 46   ; 22 dark wood
    db 235,232,222   ; 23 paper
    db 232,102, 18   ; 24 lava

; default hotbar (9 block ids) and full inventory (9 hotbar + 27 storage)
hotbar_init: db BLK_GRASS, BLK_DIRT, BLK_STONE, BLK_COBBLE, BLK_PLANKS, BLK_WOOD, BLK_LEAVES, BLK_SAND, BLK_BRICK
inv_init:
    db BLK_GRASS, BLK_DIRT, BLK_STONE, BLK_COBBLE, BLK_PLANKS, BLK_WOOD, BLK_LEAVES, BLK_SAND, BLK_BRICK
    db BLK_OBSIDIAN, BLK_GLOW, BLK_ICE, BLK_CLAY, BLK_MOSSY, BLK_RED, BLK_BLUE, BLK_PUMPKIN, BLK_BOOKS
    db BLK_GOLD, BLK_DIAMOND, BLK_SNOW, BLK_LEAVES, BLK_WOOD, BLK_PLANKS, BLK_BEDROCK, BLK_BRICK, BLK_WATER
    db ITEM_APPLE, ITEM_SWORD, BLK_GRASS, ITEM_PEARL, ITEM_BOMB, 0, 0, 0, 0

; creative palette cell -> id (blocks 1..24, then usable items 28..31)
inv_pal_ids:
    db 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24
    db ITEM_APPLE, ITEM_SWORD, ITEM_PEARL, ITEM_BOMB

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
    dd s_blk_obsidian
    dd s_blk_glow
    dd s_blk_ice
    dd s_blk_clay
    dd s_blk_mossy
    dd s_blk_red
    dd s_blk_blue
    dd s_blk_pumpkin
    dd s_blk_books
    dd s_blk_lava
    dd s_blk_water
    dd s_blk_water
    dd s_blk_water
    dd s_blk_water
    dd s_blk_water
    dd s_blk_water
    dd s_blk_water
    dd s_item_apple
    dd s_item_sword
    dd s_item_pearl
    dd s_item_bomb

; ---- item icons: 16x16 ASCII art ('.' = transparent, 1-9/a-f = item_pal index) ----
item_pal:
    dd 0x00000000                   ; 0 transparent
    dd 0x001A1418                   ; 1 dark outline
    dd 0x00FFFFFF                   ; 2 white shine
    dd 0x00D82830                   ; 3 apple red
    dd 0x008E161C                   ; 4 apple shadow red
    dd 0x00E8D8B0                   ; 5 grip highlight
    dd 0x002E8B2E                   ; 6 leaf green
    dd 0x006A3A1C                   ; 7 brown stem / fuse cord
    dd 0x005AD8E0                   ; 8 diamond cyan
    dd 0x002A98B8                   ; 9 diamond dark cyan
    dd 0x006A6A7A                   ; 10 bomb highlight gray
    dd 0x007A4CC8                   ; 11 pearl purple
    dd 0x00C8A0F0                   ; 12 pearl light purple
    dd 0x00383838                   ; 13 bomb dark gray
    dd 0x00FF9020                   ; 14 fuse orange spark
    dd 0x00FFE070                   ; 15 fuse yellow spark

item_icons:
item_icon_apple:
    db "................",".......77.......","......7766......",".....333366.....","....33233333....","...3322333333...","...3322333333...","..333223333333.."
    db "..333333333333..","..333333333333..","..333333333333..","..433333333333..","..443333333334..","...4433333334...","....44444444....",".....444444....."
item_icon_sword:
    db "..............22",".............282","............2982","...........2892.","..........2892..",".........2892...","........2892....",".......2892....."
    db "......2892......",".....2892.......","...72892........","..7772..........",".5777...........","5777............",".77.............","................"
item_icon_pearl:
    db "................",".....111111.....","...11bbbbbb11...","..1bbccbbbbbb1..",".1bbcccbbbbbbb1.",".1bccbbbbbbbbb1.","1bbbccbbbbbbbbb1","1bbbbbbbbbbbbbb1"
    db "1bbbbbbbbbbbbbb1","1bbbbbbbbbbbbbb1","1bbbbbbbbbbbbbb1","1bbbbbbbbbbbbbb1",".1bbbbbbbbbbbb1.","..11bbbbbbbb11..","...1111111111...",".....111111....."
item_icon_bomb:
    db "................","...........ef...","..........e7e...",".........e77....","........77......",".....11111......","....11addd1.....","...11aaddddd1..."
    db "..11adddddddd1..","..1addddddddd1..","..1ddddddddddd1.","..1ddddddddddd1.","..1ddddddddddd1.","...1dddddddd1...","....1dddddd1....",".....111111....."

; ---- water own heights (1/128 block) for flow ids 25..31 = amounts 1..7 ----
wh_own:
    db 14, 28, 43, 57, 71, 85, 100

; ---- item icon char -> item_pal index ('.' / unknown = 0 transparent) ----
icon_idx_tab:
    times 48 db 0
    db 0, 1, 2, 3, 4, 5, 6, 7, 8, 9
    times 39 db 0
    db 10, 11, 12, 13, 14, 15
    times 153 db 0

; ---- held item extrusion layers: dx, dy (pixels), dark factor (0..64) ----
hold_ext:
    dd -12, -10, 24
    dd  -8,  -7, 38
    dd  -4,  -3, 51
    dd   0,   0, 64

; ---- held item viewmodel: tilt (binary angle, CCW+), L16 (16-texel edge px), anchor x, y ----
hold_item_tab:
    dd 0x0888, 384, 846, 566         ; apple
    dd 0x2C17, 400, 842, 556         ; sword
    dd 0x0888, 384, 846, 566         ; pearl
    dd 0x0888, 384, 846, 566         ; bomb

; ---- burst particle color tables (4 colors each) ----
fx_heal_cols:
    dd 0x0068FF88, 0x00C8FFB8, 0x00FFFFFF, 0x0030D060
fx_pearl_cols:
    dd 0x00A070E8, 0x00D8B8FF, 0x00FFFFFF, 0x00583890
fx_bomb_cols:
    dd 0x00FFE89A, 0x00FFA030, 0x00FF5818, 0x00807870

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
s_hint2      db "LMB/Q ATTACK/BREAK  RMB/R USE/PLACE  WHEEL/1-9 HOTBAR  E INVENTORY  ESC MENU", 0
s_paused     db "PAUSED", 0
s_menu0      db "RESUME", 0
s_menu1      db "NEW WORLD", 0
s_menu2      db "QUIT", 0
s_menu_hint  db "ARROWS / W S  +  ENTER", 0
menu_strs    dd s_menu0, s_menu1, s_menu2
s_inv_title  db "INVENTORY", 0
s_inv_steve  db "STEVE", 0
s_inv_blocks db "BLOCKS / ITEMS", 0
s_inv_storage db "STORAGE", 0
s_inv_hotbar db "HOTBAR", 0
s_inv_hint   db "LMB PICK / SWAP / SELECT    WHEEL SCROLL BLOCKS    RMB DROP    E / ESC CLOSE", 0
s_inv_hint2  db "HP 20    MOBS AROUND", 0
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
s_blk_obsidian db "OBSIDIAN", 0
s_blk_glow   db "GLOWSTONE", 0
s_blk_ice    db "ICE", 0
s_blk_clay   db "CLAY", 0
s_blk_mossy  db "MOSSY COBBLE", 0
s_blk_red    db "RED WOOL", 0
s_blk_blue   db "BLUE WOOL", 0
s_blk_pumpkin db "PUMPKIN", 0
s_blk_books  db "BOOKSHELF", 0
s_blk_lava   db "LAVA", 0
s_item_apple db "APPLE +6 HP (R)", 0
s_item_sword db "DIAMOND SWORD", 0
s_item_pearl db "ENDER PEARL", 0
s_item_bomb  db "BOMB", 0
s_hex        db "0123456789ABCDEF", 0

; ---- Steve preview sprite (relative to INV_STEVE_X/Y, U=8 px per MC pixel) ----
; each entry: dx, dy, w, h, color
%define SKIN    0x00C69070
%define SKIN_D  0x00A8785A
%define HAIR    0x004A2F1B
%define HAIR_D  0x00362212
%define EYE_W   0x00F0F0F0
%define EYE_B   0x003C46B0
%define MOUTH   0x006B3F32
%define SHIRT   0x0030A8A8
%define SHIRT_D 0x00228084
%define PANTS   0x003E3EA4
%define PANTS_D 0x002C2C7A
%define SHOE    0x004A4A4A
%define SHOE_L  0x00646464
steve_rects:
    dd 32, 64, 64, 96, SHIRT      ; torso
    dd 32, 64,  8, 96, SHIRT_D    ; torso left shade
    dd  0, 64, 32, 56, SHIRT      ; left arm sleeve
    dd  0,120, 32, 40, SKIN       ; left forearm
    dd  0, 64,  8, 56, SHIRT_D    ; left arm shade
    dd  0,120,  8, 40, SKIN_D
    dd 96, 64, 32, 56, SHIRT      ; right arm sleeve
    dd 96,120, 32, 40, SKIN       ; right forearm
    dd 120, 64,  8, 56, SHIRT_D
    dd 120,120,  8, 40, SKIN_D
    dd 48, 64, 32,  8, SKIN_D     ; neck
    dd 32,160, 32, 72, PANTS      ; left leg
    dd 32,232, 32, 24, SHOE
    dd 64,160, 32, 72, PANTS_D    ; right leg
    dd 64,232, 32, 24, SHOE_L
    dd 32,  0, 64, 64, SKIN       ; head
    dd 32,  0, 64, 16, HAIR       ; hair top
    dd 32, 16,  8, 16, HAIR       ; hair left
    dd 88, 16,  8, 16, HAIR       ; hair right
    dd 40, 16, 24,  8, HAIR_D     ; fringe
    dd 72, 16, 16,  8, HAIR
    dd 40, 32, 16,  8, EYE_W      ; left eye
    dd 48, 32,  8,  8, EYE_B      ; left pupil
    dd 72, 32, 16,  8, EYE_W      ; right eye
    dd 72, 32,  8,  8, EYE_B      ; right pupil
    dd 56, 40, 16,  8, SKIN_D     ; nose
    dd 48, 48, 32,  8, MOUTH      ; mouth
    dd 40, 56, 48,  8, SKIN_D     ; chin shade
STEVE_RECTS equ ($ - steve_rects) / 20

; ---- mobs ----
; color table (indices referenced by box tables)
mob_col_tab:
    dd 0x004A9640   ; 0 zombie skin
    dd 0x00288E98   ; 1 zombie shirt
    dd 0x00483E84   ; 2 zombie pants
    dd 0x00EC96A0   ; 3 pig pink
    dd 0x00C46C78   ; 4 pig dark
    dd 0x005CC450   ; 5 creeper green
    dd 0x003C963A   ; 6 creeper dark
    dd 0x00DCD8CC   ; 7 skeleton bone
    dd 0x00989488   ; 8 skeleton shadow
mob_aggr_tab:
    dd 0, 0, 0, 1                   ; zombie, pig, creeper, skeleton (hostile)
; per-type walk speed (16.16 blocks/tick): hostiles are slower than the player
mob_speed_tab:
    dd 1000, 1200, 1000, 1050       ; zombie 1.53 b/s, pig 1.83, creeper 1.53, skeleton 1.60

mob_box_tab:
    dd mob_boxes_zombie, mob_boxes_pig, mob_boxes_creeper, mob_boxes_skel

; box entry: x0,y0,z0,x1,y1,z1 (16.16 offset from mob pos), color index (+flags)
; flags: 0x100 = swing group A (+sin phase), 0x200 = group B (-sin phase)
mob_boxes_zombie:
    dd 6
    dd -16384,     0, -8192,  -1024, 49152,  8192, 2 + 0x100  ; leg L
    dd   1024,     0, -8192,  16384, 49152,  8192, 2 + 0x200  ; leg R
    dd -16384, 49152, -8192,  16384, 88474,  8192, 1          ; body
    dd -27525, 49152, -6554, -16384, 88474,  6554, 0 + 0x200  ; arm L
    dd  16384, 49152, -6554,  27525, 88474,  6554, 0 + 0x100  ; arm R
    dd -16384, 88474,-16384,  16384,121242, 16384, 0          ; head
mob_boxes_pig:
    dd 7
    dd -22938, 19661,-29491,  22938, 52429, 29491, 3          ; body
    dd -16384, 22938, 29491,  16384, 52429, 49152, 3          ; head
    dd  -8192, 29491, 49152,   8192, 42598, 55706, 4          ; snout
    dd -19661,     0,  8192,  -8192, 19661, 19661, 4 + 0x100  ; leg FL
    dd   8192,     0,  8192,  19661, 19661, 19661, 4 + 0x200  ; leg FR
    dd -19661,     0,-19661,  -8192, 19661,-8192, 4 + 0x200   ; leg BL
    dd   8192,     0,-19661,  19661, 19661,-8192, 4 + 0x100   ; leg BR
mob_boxes_creeper:
    dd 6
    dd -13107, 26214,-13107,  13107, 78643, 13107, 5          ; body
    dd -13107, 78643,-13107,  13107,111411, 13107, 5          ; head
    dd -13107,     0,-13107,  -3277, 26214, -3277, 6 + 0x100  ; leg 1
    dd   3277,     0,-13107,  13107, 26214, -3277, 6 + 0x200  ; leg 2
    dd -13107,     0,  3277,  -3277, 26214, 13107, 6 + 0x200  ; leg 3
    dd   3277,     0,  3277,  13107, 26214, 13107, 6 + 0x100  ; leg 4
mob_boxes_skel:
    dd 6
    dd -12288,     0, -6144,  -2048, 45056,  6144, 8 + 0x100  ; leg L
    dd   2048,     0, -6144,  12288, 45056,  6144, 8 + 0x200  ; leg R
    dd -11264, 45056, -6144,  11264, 86016,  6144, 7          ; body
    dd -19456, 49152, -5120, -11264, 86016,  5120, 7 + 0x200  ; arm L
    dd  11264, 49152, -5120,  19456, 86016,  5120, 7 + 0x100  ; arm R
    dd -12288, 86016,-10240,  12288,114688, 10240, 7          ; head
mob_height_tab:
    dd 121242, 55706, 111411, 114688  ; top of zombie / pig / creeper / skel (16.16)
mob_hx_tab:
    dd 27525, 22938, 13107, 19456     ; half-width X (16.16)
mob_hz_tab:
    dd 16384, 55706, 13107, 10240     ; half-depth Z (16.16)

msg_boot     db "[MC] boot", 10, 0
msg_video    db "[MC] video ok", 10, 0
msg_tex      db "[MC] textures ok", 10, 0
msg_world    db "[MC] world ok", 10, 0
msg_faces    db "[MC] faces built", 10, 0
msg_ready    db "[MC] ready", 10, 0

; static 16x16 classic-style texture maps (tex_maps: 27 tiles x 256 bytes)
%include "texmaps.inc"
