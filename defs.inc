; =====================================================================
;  MINECRAFT 3D ASM - shared constants
; =====================================================================

; ---- screen ----
SCREEN_W    equ 1024
SCREEN_H    equ 768
HALF_W      equ SCREEN_W / 2
HALF_H      equ SCREEN_H / 2
FOCAL       equ 512 * 65536          ; focal length in 16.16 pixels (90 deg HFOV)
FB_PAGE_BYTES equ SCREEN_W * SCREEN_H * 4   ; one full 32bpp frame = 3 MB
FB_PAGES    equ 3                           ; triple buffer in VRAM (9 MB of 16 MB)

; ---- 3D render buffer (half resolution, upscaled 2x into the display page; HUD is full-res) ----
RENDER_W    equ 512
RENDER_H    equ 384
RENDER_HALF_W equ RENDER_W / 2       ; 256
RENDER_HALF_H equ RENDER_H / 2       ; 192
RENDER_FOCAL equ 256 * 65536         ; 16.16 pixels: 90 deg HFOV (same as 512 px focal at 1024 wide)

; ---- world ----
WORLD_X     equ 256
WORLD_Y     equ 64
WORLD_Z     equ 256
WORLD_XS    equ 8                     ; log2(WORLD_X)
WORLD_SIZE  equ WORLD_X * WORLD_Y * WORLD_Z
SEA_Y       equ 19                    ; highest water block y (surface at y=20.0)
FOG_FULL_Y  equ 56                    ; camera-space depth (blocks) where fog is 100%

; ---- face chunks (faces stored chunk-contiguous for frustum culling) ----
CHUNK_X     equ 8
CHUNK_Y     equ 16
CHUNK_Z     equ 8
NCX         equ WORLD_X / CHUNK_X
NCY         equ WORLD_Y / CHUNK_Y
NCZ         equ WORLD_Z / CHUNK_Z
NCHUNKS     equ NCX * NCY * NCZ

; ---- blocks ----
BLK_AIR     equ 0
BLK_STONE   equ 1
BLK_DIRT    equ 2
BLK_GRASS   equ 3
BLK_WOOD    equ 4
BLK_LEAVES  equ 5
BLK_SAND    equ 6
BLK_WATER   equ 7
BLK_BEDROCK equ 8
BLK_COBBLE  equ 9
BLK_PLANKS  equ 10
BLK_SNOW    equ 11
BLK_BRICK   equ 12
BLK_GOLD    equ 13
BLK_DIAMOND equ 14
BLK_OBSIDIAN equ 15
BLK_GLOW     equ 16
BLK_ICE      equ 17
BLK_CLAY     equ 18
BLK_MOSSY    equ 19
BLK_RED      equ 20
BLK_BLUE     equ 21
BLK_PUMPKIN  equ 22
BLK_BOOKS    equ 23
BLK_LAVA     equ 24
NUM_BLOCKS  equ 25
; mob types
MOB_T_ZOMBIE equ 0
MOB_T_PIG    equ 1
MOB_T_CREEPER equ 2
MOB_T_SKEL   equ 3
BLK_WFLOW    equ 25                  ; flowing water ids 25..31 = amounts 1..7 (id = amount+24)
WFLOW_MAX   equ 7                    ; flow levels: ids 25..31
WFLOW_SRC   equ 8                    ; source amount (height 8/9)

; ---- usable items (ids >= NUM_BLOCKS; never written into the world) ----
ITEM_APPLE   equ 32                  ; eat: heal +6 hp
ITEM_SWORD   equ 33                  ; held: melee 9 dmg instead of 4
ITEM_PEARL   equ 34                  ; throw: teleport 10 blocks forward
ITEM_BOMB    equ 35                  ; blast: breaks blocks r~2.5, damages mobs
NUM_ITEMS    equ 36                  ; ids 0..35 (blocks 0..24, flows 25..31, items 32..35)
PAL_N        equ 28                  ; creative palette: blocks 1..24 + items 32..35
ITEM_APPLE_HEAL equ 6
ITEM_SWORD_DMG  equ 9
ITEM_BOMB_DMG   equ 12
ITEM_PEARL_DIST equ 10

