# Trạng thái phát triển

Cập nhật: 2026-12-05

## Đã xong

- Khung app Qt6 Quick, theme theo Gesture HW1 (`qml/Theme.qml`), font Noto Sans.
- Serial + parser log/dòng chữ + console + bảng Status + current monitor.
- Bảng điều khiển (Enable/Disable/Home/Zero/Clear, góc, duty, tốc độ, PID, log rate, duty limit).
- 3D bàn tay 6 khớp bằng khối, bóng đích, xoay camera.
- Quỹ đạo: CSV, Player (Once/Loop/Bounce, tốc độ, soft start/stop), Text mode, Timeline editor.
- Stream UDP (JSON/CSV, hiệu chuẩn, mirror, Bars/Graph), Controller (SDL2 + mô phỏng chuột), AI tạo quỹ đạo.
- Cấu hình dạng profile JSON, poses, macros.
- Firmware giả lập `tools/fw_sim.py`, unit test lõi, CI Windows (GitHub Actions → release "latest").
- Đã thử với fw_sim: home → PID → đồ thị; phát CSV bench; console lỗi/OK; 6 khớp + Stream mirror (`G q1..q6`); tay cầm mô phỏng; AI qua API giả.
- Bảng Status theo "Khớp chính" cả khi log 6 khớp.

### 0.2.0 (tham khảo Gesture HW1)

- Timeline: thư viện clip (Linear: Hold / Ramp up / Ramp down / Move, Wave: Sine / Square / Triangle / Sawtooth, Power: In / Out / In-Out / Out-In, Custom), kéo thả vào làn; Clip Details (Type, Axis, Start/End/Duration, tham số đường cong, công thức, đồ thị); thanh tổng quan; nhân bản (Ctrl+D).
- Manual Control: 6 slider dọc, góc lệnh / đo, dòng từng khớp, Total Current Draw.
- Safety: ngưỡng dòng từng khớp, phản ứng Cảnh báo / Tắt driver / Lùi (RETR) / Giữ, xử lý tại App hoặc Firmware (`I`).
- Calibration: quét 2 chặn cơ khí (H → o +duty tới khi kẹt) hoặc ghi điểm tay, fit tuyến tính + R², Áp dụng → cnt/90° + `j`.
- Stream Input Processing: Handed, Sampling Rate, Filter Frequency, Averaging, Max Velocity, Max Acceleration.
- Đèn trạng thái OFFLINE / IDLE / READY / RUN / FAULT, Data Monitor (mọi field + min/max, bảng khớp), Visual Refresh Rate, Power Sample Rate (`a`).
- Mô hình 3D từ STEP (OpenGrasp-Lite): 33 mesh, ~264k tam giác, động học 4 khâu cho 4 ngón và ngón cái (docs/MODEL3D.md).
- Firmware H562 fw 0.5: `i`, `j`, `I`, `a`, dòng `OVERI:`; đã thử logic trên máy (stub HAL) và fw_sim.

### 0.3.0

- Firmware MCB G474 (fw 0.7-g474): đọc `mcu=` / `keys=` trong ID, tự chọn "Từng khớp", `m <khớp chính>`,
  đẩy `j` (và `I`) cho từng motor của MCU, khóa lệnh 1 khớp khi khớp chính ở MCU kia, khớp MCU kia hiện "chưa kết nối".
  fw_sim `--g474 U6|U7`.

### 0.4.0 — 2 MCU

- Chế độ 2 cổng (U6 + U7 cùng lúc): định tuyến lệnh theo khớp, gộp log thành 6 khớp, console gắn nguồn + lọc + chọn đích,
  `@U7 <lệnh>`, đồng bộ `j`/`I` từng cổng, cổng 2 lưu trong profile, tùy chọn dòng lệnh `--port2`.
- Chế độ 1 cổng qua link UART (fw 0.8-g474): ID `keys=` 6 khớp + `link=U7`, bỏ tiền tố `[U7] `, `LINK: up/lost`, `lk`,
  flt 8 = LINK (chip LINK), khớp MCU kia khóa khi mất link và được đồng bộ lại khi link lên.
- fw_sim `--g474 U6 --bridge` (lệnh `link on|off`). Macro cho phép dòng `@U7 ...`.

