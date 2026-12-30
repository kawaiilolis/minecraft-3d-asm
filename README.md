# MINECRAFT 3D — PURE x86 ASSEMBLY EDITION

Game voxel 3D kiểu Minecraft viết **100% bằng assembly x86 (NASM, 32-bit protected mode)**.
Không C, không compiler, không file ảnh/texture ngoài — mọi thứ (thế giới, texture, palette, sky gradient) đều sinh bằng code ASM lúc chạy.
Boot từ đĩa mềm 1.44MB trong QEMU, đồ họa 1024×768×32 (VBE linear framebuffer), renderer software có z-buffer.

## Build & chạy

```bat
build.bat     :: NASM: kernel.asm + boot.asm -> game.img (1.44MB)
run.bat       :: mở cửa sổ QEMU SDL (1024×768); bấm vào cửa sổ để khóa chuột chơi
run_debug.bat :: như trên, kèm log [MC] ... ra console
```

Yêu cầu: NASM (`%LOCALAPPDATA%\bin\NASM\nasm.exe` hoặc trong PATH) và QEMU (`C:\Program Files\qemu\qemu-system-i386.exe`).
Repo chỉ chứa source; `game.img` được tạo bởi `build.bat`.

Lưu ý chuột: cửa sổ SDL khóa chuột khi bấm vào màn hình game (xoay nhìn 360° không giới hạn, con trỏ được giấu).
Bấm `Ctrl+Alt+G` để thả chuột về Windows.

## Điều khiển

| Phím | Chức năng |
|---|---|
| W A S D | di chuyển |
| Chuột (đã khóa trong cửa sổ) / phím mũi tên | nhìn quanh, xoay 360° |
| Space | nhảy; dưới nước: bơi lên, khi đầu gần mặt nước sẽ phóng mạnh để nhảy lên bờ cao 1 block |
| Shift | chạy nhanh (khi bay: hạ xuống; Ctrl cũng hạ được) |
| F | bật/tắt chế độ bay (Space bay lên) |
| Chuột trái / Q | đập khối |
| Chuột phải / E | đặt khối |
| 1 – 9 | chọn khối trên hotbar |
| ESC | menu tạm dừng: Resume / New World / Quit (mũi tên hoặc W/S, xác nhận bằng Enter/Space, ESC để thoát) |
| F5 | đóng băng khung hình (photo mode), bấm lại để chạy tiếp |

## Tính năng

- Thế giới voxel 64×64×48: núi, đồi, đồng cỏ, biển (nước trong một phần), bãi cát, rừng cây, quặng (gold/diamond), bedrock.
- 27.000+ mặt khối được tô bằng phần mềm: z-buffer, cắt mặt sau (backface + lateral cull), fog palette theo khoảng cách, trời gradient, mặt trời, pass nước trong suốt.
- 16 loại texture 16×16 sinh thủ tục bằng LCG + hàm pattern riêng cho từng vật liệu.
- Vật lý: trọng lực, nhảy (cao ~1.75 block), va chạm AABB, chạy nhanh, bay, bơi/lặn dưới nước (fog + màu nước đổi khi mắt dưới mặt nước), trồi lên bờ 1 block từ dưới nước.
- Đập/đặt khối bằng raycast DDA (tầm với 6 khối), wireframe khối đang nhắm, hotbar 9 ô, HUD (FPS, tọa độ, số mặt, tên khối, mode WALK/FLY/SWIM).
- New World sinh lại địa hình + tìm điểm spawn thoáng (tránh cây trong bán kính 2).
- Triple buffering 3 trang 3MB (9MB/16MB VRAM): VBE virtual height = 2304, `Y_OFFSET` = 0/768/1536; luôn vẽ vào trang kế tiếp trang đang hiển thị, flip sau khi vẽ xong → không nháy hình, không xé hình kể cả khi khung hình rất nhẹ (ngoài rìa map).
- Giới hạn ~33 fps (tối thiểu 3 tick PIT = 30 ms mỗi khung) để đồng bộ nhịp quét màn hình, giảm CPU.
- Font 8×16 bitmap sạch, 95 glyph ASCII 32..126; menu chỉ vẽ lại khi lựa chọn đổi, `keys_press` được xóa khi mở/thoát menu.
- Hiệu năng ~15–34 fps trên QEMU TCG (1024×768, phần lớn thời gian ở pass raster; giới hạn 33 fps).

## Cấu trúc source

| File | Nội dung |
|---|---|
| `boot.asm` | boot sector: nạp kernel qua CHS, A20, GDT, nhảy sang 32-bit |
| `kernel.asm` | entry, main loop, xử lý menu, new_world, BSS |
| `defs.inc` | hằng số dùng chung |
| `data.inc` | dữ liệu tĩnh: bảng góc mặt khối, chuỗi text, màu vật liệu |
| `hw.inc` | VBE mode, IDT/PIC/PIT 100Hz, bàn phím + chuột PS/2, qemu_exit |
| `gfx.inc` | clear framebuffer, vẽ hình chữ nhật, font, text, sin/cos |
| `textures.inc` | palette, fog palette, sky gradient, sinh texture atlas |
| `world.inc` | get/set block, noise, sinh địa hình + cây, build_faces, find_spawn |
| `render.inc` | camera basis, project, clip, rasterize tam giác (macro), pass khối, nước, mặt trời |
| `player.inc` | input, update_camera, vật lý, va chạm, DDA pick, đặt khối |
| `hud.inc` | HUD, hotbar, crosshair, wireframe khối nhắm, vẽ menu |
| `font8x16.inc` | dữ liệu font 8×16 (ASCII 32..126, bit 7 = pixel trái) |
| `build.ps1`, `build.bat` | assemble kernel + boot, đóng gói `game.img` |
| `run.bat`, `run_debug.bat` | chạy QEMU với cửa sổ SDL (chuột khóa khi click) |

## Ghi chú kỹ thuật

- Ảnh phẳng: code + `data.inc` + `font8x16.inc` nằm trong `kernel.bin` (`.text`); BSS ở `absolute 0x100000` (không nằm trong file).
- Địa chỉ trong `kernel.lst`: nhãn trong `.text` là offset file (địa chỉ runtime = offset + `0x10000`), nhãn BSS là địa chỉ tuyệt đối.
- Không có bộ nhớ động: mọi buffer (world, face_buf, zbuf, tex_atlas, fog_pal…) là BSS tĩnh.
- Triple buffer: VBE virtual height = 2304 (3 trang 768 dòng); `fb_page` = trang đang hiển thị, `lfb_base` luôn trỏ vào trang tiếp theo (không bao giờ là trang đang hiển thị hay trang vừa bị thay); `fb_flip()` ghi `VBE_DISPI_INDEX_Y_OFFSET` = `fb_page*768`, đổi `lfb_base` sang trang kế tiếp và chạm 1 pixel trang đang hiển thị để QEMU vẽ lại; menu chỉ vẽ lại khi lựa chọn đổi.
- Vòng lặp chính: chỉ render khi `ticks - last_ticks >= 3` (PIT 100Hz → tối đa ~33 fps); lúc nhàn (`main_idle`) dùng HLT cho CPU nghỉ.
- Chuột PS/2: đọc đủ delta 9-bit có dấu (byte 1/2 + bit dấu `0x10`/`0x20` trong byte 0), không bỏ packet overflow; độ nhạy 40 đơn vị/góc.
- Nước: khi ở trong nước, Space đặt `vy=2600` nếu đầu còn chìm; khi đầu đã trên mặt nước đặt `vy=7200` (apex ~2.1 block) để trồi lên bờ 1 block.
