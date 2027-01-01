# MINECRAFT 3D — PURE x86 ASSEMBLY EDITION

Game voxel 3D kiểu Minecraft viết **100% bằng assembly x86 (NASM, 32-bit protected mode)**.
Không C, không compiler, không file ảnh/texture ngoài — mọi thứ (thế giới, texture pixel-art tĩnh nhúng trong data ASM, palette, bầu trời gradient + mây) đều nằm trong source ASM.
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
| Chuột phải | đặt khối đang chọn từ hotbar (vào ô kề mặt đang nhắm); đặt nước (id 7) sẽ chảy lan + rơi xuống; cầm item: dùng item (ăn apple / ném pearl / nổ bomb) |
| R | dùng item đang cầm (giống Chuột phải với item): APPLE hồi +6 HP, ENDER PEARL dịch chuyển 10 block tới trước, BOMB nổ phá khối + sát thương mob; kiếm (SWORD) chỉ cần cầm để đánh 9 sát thương |
| E | mở/đóng túi đồ: 36 ô (27 kho + 9 hotbar), bảng creative 24 khối + 4 item cuộn được, nhân vật Steve, kéo-thả bằng con trỏ ảo |
| Cuộn chuột | đổi ô hotbar (khi đang chơi) / cuộn bảng khối creative (khi mở túi đồ) |
| 1 – 9 | chọn khối trên hotbar |
| ESC | menu tạm dừng: Resume / New World / Quit (mũi tên hoặc W/S, xác nhận bằng Enter/Space, ESC để thoát) |
| F5 | đóng băng khung hình (photo mode), bấm lại để chạy tiếp |

## Tính năng

