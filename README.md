# MINECRAFT 3D — PURE x86 ASSEMBLY EDITION

Game voxel 3D kiểu Minecraft viết **100% bằng assembly x86 (NASM, 32-bit protected mode)**.
Không C, không compiler, không file ảnh/texture ngoài — mọi thứ (thế giới, texture pixel-art tĩnh nhúng trong data ASM, palette, bầu trời gradient + mây) đều nằm trong source ASM.
Boot từ đĩa mềm 1.44MB trong QEMU, đồ họa 1024×768 (32bpp, hoặc 24bpp nếu card VGA không có chế độ 32bpp) qua VBE linear framebuffer, renderer software có z-buffer.

## Build & chạy

```bat
build.bat     :: NASM: kernel.asm + boot.asm -> game.img (1.44MB)
run.bat       :: mở cửa sổ QEMU SDL (1024×768); bấm vào cửa sổ để khóa chuột chơi
run_debug.bat :: như trên, kèm log [MC] ... ra console
```

Yêu cầu: NASM (`%LOCALAPPDATA%\bin\NASM\nasm.exe` hoặc trong PATH) và QEMU. `run.bat` tự dò `qemu-system-i386.exe` / `qemu-system-x86_64.exe` trong `C:\Program Files\qemu` rồi tới PATH, và chạy với `-m 128 -vga std` (cần ≥ 64MB RAM vì BSS thế giới ~60MB).
Repo chỉ chứa source; `game.img` được tạo bởi `build.bat`.