### 0.5.0 — cảm biến bo mạch (fw 0.9)

- Ô Board (nhiệt độ, độ ẩm, VBAT, % pin LiPo, tuổi dữ liệu, sparkline 10 phút + vạch ngưỡng), màu cảnh báo / báo động.
- Banner OTEMP / VBAT, khóa Enable kèm lý do, "Đã an toàn — bấm Enable để chạy lại"; `sense` sau ID và nút làm mới.
- Bit flt mới: 4 ESTOP, 8 LINK, 16 OTEMP, 32 VBAT. Event log (Data Monitor). Trục Y phụ trong Live. Ghi CSV.
- fw_sim: temp/rh/vbat, `sense`, OTEMP/VBAT, `simtemp/simvbat/simsht`, `--temp/--vbat`.

### 0.5.1

- T1 = Thumb Rotation, T2 = Thumb Flexion (tên khớp, mô hình 3D, mẫu timeline/CSV, pose Pinch, tay cầm, AI); profile cũ tự đổi tên.
- Disconnect (và thoát app): dừng phát, gửi `D` (G474) hoặc `0` + `d` (bench) tới mọi cổng trước khi đóng.
- Mô phỏng khi đang kết nối: Output tắt (Timeline/Text/Manual/Controller) hoặc Stream không Mirror → 3D chạy theo lệnh,
  bóng xanh = tay thật.

### 0.6.0 — CAN (Waveshare USB-CAN-FD, giao thức CAN v1, fw 0.11)

- Kết nối thứ 3 "CAN" cạnh 1 cổng / 2 cổng: lớp Transport chung cho SerialLink và node CAN.
- CanBus: luồng riêng (thu 1 ms, HOST_HB 100 ms, trạng thái bus 500 ms), ControlCANFD.dll x64 qua QLibrary,
  backend UDP ảo; thống kê khung/s, STATUS mất theo seq, TEC/REC / passive / bus-off.
- POS_ALL ≤ 100 Hz, CMD_TEXT theo MCU của khớp (`m <khớp>` trước), 0x200 cho cả tay, TEXT nhiều khung → [U6]/[U7],
  STATUS → dòng log USB (Telemetry, Board), E-STOP 0x000 (nút ■ + Esc), `i` + `canlog 50` khi kết nối.
- Mode CAN monitor. fw_sim `--can-udp`. Test: giải mã STATUS (thiếu cảm biến), POS_ALL 0x7FFF, TEXT nhiều khung, đếm mất seq,
  cả tay qua bus ảo.
- `ControlCANFD.dll` (x64) kèm sẵn cạnh exe (`third_party/waveshare/`), không còn ô chọn đường dẫn DLL.
- Chưa thử với adapter thật.

### 0.7.0 — tự cập nhật

- Updater: đọc `version.json` trên release "latest" (CI ghi build number, commit, sha256, 40 commit gần nhất),
  so build của app, tải zip (kiểm sha256), giải nén bằng tar của Windows, script PowerShell chờ app đóng → robocopy
  đè thư mục app → mở lại (`--updated` / `--update-failed`, `update.log`). Tự kiểm tra khi mở (QSettings `update/autoCheck`).
- UI: nút Cập nhật (thanh trái), hộp thoại (phiên bản, thay đổi, tiến độ), thanh báo bản mới / kết quả sau khi mở lại.
- CI: `-DCH_BUILD_NUMBER/-DCH_COMMIT`, `tools/make_version_json.py`, bước thử: bản copy tự cài zip mới rồi mở lại.
- Bản tự build (build 0) không tự cập nhật.

### 0.8.0 — WiFi (TCP tới module ESP32-S2 của MainBoard)

- Kết nối thứ 4 "WiFi": TcpLink (TCP client 192.168.4.1:8888, NODELAY, gom byte → dòng, tự nối lại 1 s, timeout 3 s,
  bỏ kết nối khi im lặng quá max(3 s, 5 chu kỳ log)), dùng như 1 cổng COM với giao thức text hiện tại.