; ---- block debris particles ----
PART_N       equ 96
PART_STRIDE  equ 40
PART_PER_BREAK equ 18
PART_GRAV    equ 165
PART_LIFE_MIN equ 22
PART_LIFE_VAR equ 32

; ---- texture tiles ----
T_GRASS_TOP  equ 0
T_GRASS_SIDE equ 1
T_DIRT       equ 2
T_STONE      equ 3
T_COBBLE     equ 4
T_SAND       equ 5
T_WOOD_SIDE  equ 6
T_WOOD_TOP   equ 7
T_LEAVES     equ 8
T_PLANKS     equ 9
T_WATER      equ 10
T_BEDROCK    equ 11
T_SNOW       equ 12
T_BRICK      equ 13
T_GOLD       equ 14
T_DIAMOND    equ 15
T_OBSIDIAN   equ 16
T_GLOW       equ 17
T_ICE        equ 18
T_CLAY       equ 19
T_MOSSY      equ 20
T_RED        equ 21
T_BLUE       equ 22
T_PUMPKIN    equ 23
T_PUMPKIN_TOP equ 24
T_BOOKS      equ 25
T_LAVA       equ 26
T_APPLE      equ 27                   ; item icon tiles (transparent bg = 0xFF)
T_SWORD      equ 28
T_PEARL      equ 29
T_BOMB       equ 30
NTILES       equ 96                   ; atlas/LUT tile slots: 0..26 fine, 32..58 mip1, 64..90 mip2
TILE_MIP1    equ 32                   ; atlas slot offset of the 2x2 box-filtered tiles
TILE_MIP2    equ 64                   ; atlas slot offset of the 4x4 box-filtered tiles
LUT_TILE_BYTES equ 1024               ; one tile in one palette row: 256 texels * 4 bytes
LUT_ROW_BYTES  equ NTILES * LUT_TILE_BYTES
MIP1_Z       equ 16 * 65536           ; camera depth (16.16 blocks) where faces switch to mip1
MIP2_Z       equ 32 * 65536           ; camera depth where faces switch to mip2
NMATS        equ 25
NMAT_SHADES  equ 10                   ; compact palette: 24 mats x 10 shades = 240 entries

; ---- palette materials ----
MAT_STONE   equ 0
MAT_DIRT    equ 1
MAT_GRASS   equ 2
MAT_WOOD    equ 3
MAT_LEAVES  equ 4
MAT_SAND    equ 5
MAT_WATER   equ 6
MAT_PLANKS  equ 7
MAT_COBBLE  equ 8
MAT_BEDROCK equ 9
MAT_SNOW    equ 10
MAT_BRICK   equ 11
MAT_GOLD    equ 12
MAT_DIAMOND equ 13
MAT_OBSIDIAN equ 14
MAT_GLOW    equ 15
MAT_ICE     equ 16
MAT_CLAY    equ 17
MAT_MOSS    equ 18
MAT_RED     equ 19
MAT_BLUE    equ 20
MAT_PUMPKIN equ 21
MAT_DARKWOOD equ 22
MAT_PAPER   equ 23
MAT_LAVA    equ 24

; ---- face structure (8 bytes) + parallel water corner array ----
; wcor: 4 bytes per face (indexed by face index, only valid for water faces):
;   corner heights in 1/128 block (128 = full cube) in corner_tab order;
;   side faces use bytes 0,1 for the two top corners and 128 for the base.
FACE_SIZE   equ 8
F_X         equ 0
F_Y         equ 1
F_Z         equ 2
F_BLK       equ 3
F_DIR       equ 4
F_TILE      equ 5
F_HGT       equ 6                      ; legacy (16)
F_HGB       equ 7                      ; legacy (0)
CHUNK_FACES equ 1024                   ; fixed per-chunk face capacity
MAX_FACES   equ NCHUNKS * CHUNK_FACES
WLIST_MAX   equ 65536                  ; water face index list capacity (collected in solid pass)
WH_FULL     equ 128                    ; water height unit: 1/128 block
WH_SRC      equ 114                    ; source own height (~8/9)
WH_WGT_MIN  equ 103                    ; height >= 0.8 block -> weight 10