**Tương thích VGA**: game chạy được với mọi card VGA của QEMU (`std`, `cirrus`, `vmware`, `qxl`, `virtio`) và cả khi không truyền `-vga`:
- Có Bochs/QEMU std VGA (PCI `1234:1111`): kernel tự lập trình Bochs VBE (`0x1CE/0x1CF`) 1024×768×32 và bật triple buffering 3 trang.
- Card khác (cirrus, vmware, qxl, virtio...): boot sector gọi BIOS INT 10h VBE (`4F01/4F02`) đặt 1024×768×32 (fallback 24bpp cho cirrus) và truyền LFB/pitch/bpp qua bộ nhớ thấp `0x0500`; kernel vẽ thẳng vào LFB (single page), nếu 24bpp thì vẽ vào `fb_shadow` 32bpp rồi `fb_flip` chuyển sang packed 24bpp (B,G,R). Lỗi màn hình đen trên máy khác trước đây là do kernel chỉ biết Bochs VBE và ghi vào LFB mặc định `0xFD000000` khi card không phải std VGA.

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
- **Nước chảy (round 10, kiểu vanilla)**: nguồn id 7 (mực 8) lan ra 7 block: dòng chảy id 31..25 = mực 7..1 (`id = mực + 24`); ô có nước ở trên là cột nước rơi, luôn rơi xuống với mực đầy 7 và chạm đất lại lan tiếp 7 block như nguồn (hỗ trợ lẫn nhau qua "cột rơi" nên không còn rung/rút cạn dưới thác); tự rút dần khi mất nguồn; hàng đợi vòng 65536 ô, ngân sách 48 ô/tick, chỉ rebuild 3 chunk dirty/tick. **Mặt nước cao 8/9 block** ở nguồn và hạ dần theo mực (`wh_own` theo 1/128 block: 14/28/43/57/71/85/100); **từng góc ô nước** tính theo thuật toán `LiquidBlockRenderer` gốc: trung bình có trọng số (nước ≥ 0.8 block nhân 10) của độ cao bản thân + 2 ô kề cạnh + ô chéo (khi góc lõm), lưu delta hạ góc vào `wcor_buf` (4 byte/mặt), khi render trừ đúng delta (1/128 block) vào 4 đỉnh camera-space → mặt nước phẳng ở giữa và dốc mượt ra rìa thay vì các bậc thang vuông; mặt bên crop texture V theo độ hạ cạnh trên; pass nước blend **3/4 màu nước + 1/4 nền** (mask `0xFCFCFC` trước `>>2` để bit không tràn giữa kênh R/G/B).
- **16 mob** (4 zombie, 4 pig, 4 creeper, 4 **skeleton** thù địch): đi lang thang hoặc truy đuổi người chơi trong 12 khối ngang / 4 khối dọc (bật nhảy qua vật cản 1 khối); **tầm đánh cận chiến đúng ~1 block**: chỉ gây −2 HP khi khoảng cách ngang ≤ 1.15 block **và** lệch cao ≤ 1.5 block (đứng trên trụ cao 2 block là không bị với tới, 1 block thì vẫn bị đánh) và dừng áp sát ở 0.95 block nên không còn dính/đè vào người chơi; skeleton đánh −2 HP mỗi 26 tick; tốc độ đi riêng từng loại (zombie 1000, pig 1200, creeper 1000, skeleton 1050); mob chỉ sinh ở mặt đất khô thoáng (không sinh trên lá/gỗ/nước/lava, cần đủ khoảng trống trên đầu), hostile sinh cách người chơi ≥ 12 khối; chân mob đung đưa theo chu kỳ bước đi, mob quay mặt theo hướng đi.
- **Sinh tồn**: người chơi 20 HP (10 trái tim trên HUD), hurt flash + viền đỏ + iframe 14 tick, chết hồi sinh về điểm spawn với đủ máu.
- **4 item dùng được** (id 32..35, icon pixel-art 16×16 vẽ trong hotbar / túi đồ / tay cầm): **APPLE** ăn hồi +6 HP (chỉ tiêu khi HP < 20), **DIAMOND SWORD** cầm tay đánh mob 9 sát thương (thay vì 4), **ENDER PEARL** dịch chuyển 10 block theo hướng nhìn (dừng trước tường, không kẹt vào khối), **BOMB** nổ cầu bán kính ~2.5 block phá khối (trừ bedrock/nước/lava), gây 12 sát thương + knockback cho mob trong bán kính. Dùng bằng R hoặc Chuột phải; item tiêu hao khi dùng thành công, kiếm không bao giờ mất. Đầu game phát sẵn apple, kiếm, pearl, bomb trong ô kho + 1 ô cỏ; bảng creative cuộn thêm được 4 item.
- **Hiệu ứng vỡ khối**: đập khối sinh 18 mảnh vụn màu theo vật liệu khối (biến thiên sáng/tối), kích thước 4..7 px, nảy/rơi có trọng lực + va chạm khối, bị che bởi z-buffer, mờ dần 8 tick cuối rồi tắt; item dùng cũng bắn burst hạt riêng (apple xanh, pearl tím, bomb lửa).
- ~600.000 mặt khối được tô bằng phần mềm (lưu cố định 1024 slot/chunk, tổng `faces_vis`): z-buffer, cắt mặt sau (backface + lateral cull), fog palette theo khoảng cách, bầu trời gradient + mây, mặt trời có quầng, pass nước trong suốt.
- **24 loại khối đặt được + lava** (obsidian, glowstone, băng, đất sét, mossy, gạch đỏ, xanh, bí ngô, bookshelf, lava) với **27 tile texture pixel-art 16×16 kiểu Minecraft classic** (round 7).
- **Texture pixel-art tĩnh (round 7, vẽ lại round 9)**: 27 tile 16×16 (mỗi byte = chỉ số palette gọn `mat*10 + shade 0..9`, nhiều vật liệu trộn trong cùng tile), `build_atlas` chỉ `rep movsd` sang `tex_atlas` lúc boot; bảng `mat_rgb` chỉnh lại theo màu MC classic. Thiết kế (round 9 làm sạch nhiễu hạt/đốm lấm tấm, mảng màu lớn êm hơn): grass_top mảng xanh logic-noise 4/8 px + cụm lá sáng 2 px kèm chân tối, grass_side viền cỏ răng cưa sâu 3–6 px tối dần ở mép, dirt mảng nâu + cục đất tối 3 px + sỏi xám nhỏ, stone mảng xám lớn + vết nứt 2–4 px có viền sáng phía trên, cobble đá Voronoi bo tròn có khe tối + sáng góc trên-trái, sand gợn sóng chéo + hạt sáng đôi, wood_side vân dọc + mắt gỗ, wood_top vòng tuổi + vỏ cây, leaves đốm tối + chùm lá sáng, planks 4 thanh ngang lệch mối, water round 10 xanh lam sáng hơn (`mat 6 = 62,117,228`) gợn sóng mềm ít tương phản kiểu vanilla (shade 4..8), bedrock mảng tương phản, snow trắng mịn + bóng trôi xám lạnh, brick gạch 8×4 so le + mạch vữa xám, gold/diamond khối bevel + vệt sáng chéo, obsidian tím đen loang, glowstone ô lưới vàng + lõi sáng, ice vệt chéo xanh nhạt, clay loang dịu, mossy rêu bám khe đá, wool len dệt ô 2×2, pumpkin sườn dọc + mặt trên múi tỏa tâm + cuống xanh, bookshelf ván sáng + 2 hàng sách nhiều màu (gáy vàng, trang trắng), lava cam lõi vàng + vỏ đỏ sẫm.
- **Chống nhấp nháy texture khi bay (round 9)**: mỗi tile có thêm 2 bản mip nhúng sẵn trong `texmaps.inc` (box-filter 2×2 và 4×4, màu trung bình snap về palette gần nhất cùng vật liệu) ở slot atlas 32..58 và 64..90 (`NTILES 96`); khi chọn tile theo độ sâu camera (`fb_ccz`) mặt gần < 16 block dùng tile gốc, 16–32 block dùng mip1, ≥ 32 block dùng mip2 — chỉ đổi offset LUT, không thêm lệnh trong vòng raster.
- **Đồ họa (round 9)**: bầu trời vẽ động theo hướng nhìn: `sky_lut` 1024 mức (gradient zenith → azure → horizon theo độ cao tia nhìn, horizon giữ đúng `0xB6DCF8`), **mây** là lớp phẳng ở cao độ 96 block: mỗi dòng khung hình tính giao tia với mặt phẳng mây, bước texel tuyến tính, lấy alpha từ `cloud_map` 64×64 tileable (value-noise 2 octave có hash), trôi theo thời gian (`cloud_u/cloud_v`), mờ dần tới 230 block; mây nằm đúng trong thế giới nên không còn dính vào màn hình khi xoay/ngửa. Mặt trời đĩa sáng + corona ấm + quầng halo bậc hai; khung ngắm khối 2 lớp (bóng tối + viền sáng `0xF4FAFF`), crosshair có viền tối, HUD góc trên-trái xếp lại không chồng chữ.
- **Túi đồ (E)**: 36 ô (27 kho + 9 hotbar), bảng creative 24 khối + 4 item hiển thị cuộn được, kéo-thả item, xem trước nhân vật Steve vẽ bằng pixel rects.
- FOV 90° ngang (`FOCAL = 512*65536` full-res / `RENDER_FOCAL = 256*65536` half-res).
- Ngắm khối đang cầm ở góc dưới-phải (viewmodel 3 mặt: trái/phải/trên) vẽ bằng texture + palette LUT y như khối trong thế giới, đổi theo hotbar; cầm item thì vẽ icon pixel-art phóng lớn thay khối. **Round 9**: khối cầm tay nghiêng nhẹ, item phóng lớn 12° kèm các lớp đùn tối phía sau tạo cảm giác khối 3D giống bản gốc; đập khối / dùng item kích hoạt cú quật 18 tick (`swing_t`: xoay + hạ tay rồi trả về), đi bộ có nhún tay nhẹ (`walk_phase`/`bob_amp` tăng dần khi đi, tắt khi đứng/bay).
- Vật lý: trọng lực, nhảy (cao ~1.75 block), va chạm AABB, chạy nhanh, bay, bơi/lặn dưới nước (fog + màu nước đổi khi mắt dưới mặt nước), trồi lên bờ 1 block từ dưới nước.
- Đập/đặt khối bằng raycast DDA (tầm với 6 khối), raycast mob (50 mẫu), wireframe khối đang nhắm, hotbar 9 ô, HUD (FPS, tọa độ, số mặt, tên khối/item + công dụng, mode WALK/FLY/SWIM).
- New World sinh lại địa hình + tìm điểm spawn thoáng (tránh cây trong bán kính 2).
- Triple buffering 3 trang 3MB (9MB/16MB VRAM): VBE virtual height = 2304, `Y_OFFSET` = 0/768/1536; luôn vẽ vào trang kế tiếp trang đang hiển thị, flip sau khi vẽ xong → không nháy hình, không xé hình kể cả khi khung hình rất nhẹ (ngoài rìa map).
- Giới hạn ~50 fps (tối thiểu 2 tick PIT = 20 ms mỗi khung) để đồng bộ nhịp quét màn hình, giảm CPU.
- Font 8×16 bitmap sạch, 95 glyph ASCII 32..126; menu chỉ vẽ lại khi lựa chọn đổi, `keys_press` được xóa khi mở/thoát menu.
- **Render nửa độ phân giải**: scene 3D vẽ vào `fb_half` 512×384 (z-buffer 512×384), sau đó phóng 2× lên trang hiển thị 1024×768 bằng SSE2 (`punpckldq`/`punpckhdq`); particle (kiểm tra z-buffer), HUD, hotbar, crosshair, menu và khối cầm tay vẫn vẽ full-res.
- **Tăng tốc raster (round 8)**: bảng tra màu `lut_pal` (round 9: 4.5 MB = 48 hàng palette × 96 slot tile × 256 texel, gồm tile gốc + mip1 + mip2) để inner loop chỉ còn 1 lệnh `mov eax,[ebp+eax*4]`; z-buffer lưu `iz8 = 2^40/z` (16.16 + 8 bit lẻ) tính bằng 1 phép chia trong `PROJ_VERT`; fast path bỏ clip khi cả 4 đỉnh đã ở trước near plane; fan tam giác dùng con trỏ đỉnh, rasterizer inline trong vòng lặp mặt (không call/pushad); **edge walker SSE2**: trạng thái 2 cạnh (x, iz, u, v) đóng gói trong `xmm4/xmm5`, mỗi dòng chỉ `paddd` theo bước dốc `xmm6/xmm7`; dốc ngang affine tính 1 lần cho cả mặt; **danh sách mặt nước** `wlist` (thu trong pass khối, pass nước chỉ duyệt danh sách); **bảng góc mặt** dựng 1 lần/khung (`face_ctor_tab`); backface test trực tiếp bằng mặt phẳng (mắt phải ở phía ngoài mặt) trước khi tính tâm; cull theo trục F (xa/gần) trước 2 phép dot R/U; chunk bị loại theo F trước khi tính R/U; `render_mobs` tính trước tâm + nửa trục hộp theo camera basis (18 imul/hộp) và đường trung bình z nhanh; dirty rebuild quay vòng (`rebuild_dirty_step`); `glyph_blit` fast path scale 1/2.
- **Ổn định hình ảnh (round 8)**: sửa hẳn lỗi "nhìn xuyên map / mảnh thủy tinh vỡ" khi đi loanh quanh: thứ tự cạnh trong `SCAN_SEG` có tie-break theo độ dốc (không còn span đảo/âm khi 2 cạnh giao nhau tại đỉnh hoặc dốc bằng nhau), z-buffer 8 bit lẻ + clamp tọa độ màn hình hết tranh chấp depth ở xa; kiểm chứng 24 pose ngẫu nhiên quanh map: 0 lỗ thủng bầu trời.
- **Chunk culling**: mặt khối lưu theo 4096 chunk 8×16×8 (`NCX=32, NCY=4, NCZ=32`), render duyệt từng chunk và loại cả chunk ngoài tầm nhìn/phía sau camera.
- **Chuột IntelliMouse**: PS/2 sample rate 200, gói 4 byte (`mouse_len=4`), đọc nút giữa + wheel 4-bit (wheel-up = +1).
- Hiệu năng trên QEMU TCG (1024×768, trần 50 fps, round 9): spawn ~29 fps, nhìn trời ~48 fps, nhìn xuống ~28 fps, nhìn mặt đất thấp ~23 fps, nhìn mặt nước ~25 fps (trước tối ưu round 8 ~6–8 fps).