- Thế giới voxel **256×256×64** (4.194.304 khối): núi, đồi, đồng cỏ, nhiều hồ/biển (nước trong một phần), bãi cát, rừng cây, quặng (gold/diamond + ore gen theo cột), bedrock.
- **Làng**: tự chọn vị trí đất khô gần giữa map, san phẳng bán kính 19, đường đá 3 ô hình chữ thập, 4 nhà (nền ván, tường ván, cột + diềm gỗ, cửa 2 ô, cửa sổ glowstone, mái gạch 2 lớp, bookshelf trong nhà), giếng nước 3×3 có mái, ruộng 9×5 (viền gỗ, mương nước, luống đất + cây trồng).
- **Hang + lava dưới lòng đất**: carve bằng value-noise 3D lưới 32×9×32 (chỉ khoét đá, chừa trần ≥5 khối dưới đáy biển, cách mặt ≥6 khối); hang ở y ≤ 7 tự đầy **lava** (id 24, gây sát thương khi chạm).
- **Nước chảy**: nguồn id 7 lan sang ô kề thành dòng cấp 2 (`26`) rồi cấp 1 (`25`), rơi xuống thành cột (`27`), tự rút khi mất nguồn; hàng đợi vòng 32768 ô, ngân sách 48 ô/tick, chỉ rebuild các chunk bị ảnh hưởng.
- **16 mob** (4 zombie, 4 pig, 4 creeper, 4 **skeleton** thù địch): đi lang thang hoặc truy đuổi người chơi trong 12 khối ngang / 4 khối dọc (bật nhảy qua vật cản 1 khối); **tầm đánh cận chiến đúng ~1 block**: chỉ gây −2 HP khi khoảng cách ngang ≤ 1.15 block **và** lệch cao ≤ 1.5 block (đứng trên trụ cao 2 block là không bị với tới, 1 block thì vẫn bị đánh) và dừng áp sát ở 0.95 block nên không còn dính/đè vào người chơi; skeleton đánh −2 HP mỗi 26 tick; tốc độ đi riêng từng loại (zombie 1000, pig 1200, creeper 1000, skeleton 1050); mob chỉ sinh ở mặt đất khô thoáng (không sinh trên lá/gỗ/nước/lava, cần đủ khoảng trống trên đầu), hostile sinh cách người chơi ≥ 12 khối; chân mob đung đưa theo chu kỳ bước đi, mob quay mặt theo hướng đi.
- **Sinh tồn**: người chơi 20 HP (10 trái tim trên HUD), hurt flash + viền đỏ + iframe 14 tick, chết hồi sinh về điểm spawn với đủ máu.
- **4 item dùng được** (id 28..31, icon pixel-art 16×16 vẽ trong hotbar / túi đồ / tay cầm): **APPLE** ăn hồi +6 HP (chỉ tiêu khi HP < 20), **DIAMOND SWORD** cầm tay đánh mob 9 sát thương (thay vì 4), **ENDER PEARL** dịch chuyển 10 block theo hướng nhìn (dừng trước tường, không kẹt vào khối), **BOMB** nổ cầu bán kính ~2.5 block phá khối (trừ bedrock/nước/lava), gây 12 sát thương + knockback cho mob trong bán kính. Dùng bằng R hoặc Chuột phải; item tiêu hao khi dùng thành công, kiếm không bao giờ mất. Đầu game phát sẵn apple, kiếm, pearl, bomb trong ô kho + 1 ô cỏ; bảng creative cuộn thêm được 4 item.
- **Hiệu ứng vỡ khối**: đập khối sinh 18 mảnh vụn màu theo vật liệu khối (biến thiên sáng/tối), kích thước 4..7 px, nảy/rơi có trọng lực + va chạm khối, bị che bởi z-buffer, mờ dần 8 tick cuối rồi tắt; item dùng cũng bắn burst hạt riêng (apple xanh, pearl tím, bomb lửa).
- ~600.000 mặt khối được tô bằng phần mềm (lưu cố định 1024 slot/chunk, tổng `faces_vis`): z-buffer, cắt mặt sau (backface + lateral cull), fog palette theo khoảng cách, bầu trời gradient + mây, mặt trời có quầng, pass nước trong suốt.
- **24 loại khối đặt được + lava** (obsidian, glowstone, băng, đất sét, mossy, gạch đỏ, xanh, bí ngô, bookshelf, lava) với **27 tile texture pixel-art 16×16 kiểu Minecraft classic** (round 7).
- **Texture pixel-art tĩnh (round 7)**: 27 tile 16×16 = 6.912 byte nhúng trong `texmaps.inc` (mỗi byte = chỉ số palette gọn `mat*10 + shade 0..9`, nhiều vật liệu trộn trong cùng tile), `build_atlas` chỉ `rep movsd` sang `tex_atlas` lúc boot; bảng `mat_rgb` chỉnh lại theo màu MC classic. Thiết kế: grass_top mảng xanh + túm lá, grass_side viền cỏ răng cưa sâu 3–6 px, dirt sỏi nâu, stone vân xám + vết nứt, cobble đá Voronoi bo tròn có khe tối + sáng góc trên-trái, sand hạt mịn, wood_side vân dọc + mắt gỗ, wood_top vòng tuổi + vỏ cây, leaves đốm tối + chùm lá sáng, planks 4 thanh ngang lệch mối, water gợn sóng ngang + glint, bedrock mảng tương phản, snow trắng mịn, brick gạch 8×4 so le + mạch vữa xám, gold/diamond khối bevel + vệt sáng chéo, obsidian tím đen loang, glowstone ô lưới vàng + lõi sáng, ice vệt chéo xanh nhạt, clay loang dịu, mossy rêu bám khe đá, wool len dệt chéo, pumpkin sườn dọc + mặt trên múi tỏa tâm + cuống xanh, bookshelf ván sáng + 2 hàng sách nhiều màu (gáy vàng, trang trắng), lava cam lõi vàng + vỏ đỏ sẫm.
- **Đồ họa (round 6)**: ảnh bầu trời 512×384 dựng sẵn lúc boot (gradient 3 điểm zenith → azure → horizon + mây 2 octave value-noise có dải mây mờ dần, blit bằng 1 lệnh `rep movsd` mỗi khung); mặt trời đĩa sáng + corona ấm + quầng halo bậc hai; khung ngắm khối 2 lớp (bóng tối + viền sáng `0xF4FAFF`), crosshair có viền tối tương phản, HUD góc trên-trái xếp lại không chồng chữ.
- **Túi đồ (E)**: 36 ô (27 kho + 9 hotbar), bảng creative 24 khối + 4 item hiển thị cuộn được, kéo-thả item, xem trước nhân vật Steve vẽ bằng pixel rects.
- FOV 90° ngang (`FOCAL = 512*65536` full-res / `RENDER_FOCAL = 256*65536` half-res).
- Ngắm khối đang cầm ở góc dưới-phải (viewmodel 3 mặt: trái/phải/trên) vẽ bằng texture + palette LUT y như khối trong thế giới, đổi theo hotbar; cầm item thì vẽ icon pixel-art phóng lớn thay khối.
- Vật lý: trọng lực, nhảy (cao ~1.75 block), va chạm AABB, chạy nhanh, bay, bơi/lặn dưới nước (fog + màu nước đổi khi mắt dưới mặt nước), trồi lên bờ 1 block từ dưới nước.
- Đập/đặt khối bằng raycast DDA (tầm với 6 khối), raycast mob (50 mẫu), wireframe khối đang nhắm, hotbar 9 ô, HUD (FPS, tọa độ, số mặt, tên khối/item + công dụng, mode WALK/FLY/SWIM).
- New World sinh lại địa hình + tìm điểm spawn thoáng (tránh cây trong bán kính 2).
- Triple buffering 3 trang 3MB (9MB/16MB VRAM): VBE virtual height = 2304, `Y_OFFSET` = 0/768/1536; luôn vẽ vào trang kế tiếp trang đang hiển thị, flip sau khi vẽ xong → không nháy hình, không xé hình kể cả khi khung hình rất nhẹ (ngoài rìa map).
- Giới hạn ~50 fps (tối thiểu 2 tick PIT = 20 ms mỗi khung) để đồng bộ nhịp quét màn hình, giảm CPU.
- Font 8×16 bitmap sạch, 95 glyph ASCII 32..126; menu chỉ vẽ lại khi lựa chọn đổi, `keys_press` được xóa khi mở/thoát menu.
- **Render nửa độ phân giải**: scene 3D vẽ vào `fb_half` 512×384 (z-buffer 512×384), sau đó phóng 2× lên trang hiển thị 1024×768 bằng SSE2 (`punpckldq`/`punpckhdq`); particle (kiểm tra z-buffer), HUD, hotbar, crosshair, menu và khối cầm tay vẫn vẽ full-res.
- **Tăng tốc raster (round 8)**: bảng tra màu `lut_pal` (1.5 MB: 48 hàng palette × 32 tile × 256 texel, 24 vật liệu × 10 shade) để inner loop chỉ còn 1 lệnh `mov eax,[ebp+eax*4]`; z-buffer lưu `iz8 = 2^40/z` (16.16 + 8 bit lẻ) tính bằng 1 phép chia trong `PROJ_VERT`; fast path bỏ clip khi cả 4 đỉnh đã ở trước near plane; fan tam giác dùng con trỏ đỉnh, rasterizer inline trong vòng lặp mặt (không call/pushad); **edge walker SSE2**: trạng thái 2 cạnh (x, iz, u, v) đóng gói trong `xmm4/xmm5`, mỗi dòng chỉ `paddd` theo bước dốc `xmm6/xmm7`; dốc ngang affine tính 1 lần cho cả mặt; **danh sách mặt nước** `wlist` (thu trong pass khối, pass nước chỉ duyệt danh sách); **bảng góc mặt** dựng 1 lần/khung (`face_ctor_tab`); backface test trực tiếp bằng mặt phẳng (mắt phải ở phía ngoài mặt) trước khi tính tâm; cull theo trục F (xa/gần) trước 2 phép dot R/U; chunk bị loại theo F trước khi tính R/U; `render_mobs` tính trước tâm + nửa trục hộp theo camera basis (18 imul/hộp) và đường trung bình z nhanh; dirty rebuild quay vòng (`rebuild_dirty_step`); `glyph_blit` fast path scale 1/2.
- **Ổn định hình ảnh (round 8)**: sửa hẳn lỗi "nhìn xuyên map / mảnh thủy tinh vỡ" khi đi loanh quanh: thứ tự cạnh trong `SCAN_SEG` có tie-break theo độ dốc (không còn span đảo/âm khi 2 cạnh giao nhau tại đỉnh hoặc dốc bằng nhau), z-buffer 8 bit lẻ + clamp tọa độ màn hình hết tranh chấp depth ở xa; kiểm chứng 24 pose ngẫu nhiên quanh map: 0 lỗ thủng bầu trời.
- **Chunk culling**: mặt khối lưu theo 4096 chunk 8×16×8 (`NCX=32, NCY=4, NCZ=32`), render duyệt từng chunk và loại cả chunk ngoài tầm nhìn/phía sau camera.
- **Chuột IntelliMouse**: PS/2 sample rate 200, gói 4 byte (`mouse_len=4`), đọc nút giữa + wheel 4-bit (wheel-up = +1).
- Hiệu năng trên QEMU TCG (1024×768, trần 50 fps): spawn ~30 fps, nhìn trời ~45–48 fps, nhìn xuống ~27 fps, nhìn mặt đất thấp ~23 fps, nhìn mặt nước ~26 fps (trước tối ưu ~6–8 fps).

