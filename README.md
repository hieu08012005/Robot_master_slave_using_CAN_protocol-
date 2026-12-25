# Robot Master–Slave 6 DOF qua CAN

Điều khiển robot 6 bậc tự do và kẹp từ tay Master có 7 encoder AS5600. Ứng dụng Windows hỗ trợ theo encoder, thử từng khớp, ghi/phát quỹ đạo, camera USB và xem tư thế Slave bằng mô hình 3D.

## Kiến trúc

```mermaid
flowchart LR
    E["7 AS5600"] ---|I²C| M["ESP32-S3 Master"]
    M ---|USB UART| PM["Laptop Master"]
    PM ---|UDP qua Tailscale| PS["Laptop Slave"]
    PS ---|USB UART| N["Nano A · cầu CAN"]
    N ---|SPI| CA["MCP2515 A"]
    CA ---|CAN 125 kbit/s| CB["MCP2515 B"]
    CB ---|SPI| U["Uno B · điều khiển góc"]
    U ---|I²C và OE| P["PCA9685"]
    P -->|PWM| S["8 servo"]
```

Chế độ **Internet** dùng hai laptop theo sơ đồ. Chế độ **Local** dùng một laptop và nối CAN trực tiếp từ ESP32-S3 đến Uno B qua module CAN và mạch chuyển mức SPI phù hợp.

## Cài và chạy

**Yêu cầu.** Windows 10/11, Python 3.10 64-bit để chạy từ mã nguồn, Arduino IDE để nạp firmware. Chế độ Internet cần Tailscale trên cả hai laptop.

```powershell
py -3.10 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe main.py
```

| Board | Sketch Arduino IDE | Vai trò |
| --- | --- | --- |
| ESP32-S3 | [master_esp32.ino](firmware/master_esp32/master_esp32.ino) | Đọc encoder, nút Master và UART 115200 / 8N1 |
| Arduino Nano Classic | [gateway_nano.ino](firmware/gateway_nano/gateway_nano.ino) | USB–CAN, nút cho phép và dừng khẩn phía Slave |
| Arduino Uno | [slave_uno.ino](firmware/slave_uno/slave_uno.ino) | Nhận CAN, điều khiển PCA9685 và 8 servo |

1. Đấu dây và nạp đúng sketch cho từng board. Cả hai MCP2515 dùng thạch anh **8 MHz**, CAN **125 kbit/s**. [Sơ đồ đấu nối và nạp firmware](docs/setup.md)
2. Với hai laptop, chọn **Internet – Master** và COM của ESP32 trên máy Master. Trên máy Slave, chọn **Internet – Slave** và COM của Nano. Nhập IPv4 Tailscale của hai máy và cùng cổng điều khiển, mặc định **UDP 15060**. Video dùng **UDP 15061**. [Cấu hình hai laptop](docs/internet.md)
3. Khi hai app thấy nhau và Slave sẵn sàng, nhấn **CHO PHÉP** trên Nano rồi **START** ở Master. Giữ tay Master ở tư thế chuẩn khi lấy mốc. Chờ Slave về và giữ HOME trước khi vận hành. [Thao tác START, STOP và lấy mốc](docs/operation.md)

Với chương trình đã lưu, chọn tên rồi bấm **▶ Chạy chương trình** trong tab quỹ đạo; không bấm START điều khiển tay. App mới trên cả hai laptop và [firmware Nano mới](firmware/gateway_nano/gateway_nano.ino) cho phép ghi chạy theo/phát chương trình mà không cần bấm CHO PHÉP ở app hoặc Nano mỗi lượt. Slave về HOME, giữ 3 giây rồi tới điểm đầu trước khi phát. [Hướng dẫn ghi và chạy](docs/trajectories.md)

Watchdog 500 ms khóa khi mất điều khiển. Sau dừng khẩn, lỗi hoặc hết hạn, cần cấp quyền lại tại Slave. Chương trình không tự chạy khi kết nối lại. Mô hình 3D hiển thị góc lệnh PWM của Slave.

