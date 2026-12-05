# CyberHand Studio

App PC điều khiển và mô phỏng bàn tay robot CyberHand. Giao diện theo tông app Gesture HW1.
C++17 + Qt 6 (QML, Quick 3D, SerialPort), chạy Windows / Linux.

## Tải bản chạy sẵn (Windows)

GitHub → Releases → **Latest build (main)** → tải `CyberHandStudio-win64.zip`, giải nén, chạy `CyberHandStudio.exe`.

## Cập nhật

App tự kiểm tra bản build mới nhất trên GitHub khi mở (tắt được). Có bản mới → thanh báo phía trên hoặc nút
Cập nhật (thanh icon bên trái, dưới cùng) → **Tải về** → **Khởi động lại & cập nhật**: app đóng (motor về duty 0),
chép file mới đè lên thư mục app rồi tự mở lại. Cấu hình không mất. Nhật ký: `update.log` trong thư mục app.
Thư mục app phải ghi được (đừng giải nén vào Program Files).

## Chức năng

| Khu | Nội dung |
|---|---|
| Bảng trái | Communication (1 cổng / 2 cổng / CAN / WiFi, COM, baud, adapter CAN, địa chỉ module WiFi, giao thức), Control (send rate, speed %, log rate, soft start/stop, giới hạn dòng), Motor (Enable/Disable/Home/Zero/Clear, góc khớp, duty, tốc độ, PID), Poses, Joints (cnt/90°, min/max), Macros, Visual |
| 3D | Bàn tay 6 khớp T2 T1 I M R P, khối đặc = đo được, bóng xanh = đích |
| Status | Driver, mode, homed, vị trí/đích/sai lệch, duty, tốc độ, lỗi DIAG/Quá dòng/KEY, current monitor (actual/peak/ngưỡng) |
| Text | Nạp CSV quỹ đạo, vẽ theo khớp, phát (Once/Loop/Bounce, tốc độ), AI tạo quỹ đạo từ mô tả |
| Timeline | Mỗi khớp một track, clip = đi tới góc đích với easing; kéo/dời/đổi độ dài; lưu JSON, xuất CSV |
| Controller | Map tay cầm (SDL2) → Motion / Position / Pose / Command; thử bằng chuột khi không có tay cầm |
| Stream | Nhận khung góc khớp qua UDP (JSON/CSV), hiệu chuẩn min/max, Mirror tới tay, dạng Bars/Graph |
| Live | Đồ thị log firmware theo thời gian thực |
| Console | Dòng chữ firmware, lệnh đã gửi, ô gửi lệnh có lịch sử |
| CAN monitor | Khung CAN thô (ID, FD/BRS, hex, giải mã), lọc ID, gửi khung tay |
| Tactile | 6 cảm biến PaXini qua MainBoard: Bật / Zero / Tắt, lực tổng, 52 điểm kiểu PXSR, biểu đồ, tô màu đầu ngón 3D |

Mọi thao tác quy về lệnh CLI hiện có của firmware (`e d x o g p t v k H z c s l h`). Xem `docs/PROTOCOL.md`.

## Thử không cần phần cứng

- Linux: `python3 tools/fw_sim.py` in ra `/dev/pts/N` → nhập vào ô COM Port → Connect.
- Windows: cài com0com (cặp COM ảo), `python tools/fw_sim.py --port COM21` (cần `pip install pyserial`), app mở COM20.
- Board MCB 2 MCU: `--g474 U6` và `--g474 U7` (2 tiến trình → app chế độ "2 cổng"), hoặc `--g474 U6 --bridge`
  (fw 0.8, 1 cổng điều khiển cả 6 khớp qua link UART). Cảm biến bo mạch (fw 0.9): `--temp`, `--vbat`, lệnh
  `simtemp <C>` / `simvbat <V>` / `simsht off|on`. Xem docs/PROTOCOL.md.
- WiFi (TCP): `python tools/fw_sim.py --g474 U6 --bridge --tcp 8888`, app: Kết nối → WiFi → `127.0.0.1` : `8888` → Connect.
  Module thật: vào WiFi `CyberHand-XXXX` (mật khẩu `cyberhand`), địa chỉ `192.168.4.1` : `8888`.
- CAN (fw 0.11): `python tools/fw_sim.py --can-udp 7470`, app: Communication → Kết nối → CAN → adapter "Ảo (UDP)" → Connect.
  Adapter thật Waveshare USB-CAN-FD: `ControlCANFD.dll` đã kèm trong bản build.
- CAN qua MainBoard (fw mbtest-0.4): `python tools/fw_sim.py --mb-bridge 8888`, app: CAN → adapter "MainBoard qua WiFi"
  → `127.0.0.1` : `8888` → Connect. Board thật: `192.168.4.1:8888` (hoặc IP router), hoặc "MainBoard qua USB" + cổng COM.
- Tactile (MainBoard mbtest-0.5): `python tools/fw_sim.py --mb-bridge 8888 --px-codes 1,2,3,4,5,6`, app: WiFi `127.0.0.1:8888`
  (hoặc CAN → MainBoard qua WiFi) → mode Tactile → Bật → Zero. Bản đồ 52 điểm: đặt `DP-S2015_taxels52.json` cạnh exe.
- Stream: `python tools/stream_demo.py` rồi vào Stream → Start.

## Build

Windows (MSYS2 UCRT64):

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base,qt6-declarative,qt6-quick3d,qt6-shadertools,qt6-serialport,qt6-svg,SDL2}
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/CyberHandStudio.exe
```

Linux (Ubuntu 24.04): `qt6-base-dev qt6-declarative-dev qt6-quick3d-dev qt6-serialport-dev qt6-svg-dev libsdl2-dev` + các gói `qml6-module-*` tương ứng.

Tham số dòng lệnh: `--port <tên>`, `--baud`, `--mode text|timeline|controller|stream|live|console`, `--play <csv>`, `--run-macro "e;H;@waitfor HOME: 20000;g 45"`, `--config-dir`, `--screenshot <png>`.

## Cấu trúc

```
src/core/   backend C++: SerialLink, LineParser, Telemetry, HandController, Trajectory, Player,
            TimelineModel, StreamServer, GamepadInput, PoseLibrary, MacroRunner, LlmClient, ConfigStore
qml/        giao diện: Theme.qml (bảng màu), Icons.qml, components/, panels/, views/ (3D), modes/
tools/      fw_sim.py (firmware giả lập), stream_demo.py
tests/      unit test lõi (QtTest)
```

Font: Noto Sans (SIL OFL, xem `assets/fonts/OFL.txt`).
