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
WORLD_X     equ 128
WORLD_Y     equ 48
WORLD_Z     equ 128
WORLD_XS    equ 7                     ; log2(WORLD_X)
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
NUM_BLOCKS  equ 15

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

; ---- face structure (8 bytes) ----
FACE_SIZE   equ 8
F_X         equ 0
F_Y         equ 1
F_Z         equ 2
F_BLK       equ 3
F_DIR       equ 4
F_TILE      equ 5
MAX_FACES   equ 131072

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

; ---- hotbar ----
HOTBAR_N    equ 9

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
