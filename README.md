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
| Chuột trái / Q | tấn công mob (trúng mob trước khối) hoặc đập khối |
| Chuột phải | đặt khối đang chọn từ hotbar (vào ô kề mặt đang nhắm); đặt nước (id 7) sẽ chảy lan + rơi xuống |
| E | mở/đóng túi đồ: 36 ô (27 kho + 9 hotbar), bảng creative 24 khối cuộn được, nhân vật Steve, kéo-thả bằng con trỏ ảo |
| Cuộn chuột | đổi ô hotbar (khi đang chơi) / cuộn bảng khối creative (khi mở túi đồ) |
| 1 – 9 | chọn khối trên hotbar |
| ESC | menu tạm dừng: Resume / New World / Quit (mũi tên hoặc W/S, xác nhận bằng Enter/Space, ESC để thoát) |
| F5 | đóng băng khung hình (photo mode), bấm lại để chạy tiếp |

## Tính năng

- Thế giới voxel **256×256×64** (4.194.304 khối): núi, đồi, đồng cỏ, nhiều hồ/biển (nước trong một phần), bãi cát, rừng cây, quặng (gold/diamond + ore gen theo cột), bedrock.
- **Làng**: tự chọn vị trí đất khô gần giữa map, san phẳng bán kính 19, đường đá 3 ô hình chữ thập, 4 nhà (nền ván, tường ván, cột + diềm gỗ, cửa 2 ô, cửa sổ glowstone, mái gạch 2 lớp, bookshelf trong nhà), giếng nước 3×3 có mái, ruộng 9×5 (viền gỗ, mương nước, luống đất + cây trồng).
- **Hang + lava dưới lòng đất**: carve bằng value-noise 3D lưới 32×9×32 (chỉ khoét đá, chừa trần ≥5 khối dưới đáy biển, cách mặt ≥6 khối); hang ở y ≤ 7 tự đầy **lava** (id 24, gây sát thương khi chạm).
- **Nước chảy**: nguồn id 7 lan sang ô kề thành dòng cấp 2 (`26`) rồi cấp 1 (`25`), rơi xuống thành cột (`27`), tự rút khi mất nguồn; hàng đợi vòng 32768 ô, ngân sách 48 ô/tick, chỉ rebuild các chunk bị ảnh hưởng.
- **16 mob** (4 zombie, 4 pig, 4 creeper, 4 **skeleton** thù địch): đi lang thang hoặc truy đuổi người chơi trong 14 khối (bật nhảy qua vật cản 1 khối), skeleton đánh cận chiến −2 HP; chân mob đung đưa theo chu kỳ bước đi, mob quay mặt theo hướng đi.
- **Sinh tồn**: người chơi 20 HP (10 trái tim trên HUD), hurt flash + viền đỏ + iframe 12 tick, chết hồi sinh về điểm spawn với đủ máu.
- ~600.000 mặt khối được tô bằng phần mềm (lưu cố định 1024 slot/chunk, tổng `faces_vis`): z-buffer, cắt mặt sau (backface + lateral cull), fog palette theo khoảng cách, trời gradient, mặt trời, pass nước trong suốt.
- **24 loại khối đặt được + lava** (obsidian, glowstone, băng, đất sét, mossy, gạch đỏ, xanh, bí ngô, bookshelf, lava) với 32 tile texture 16×16 sinh thủ tục.
- **Túi đồ (E)**: 36 ô (27 kho + 9 hotbar), bảng creative 24 khối hiển thị cuộn được, kéo-thả item, xem trước nhân vật Steve vẽ bằng pixel rects.
- FOV 90° ngang (`FOCAL = 512*65536` full-res / `RENDER_FOCAL = 256*65536` half-res).
- Ngắm khối đang cầm ở góc dưới-phải (viewmodel 3 mặt: trái/phải/trên) vẽ bằng texture + palette LUT y như khối trong thế giới, đổi theo hotbar.
- Vật lý: trọng lực, nhảy (cao ~1.75 block), va chạm AABB, chạy nhanh, bay, bơi/lặn dưới nước (fog + màu nước đổi khi mắt dưới mặt nước), trồi lên bờ 1 block từ dưới nước.
- Đập/đặt khối bằng raycast DDA (tầm với 6 khối), raycast mob (50 mẫu), wireframe khối đang nhắm, hotbar 9 ô, HUD (FPS, tọa độ, số mặt, tên khối, mode WALK/FLY/SWIM).
- New World sinh lại địa hình + tìm điểm spawn thoáng (tránh cây trong bán kính 2).
- Triple buffering 3 trang 3MB (9MB/16MB VRAM): VBE virtual height = 2304, `Y_OFFSET` = 0/768/1536; luôn vẽ vào trang kế tiếp trang đang hiển thị, flip sau khi vẽ xong → không nháy hình, không xé hình kể cả khi khung hình rất nhẹ (ngoài rìa map).
- Giới hạn ~33 fps (tối thiểu 3 tick PIT = 30 ms mỗi khung) để đồng bộ nhịp quét màn hình, giảm CPU.
- Font 8×16 bitmap sạch, 95 glyph ASCII 32..126; menu chỉ vẽ lại khi lựa chọn đổi, `keys_press` được xóa khi mở/thoát menu.
- **Render nửa độ phân giải**: scene 3D vẽ vào `fb_half` 512×384 (z-buffer 512×384), sau đó phóng 2× lên trang hiển thị 1024×768 bằng SSE2 (`punpckldq`/`punpckhdq`); HUD, hotbar, crosshair, menu và khối cầm tay vẫn vẽ full-res.
- **Tăng tốc raster**: bảng tra màu `lut_pal` (1.5 MB: 48 hàng palette × 32 tile × 256 texel, 24 vật liệu × 10 shade) để inner loop chỉ còn 1 lệnh `mov eax,[ebp+eax*4]`; edge setup dùng 1 phép chia nghịch đảo + 4 imul/shrd; fast path bỏ clip khi cả 4 đỉnh đã ở trước near plane; fan tam giác dùng con trỏ đỉnh, rasterizer inline trong vòng lặp mặt (không call/pushad).
- **Chunk culling**: mặt khối lưu theo 4096 chunk 8×16×8 (`NCX=32, NCY=4, NCZ=32`), render duyệt từng chunk và loại cả chunk ngoài tầm nhìn/phía sau camera.
- **Chuột IntelliMouse**: PS/2 sample rate 200, gói 4 byte (`mouse_len=4`), đọc nút giữa + wheel 4-bit (wheel-up = +1).
- Hiệu năng trên QEMU TCG (1024×768): spawn ~33 fps (chạm trần 33 fps; trước tối ưu ~6–8 fps), nhìn xuống/nhìn trời ~34 fps.