## Cấu trúc source

| File | Nội dung |
|---|---|
| `boot.asm` | boot sector: nạp kernel qua CHS, đặt chế độ VBE 1024×768 qua BIOS INT 10h (32bpp, fallback 24bpp) cho card VGA không phải Bochs, ghi kết quả vào `0x0500`, A20, GDT, nhảy sang 32-bit |
| `kernel.asm` | entry, main loop, xử lý menu, new_world, BSS |
| `defs.inc` | hằng số dùng chung (khối, item, particle, mob, giao diện) |
| `data.inc` | dữ liệu tĩnh: bảng góc mặt khối, chuỗi text, màu vật liệu `mat_rgb` (palette classic), `inv_init`, `inv_pal_ids`, icon pixel-art 16×16 của item (`item_icons`/`item_pal`), bảng tốc độ/aggr/chiều cao mob; `%include texmaps.inc` |
| `texmaps.inc` | 96 slot atlas 16×16 tĩnh (96 × 256 byte; slot 0..26 tile gốc, 32..58 mip1 box-filter 2×2, 64..90 mip2 4×4, còn lại 0), mỗi byte = `mat*10 + shade`; nguồn của `tex_atlas` |
| `hw.inc` | video init (PCI scan Bochs `1234:1111` + Bochs VBE triple buffer, hoặc fallback VBE từ boot: single page 32bpp / `fb_shadow`→24bpp), `fb_flip`, IDT/PIC/PIT 100Hz, bàn phím + chuột PS/2, qemu_exit |
| `gfx.inc` | clear framebuffer, vẽ hình chữ nhật, font, text, sin/cos, icon tile từ atlas |
| `textures.inc` | palette, fog palette + render LUT (`lut_pal`), `build_atlas` copy 96 slot từ `tex_maps` sang `tex_atlas` |
| `sky.inc` | round 9: `build_sky_lut` (gradient theo độ cao tia nhìn) + `build_cloud_map` (mây 64×64 tileable) + `clear_sky` (vẽ gradient + lớp mây phẳng ray/plane mỗi dòng, cuộn theo giờ) |
| `world.inc` | get/set block, noise, sinh địa hình + cây, build_faces theo chunk, dirty rebuild, find_spawn |
| `village.inc` | sinh hang + lava (value noise 3D), chọn vị trí làng, dựng nhà/đường/giếng/ruộng |
| `water.inc` | mô phỏng nước chảy round 10: 7 mực (id 25..31), cột rơi đầy mực, lan 7 block, rút cạn, đánh dấu chunk dirty |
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
- Texture (round 9): `tex_atlas` 24 KB = 96 slot × 256 byte nhận nguyên bảng `tex_maps` (`texmaps.inc`: 27 tile gốc + 27 mip1 + 27 mip2, slot trống = 0) — icon item/hotbar vẫn vẽ từ `item_icons`/`item_pal` riêng. `lut_pal` (4.5 MB) tra `mat*10+shade` → RGB (24 vật liệu × 10 mức sáng; `mat_rgb` là màu palette classic) cho cả 96 slot; render chọn mip bằng độ sâu camera (`MIP1_Z = 16`, `MIP2_Z = 32` block).
- `_start` bật SSE2 (`CR0.EM=0`, `CR0.MP=1`, `CR4.OSFXSR|OSXMMEXCPT`) trước khi dùng `upscale_half`; upscale cần `fb_half` và trang framebuffer 16-byte aligned.
- Render frame: lưu `lfb_base` (trang hiển thị kế tiếp) vào `rt_lfb_save`, trỏ `lfb_base` sang `fb_half`, chạy clear_sky/zbuf/sun/2 pass/highlight, khôi phục `lfb_base`, gọi `upscale_half`, `particles_draw`, rồi vẽ held block/item + HUD full-res.
- Bầu trời (round 9): `build_sky_lut` dựng 1024 mức gradient (zenith `0x2C62C8` → azure `0x5C98E6` tại 0.35 → horizon `0xB6DCF8`) theo độ cao tia nhìn, không phụ thuộc pitch; `build_cloud_map` dựng 64×64 alpha mây tileable (value-noise 2 octave, hash theo ô). `clear_sky` với mỗi dòng: tra màu gradient, rồi nếu tia cắt mặt phẳng mây `CLOUD_Y=96` trong tầm `CLOUD_DMAX=230` thì tính tọa độ texel ở điểm cắt, bước texel tuyến tính `cs_du/cs_dv` cho cả dòng, alpha lấy từ `cloud_map` + bảng `cs_lut` (mờ dần theo khoảng cách) rồi blend màu mây `0xF2F8FF`. Mặt trời là 3 vòng: đĩa 12 px, corona ấm tới bán kính 37, halo bậc hai tới bán kính 62.
- Toàn bộ scene/UI là tiếng Anh ASCII 32..126 (font 8×16 trong `font8x16.inc`).
- Triple buffer: VBE virtual height = 2304 (3 trang 768 dòng); `fb_page` = trang đang hiển thị, `lfb_base` luôn trỏ vào trang tiếp theo (không bao giờ là trang đang hiển thị hay trang vừa bị thay); `fb_flip()` ghi `VBE_DISPI_INDEX_Y_OFFSET` = `fb_page*768`, đổi `lfb_base` sang trang kế tiếp và chạm 1 pixel trang đang hiển thị để QEMU vẽ lại; menu chỉ vẽ lại khi lựa chọn đổi. Khi không có Bochs VGA (`fb_pages=1`): không triple buffer, `fb_flip()` chỉ chuyển `fb_shadow`→LFB nếu 24bpp. `fb_shadow` thêm 3MB BSS nên cần RAM ≥ 64MB (`-m 128` trong `run.bat`).
- Vòng lặp chính: chỉ render khi `ticks - last_ticks >= 2` (PIT 100Hz → tối đa ~50 fps); lúc nhàn (`main_idle`) dùng HLT cho CPU nghỉ.
- Z-buffer (round 8): `zbuf` lưu `iz8 = 2^40 / z` (số nguyên 32-bit, càng gần càng lớn) thay cho float; so sánh `jle` có dấu; `NEAR_Z=10485` → `iz8` tối đa ≈ 104.86M < 2^27. `SCAN_SEG` bước dòng bằng XMM (`xmm4/5` = e1/e2 `(x, iz, u, v)`, `xmm6/7` = bước dốc), span rộng clamp `CLAMP_SX`.
- Chuột PS/2: đọc đủ delta 9-bit có dấu (byte 1/2 + bit dấu `0x10`/`0x20` trong byte 0), không bỏ packet overflow; độ nhạy 40 đơn vị/góc.
- Nước: khi ở trong nước, Space đặt `vy=2600` nếu đầu còn chìm; khi đầu đã trên mặt nước đặt `vy=7200` (apex ~2.1 block) để trồi lên bờ 1 block.
- Nước (round 10): `wh_get` trả độ cao theo 1/128 block (không khí 0, khối rắn −1, dòng mực k → `wh_own[k−1]`, nguồn 114, có nước ở trên → 128); `wh_add` cho trọng số 10 khi độ cao ≥ 103; `wh_corner_calc` lấy trung bình 3–4 ô (bản thân + 2 cạnh + chéo khi lõm), `water_corners` tính 4 góc NW/SW/SE/NE + delta `128−h`; `EMIT_FACE` ghi delta vào `wcor_buf[face]` (2 byte đầu cho mặt bên, 4 byte cho mặt trên); pass nước hạ đỉnh theo `cam_uy`/`cam_fy` (`delta*axis >> 7`, đổi dấu) và crop V mặt bên. Blend nước 3/4: `kết quả = nền/4 + W − W/4` theo từng kênh (mask `0xFCFCFC` trước `>>2` để không tràn bit giữa các kênh trong dword `0x00RRGGBB`). `water_tick`: ô có nước ở trên được coi là cột rơi đầy mực (hỗ trợ ngang mức 8 như nguồn), rơi luôn ghi id 31, chạm đất lan 7 block.