; ---- face directions ----
DIR_PX  equ 0
DIR_NX  equ 1
DIR_PY  equ 2
DIR_NY  equ 3
DIR_PZ  equ 4
DIR_NZ  equ 5

; ---- game state ----
STATE_PLAY equ 0
STATE_MENU equ 1
STATE_INV  equ 2

; ---- inventory / hotbar ----
HOTBAR_N    equ 9
INV_SIZE    equ 36
hotbar      equ inv                ; hotbar slots are inv[0..8]

; ---- inventory UI layout ----
INV_PANEL_X   equ 132
INV_PANEL_Y   equ 64
INV_PANEL_W   equ 760
INV_PANEL_H   equ 640
INV_SLOT      equ 44
INV_PITCH     equ 48
INV_GX        equ 410
INV_PAL_Y     equ 150
INV_PAL_ROWS  equ 2
INV_PAL_VIS   equ INV_PAL_ROWS * 9          ; 18
INV_PAL_MAX   equ PAL_N - INV_PAL_VIS       ; 10
INV_STO_Y     equ 286
INV_HOT_Y     equ 470
INV_STEVE_X   equ 196
INV_STEVE_Y   equ 144
INV_STEVE_PW  equ 208
INV_STEVE_PH  equ 360
INV_STEVE_PX  equ 156
INV_STEVE_PY  equ 132
INV_CUR_SPEED equ 2                         ; screen px per mouse count

; ---- mobs ----
MOB_N       equ 16
MOB_STRIDE  equ 64
MOB_MX      equ 0
MOB_MY      equ 4
MOB_MZ      equ 8
MOB_VY      equ 12
MOB_YAW     equ 16
MOB_HP      equ 20
MOB_TYPE    equ 24
MOB_STATE   equ 28
MOB_TIMER   equ 32
MOB_HURT    equ 36
MOB_KVX     equ 40
MOB_KVZ     equ 44
MOB_WALK    equ 48                  ; walk cycle phase (angle units 65536 = 360)
MOB_ANIM    equ 52                  ; leg swing blend 0..256
MOB_ATKCD   equ 56                  ; attack cooldown ticks
MOB_AGGR    equ 60                  ; unused / padding
MOB_WALK_INC equ 900               ; phase advance per moved tick
MOB_SWING_AMP equ 10486              ; 0.125 block leg swing
PLAYER_HP_MAX equ 20
PLAYER_IFRAME equ 14                ; hurt immunity ticks
MOB_SPEED   equ 1500               ; legacy walk speed (per-type table used)
MOB_GRAV    equ 183
MOB_MAXFALL equ 11796
MOB_BOX_SIZE equ 28                ; 7 dwords per box entry
MOB_DRAW_Z  equ 48 * 65536
MOB_ATKCD_HOSTILE equ 26           ; ticks between hostile hits (0.26s)
MOB_DMG_HOSTILE   equ 2            ; hostile melee damage per hit
MOB_CHASE_H       equ 12 * 65536   ; horizontal chase range
MOB_CHASE_V       equ 4 * 65536    ; vertical chase range
MOB_STOP_R2       equ 59146        ; (0.95 block)^2 * 65536: stop approaching the player
MOB_ATK_R2        equ 86671        ; (1.15 block)^2 * 65536: melee reach ~1 block
MOB_ATK_V         equ 98304        ; 1.5 blocks: vertical melee reach (feet vs feet)
MOB_SPAWN_DIST_HOSTILE equ 12      ; min blocks from player at spawn
MOB_HOP_VY  equ 5600

; ---- contiguous camera basis vectors (see .bss order) ----
cam_R       equ cam_rx
cam_U       equ cam_ux
cam_F       equ cam_fx

; ---- helper macro: integer absolute value ----
%macro iabs 1
    mov edx, %1
    sar edx, 31
    xor %1, edx
    sub %1, edx
%endmacro

; ---- dev exit port ----
EXIT_PORT   equ 0xF4

; ---- colors ----
COL_SKY_TOP    equ 0x3A74D6
COL_SKY_HORIZ  equ 0xB0D6F2
COL_FOG_DAY    equ 0xB4D8F4
COL_UNDERWATER equ 0x14447A
COL_MENU_BG    equ 0x10141C