## Cấu trúc source

| File | Nội dung |
|---|---|
| `boot.asm` | boot sector: nạp kernel qua CHS, A20, GDT, nhảy sang 32-bit |
| `kernel.asm` | entry, main loop, xử lý menu, new_world, BSS |
| `defs.inc` | hằng số dùng chung (khối, item, particle, mob, giao diện) |
| `data.inc` | dữ liệu tĩnh: bảng góc mặt khối, chuỗi text, màu vật liệu `mat_rgb` (palette classic), `inv_init`, `inv_pal_ids`, icon pixel-art 16×16 của item (`item_icons`/`item_pal`), bảng tốc độ/aggr/chiều cao mob; `%include texmaps.inc` |
| `texmaps.inc` | 27 texture tile 16×16 pixel-art tĩnh (27 × 256 byte, mỗi byte = `mat*10 + shade`), nguồn của `tex_atlas` |
| `hw.inc` | VBE mode, IDT/PIC/PIT 100Hz, bàn phím + chuột PS/2, qemu_exit |
| `gfx.inc` | clear framebuffer/clear_sky (blit `sky_img`), vẽ hình chữ nhật, font, text, sin/cos |
| `textures.inc` | palette, fog palette + render LUT (`lut_pal`), `build_atlas` copy 27 tile từ `tex_maps` sang `tex_atlas` |
| `sky.inc` | dựng ảnh bầu trời 512×384 dựng sẵn: gradient 3 điểm + mây value-noise 2 octave (dải mây mờ dần) |
| `world.inc` | get/set block, noise, sinh địa hình + cây, build_faces theo chunk, dirty rebuild, find_spawn |
| `village.inc` | sinh hang + lava (value noise 3D), chọn vị trí làng, dựng nhà/đường/giếng/ruộng |
| `water.inc` | mô phỏng nước chảy: hàng đợi lan/đọng, rút cạn, đánh dấu chunk dirty |
| `render.inc` | camera basis, project, clip, edge setup + rasterize tam giác (macro), chunk culling, pass khối/nước, mặt trời (đĩa + corona + halo) |
| `particles.inc` | hệ hạt 96 slot: mảnh vỡ khối (`spawn_break_particles`), burst item (`spawn_burst`), vật lý rơi/nảy, vẽ full-res có kiểm tra z-buffer |
| `items.inc` | item dùng được: `use_item` (apple hồi máu, pearl dịch chuyển, bomb nổ phá khối + sát thương mob), `consume_held`, vẽ icon pixel-art (`draw_item_icon`) |
| `player.inc` | input (kể cả R dùng item), update_camera, vật lý, va chạm, DDA pick, đặt khối |
| `hud.inc` | HUD, hotbar (icon khối/item), crosshair có viền, wireframe 2 lớp, viewmodel khối/item cầm tay, vẽ menu |
| `inventory.inc` | túi đồ E: vẽ panel, kéo-thả slot, bảng creative (24 khối + 4 item), con trỏ ảo |
| `mobs.inc` | AI/update mob (đi lang thang, truy đuổi 12×4 khối, dừng cách ~0.95 block, đánh khi ngang ≤ 1.15 + cao ≤ 1.5 block), sinh mob trên đất khô thoáng, tốc độ theo loại, đung đưa chân, raycast + combat, vẽ mob kiểu box 3D |
| `font8x16.inc` | dữ liệu font 8×16 (ASCII 32..126, bit 7 = pixel trái) |
| `build.ps1`, `build.bat` | assemble kernel + boot, đóng gói `game.img` |
| `run.bat`, `run_debug.bat` | chạy QEMU với cửa sổ SDL (chuột khóa khi click) |