- `--wifi host[:port]`, lưu host/port trong profile; fw_sim `--tcp <port>`.
- E-STOP chốt trong firmware: thanh đỏ + Xóa E-STOP, khóa Enable. Thanh duty không bị STATUS kéo lại khi đang kéo.
- Chờ chốt: frame nhị phân chung (header/độ dài/CRC), heartbeat, UDP stream.

### 0.8.1 — WiFi keep-alive

- `ping\n` mỗi 1 s khi không có lệnh khác; byte bất kỳ nhận về reset timeout 3 s; ping/pong ẩn khỏi Console
  (tùy chọn "Hiện ping"), RTT; tùy chọn bật/tắt "Timeout 3 s" (lưu trong profile). Bỏ cách tính im lặng theo log rate.

### 0.9.0 — CAN qua MainBoard (fw mbtest-0.4)

- Chế độ CAN thêm 2 adapter: "MainBoard qua WiFi" (TCP host:8888) và "MainBoard qua USB" (cổng COM của MainBoard).
  MainBoard chuyển khung CAN thành dòng `C <id> <hex>`; phần còn lại của chế độ CAN (định tuyến khớp, STATUS,
  POS_ALL, E-STOP, CAN monitor) giữ nguyên.
- Kết nối: `cb on` → chờ `OK cb on wifi|usb` 1.5 s (fw cũ trả ERR → báo cần mbtest-0.4). HB 0x080 mỗi 100 ms do app phát.
  Ngắt: `D` (0x200) → `cb off` → đóng.
- Giữ kết nối: `ping` khi 1 s chưa nhận gì, 3 s im → mất link → tự nối lại mỗi 2 s tới khi bấm Disconnect
  (đếm "nối lại N lần"). Nối lại xong app gửi lại `i`, `canlog 50`.
- Dòng text của MainBoard (`OK`, `ERR`, `FAULT:`, `CAN:`) hiện trong Console nguồn MB. `@MB <lệnh>` (Console, macro)
  gửi lệnh cho chính MainBoard.
- `--can mb:<host>[:port]`, `--can mb:usb:<COM>`; host/port/cổng lưu trong profile.
- fw_sim `--mb-bridge <port>` (TCP) / `--mb-bridge pty` (USB) giả lập MainBoard + 2 node MCB; `@MB simsilent <s>`,
  `@MB simclose` để thử mất link.

### 0.10.0 — Tactile PaXini (MainBoard mbtest-0.5)

- Mode Tactile: Bật / Zero / Tắt (bấm nút), trạng thái + đếm ngược ready, nhắc zero, 6 ô lực tổng, gán mã → ngón.
- 52 điểm của 1 cảm biến kiểu PXSR (2D nhìn từ trên, màu theo Fz, mũi tên lực cắt, số idx), biểu đồ Fx Fy Fz.
- Đầu ngón mô hình 3D tô màu theo Fz. CSV thêm `S1_fx … S6_fz`.
- Chạy trên cả 3 đường tới MainBoard: USB (1 cổng), WiFi, CAN → MainBoard. Dòng stream ẩn khỏi Console.
- Bản đồ điểm đọc từ file ngoài (dữ liệu của hãng); app tự nội suy khi chỉ có 52 điểm.
- fw_sim: giả lập `px …` + PXS/PXF/PXT/PXT3 trong `--mb-bridge`.
- Chưa thử với board thật (mbtest-0.5 chưa chạy trên board).

## Giả định cần Duc xác nhận

- (đã xác nhận) T1 = xoay ngón cái (Thumb Rotation, opposition), T2 = gập ngón cái (Thumb Flexion).
- Bench H562 map vào khớp Index.
- Hệ số khớp PIP/DIP của mô hình 3D (0.8 / 0.4 so với MCP) chỉ để hiển thị.

## Việc tiếp theo

- Duc build + nạp firmware fw 0.5, thử trên bench H562 thật (COM8): Calibration Start cho Index, Safety = Firmware + Lùi.
- Pin %, LED demo của Gesture: chưa áp dụng (bench không có pin / LED RGB).

- Mesh bàn tay thật từ CAD (glTF) thay khối.
- Firmware MCB: log `q1..q6`, lệnh `g <j> <độ>` / `G ...`, USB CDC.
- Bảng tra count → góc nhiều điểm nếu quan hệ không tuyến tính.