## Cấu trúc source

| File | Nội dung |
|---|---|
| `boot.asm` | boot sector: nạp kernel qua CHS, A20, GDT, nhảy sang 32-bit |
| `kernel.asm` | entry, main loop, xử lý menu, new_world, BSS |
| `defs.inc` | hằng số dùng chung |
| `data.inc` | dữ liệu tĩnh: bảng góc mặt khối, chuỗi text, màu vật liệu |
| `hw.inc` | VBE mode, IDT/PIC/PIT 100Hz, bàn phím + chuột PS/2, qemu_exit |
| `gfx.inc` | clear framebuffer, vẽ hình chữ nhật, font, text, sin/cos |
| `textures.inc` | palette, fog palette + render LUT (`lut_pal`), sky gradient, sinh texture atlas |
| `world.inc` | get/set block, noise, sinh địa hình + cây, build_faces theo chunk, dirty rebuild, find_spawn |
| `village.inc` | sinh hang + lava (value noise 3D), chọn vị trí làng, dựng nhà/đường/giếng/ruộng |
| `water.inc` | mô phỏng nước chảy: hàng đợi lan/đọng, rút cạn, đánh dấu chunk dirty |
| `render.inc` | camera basis, project, clip, edge setup + rasterize tam giác (macro), chunk culling, pass khối/nước, mặt trời |
| `player.inc` | input, update_camera, vật lý, va chạm, DDA pick, đặt khối |
| `hud.inc` | HUD, hotbar, crosshair, wireframe khối nhắm, viewmodel khối cầm tay, vẽ menu |
| `inventory.inc` | túi đồ E: vẽ panel, kéo-thả slot, bảng creative, con trỏ ảo |
| `mobs.inc` | AI/update mob (đi lang thang, truy đuổi, đánh), đung đưa chân, raycast + combat, vẽ mob kiểu box 3D |
| `font8x16.inc` | dữ liệu font 8×16 (ASCII 32..126, bit 7 = pixel trái) |
| `build.ps1`, `build.bat` | assemble kernel + boot, đóng gói `game.img` |
| `run.bat`, `run_debug.bat` | chạy QEMU với cửa sổ SDL (chuột khóa khi click) |

## Ghi chú kỹ thuật

- Ảnh phẳng: code + `data.inc` + `font8x16.inc` nằm trong `kernel.bin` (`.text`); BSS ở `absolute 0x100000` (không nằm trong file).
- Địa chỉ trong `kernel.lst`: nhãn trong `.text` là offset file (địa chỉ runtime = offset + `0x10000`), nhãn BSS là địa chỉ tuyệt đối.
- Không có bộ nhớ động: mọi buffer (world, face_buf, zbuf, fb_half, tex_atlas, lut_pal…) là BSS tĩnh.
- `_start` bật SSE2 (`CR0.EM=0`, `CR0.MP=1`, `CR4.OSFXSR|OSXMMEXCPT`) trước khi dùng `upscale_half`; upscale cần `fb_half` và trang framebuffer 16-byte aligned.
- Render frame: lưu `lfb_base` (trang hiển thị kế tiếp) vào `rt_lfb_save`, trỏ `lfb_base` sang `fb_half`, chạy clear/zbuf/sun/2 pass/highlight, khôi phục `lfb_base`, gọi `upscale_half`, rồi vẽ held block + HUD full-res.
- Toàn bộ scene/UI là tiếng Anh ASCII 32..126 (font 8×16 trong `font8x16.inc`).
- Triple buffer: VBE virtual height = 2304 (3 trang 768 dòng); `fb_page` = trang đang hiển thị, `lfb_base` luôn trỏ vào trang tiếp theo (không bao giờ là trang đang hiển thị hay trang vừa bị thay); `fb_flip()` ghi `VBE_DISPI_INDEX_Y_OFFSET` = `fb_page*768`, đổi `lfb_base` sang trang kế tiếp và chạm 1 pixel trang đang hiển thị để QEMU vẽ lại; menu chỉ vẽ lại khi lựa chọn đổi.
- Vòng lặp chính: chỉ render khi `ticks - last_ticks >= 3` (PIT 100Hz → tối đa ~33 fps); lúc nhàn (`main_idle`) dùng HLT cho CPU nghỉ.
- Chuột PS/2: đọc đủ delta 9-bit có dấu (byte 1/2 + bit dấu `0x10`/`0x20` trong byte 0), không bỏ packet overflow; độ nhạy 40 đơn vị/góc.
- Nước: khi ở trong nước, Space đặt `vy=2600` nếu đầu còn chìm; khi đầu đã trên mặt nước đặt `vy=7200` (apex ~2.1 block) để trồi lên bờ 1 block.