## Ghi chú kỹ thuật

- Ảnh phẳng: code + `data.inc` + `font8x16.inc` nằm trong `kernel.bin` (`.text`); BSS ở `absolute 0x100000` (không nằm trong file).
- Địa chỉ trong `kernel.lst`: nhãn trong `.text` là offset file (địa chỉ runtime = offset + `0x10000`), nhãn BSS là địa chỉ tuyệt đối.
- Không có bộ nhớ động: mọi buffer (world, face_buf, zbuf, fb_half, tex_atlas, lut_pal…) là BSS tĩnh.
- Texture: `tex_atlas` (8 KB = 32 tile × 256 byte) nhận 27 tile block từ `tex_maps` (`texmaps.inc`, mỗi byte = chỉ số palette gọn `mat*10 + shade`), 5 slot 27..31 để 0 — icon item/hotbar vẽ từ `item_icons`/`item_pal` riêng. `lut_pal` tra `mat*10+shade` → RGB (24 vật liệu × 10 mức sáng; `mat_rgb` là màu palette classic).
- `_start` bật SSE2 (`CR0.EM=0`, `CR0.MP=1`, `CR4.OSFXSR|OSXMMEXCPT`) trước khi dùng `upscale_half`; upscale cần `fb_half` và trang framebuffer 16-byte aligned.
- Render frame: lưu `lfb_base` (trang hiển thị kế tiếp) vào `rt_lfb_save`, trỏ `lfb_base` sang `fb_half`, chạy clear_sky (blit `sky_img`)/zbuf/sun/2 pass/highlight, khôi phục `lfb_base`, gọi `upscale_half`, `particles_draw`, rồi vẽ held block/item + HUD full-res.
- Bầu trời: `build_sky_img` chạy 1 lần lúc boot, điền `sky_img` 512×384 (786 KB trong BSS) bằng gradient 3 điểm + mây 2 octave value-noise (lưới 32×16 và 16×8, hòa 3:1), dải mây mờ dần ở mép trên/dưới; mỗi khung `clear_sky` chỉ `rep movsd` toàn ảnh. Mặt trời là 3 vòng: đĩa 12 px, corona ấm tới bán kính 37, halo bậc hai (bình phương khoảng cách) tới bán kính 62.
- Toàn bộ scene/UI là tiếng Anh ASCII 32..126 (font 8×16 trong `font8x16.inc`).
- Triple buffer: VBE virtual height = 2304 (3 trang 768 dòng); `fb_page` = trang đang hiển thị, `lfb_base` luôn trỏ vào trang tiếp theo (không bao giờ là trang đang hiển thị hay trang vừa bị thay); `fb_flip()` ghi `VBE_DISPI_INDEX_Y_OFFSET` = `fb_page*768`, đổi `lfb_base` sang trang kế tiếp và chạm 1 pixel trang đang hiển thị để QEMU vẽ lại; menu chỉ vẽ lại khi lựa chọn đổi.
- Vòng lặp chính: chỉ render khi `ticks - last_ticks >= 2` (PIT 100Hz → tối đa ~50 fps); lúc nhàn (`main_idle`) dùng HLT cho CPU nghỉ.
- Z-buffer (round 8): `zbuf` lưu `iz8 = 2^40 / z` (số nguyên 32-bit, càng gần càng lớn) thay cho float; so sánh `jle` có dấu; `NEAR_Z=10485` → `iz8` tối đa ≈ 104.86M < 2^27. `SCAN_SEG` bước dòng bằng XMM (`xmm4/5` = e1/e2 `(x, iz, u, v)`, `xmm6/7` = bước dốc), span rộng clamp `CLAMP_SX`.
- Chuột PS/2: đọc đủ delta 9-bit có dấu (byte 1/2 + bit dấu `0x10`/`0x20` trong byte 0), không bỏ packet overflow; độ nhạy 40 đơn vị/góc.
- Nước: khi ở trong nước, Space đặt `vy=2600` nếu đầu còn chìm; khi đầu đã trên mặt nước đặt `vy=7200` (apex ~2.1 block) để trồi lên bờ 1 block.