Khi **Playback** hoặc **Follow master** bị lỗi/mất mạng, app giữ một mốc tạm dừng trong RAM và hiện hai lựa chọn trên màn hình chính: **Chạy tiếp từ vị trí hiện tại** hoặc **Dừng chương trình + về HOME**. Sau khi khắc phục lỗi, cấp quyền lại tại Slave và xác nhận vùng chuyển động an toàn, người vận hành mới bấm lựa chọn. Chạy tiếp không đi qua HOME; Playback dùng phần còn lại từ mốc đã xác nhận, còn ánh xạ lấy tư thế Slave đang giữ làm mốc mới để tránh nhảy theo tay Master đã dịch chuyển lúc mất mạng. Cần app mới trên cả hai laptop và Nano mới cho Internet; chế độ Local cần ESP32-S3 mới. [Chi tiết khôi phục và giới hạn](docs/trajectories.md#khôi-phục-sau-lỗimất-mạng)

Biên góc lệnh của vai J1/J2 và khuỷu J3 là **−70° đến +70°** so với HOME, với J2 = J1. Để dùng hết biên này, cập nhật app và firmware trên các board tham gia chế độ đang dùng. [Bảng giới hạn từng khớp](docs/setup.md#73-thứ-tự-servo)

J7 nhận góc đích trực tiếp ở vòng xử lý PWM kế tiếp. Gain encoder mặc định **×10** trên app và ESP32-S3. Log app báo khi lệnh J7 chạm biên hoặc trở lại trong khoảng, tối đa một dòng mỗi giây. [Vận hành và chẩn đoán](docs/operation.md)

## Cấu trúc thư mục

```text
main.py                  Ứng dụng PyQt5 và các chế độ CLI
requirements.txt         Phiên bản thư viện Python
firmware/
  master_esp32/          Firmware ESP32-S3
  gateway_nano/          Firmware Nano A
  slave_uno/             Firmware Uno B
  diagnostics/           Sketch kiểm tra encoder, CAN và khởi động
  legacy/                Firmware trước đây dùng để đối chiếu
  tests/                 Kiểm thử giao thức và firmware trên máy tính
scripts/                 Build EXE và trình chạy thử Windows
tests/                   Kiểm thử ứng dụng Python
docs/                    Đấu nối, vận hành, giao thức và kiểm thử
```

## Kiểm thử và build EXE

Chạy từ thư mục gốc. Các bài kiểm thử firmware cần `gcc` và `g++` trong `PATH`.

```powershell
.\.venv\Scripts\python.exe -m unittest discover -s tests -v
.\.venv\Scripts\python.exe firmware/tests/run_tests.py
.\.venv\Scripts\python.exe firmware/tests/run_pc_uart_tests.py
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1
```

Script kiểm tra GUI, build và chạy kiểm tra EXE. File đầu ra là `dist/Robot6DOF.exe`. Dùng cùng EXE trên hai laptop. Chạy `scripts/test_local.cmd` để mở hai cửa sổ mô phỏng trên một máy và `scripts/uart_move.cmd` để mở màn hình 3D + UART MOVE riêng.

## Tài liệu

- [Thiết lập phần cứng và sơ đồ đấu dây](docs/setup.md)
- [Vận hành app, nút vật lý và xử lý lỗi](docs/operation.md)
- [Giao tiếp hai laptop qua Tailscale](docs/internet.md) và [đặc tả CAN](docs/can-protocol.md)
- [Ghi và phát quỹ đạo](docs/trajectories.md)
- [Kiểm thử firmware](firmware/tests/README.md) và [nhật ký kiểm chứng](docs/validation.md)

## Giấy phép

Xem [LICENSE](LICENSE) và [thông báo thành phần bên thứ ba](THIRD_PARTY_NOTICES.md).
