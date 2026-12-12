# App laptop → UART → ESP32-S3 → CAN → Uno

## Giao diện tiếng Anh và bảng nút Nano

Mở `dist/Robot6DOF.exe`. Khung **Live camera** lớn ở trên, khung **3D robot preview** ở dưới. Kéo thanh chia để chỉnh tỷ lệ. Các tab **Controls**, **Trajectories**, **Telemetry** nằm bên phải.

Chọn Camera ID rồi bấm **Start camera**. Với Internet, bật camera ở Slave và bấm **View slave camera** ở Master. App yêu cầu 1280 × 720 và hiện độ phân giải thật của ảnh nhận. Video Internet dùng 12 FPS, JPEG 82 và có bước giảm chất lượng xuống 65 nếu gói ảnh vượt giới hạn.

### Nút vật lý trên master và slave

Nạp [ESP32-S3 UART101](../firmware/master_esp32/master_esp32.ino), [Uno B](../firmware/slave_uno/slave_uno.ino). Chế độ Internet cần [Nano A](../firmware/gateway_nano/gateway_nano.ino) và EXE mới trên cả hai máy. Nếu Uno từng chạy bản nút D3/D4 `dfa778c`, cần nạp lại Uno để chuyển bảng nút sang Nano.

| Board | Nút | Đấu tiếp điểm khô từ chân tới GND của board |
|---|---|---|
| ESP32-S3 | START | GPIO4, NO (thường hở) |
| ESP32-S3 | STOP | GPIO5, NC (thường đóng) |
| ESP32-S3 | DỪNG KHẨN | GPIO6, NC có chốt |
| ESP32-S3 | Còi | GPIO7, tín hiệu active-high |
| Nano A | CHO PHÉP | A3, NO (thường hở) |
| Nano A | DỪNG KHẨN | A4, NC có chốt |
| Nano A | Còi | A5, tín hiệu active-high |

Các chân dùng điện trở kéo lên nội. Đấu công tắc về GND của chính board đọc nút. Với tiếp điểm NC, dây hở được xử lý như nhấn dừng. D5 trên **Uno** vẫn là OE của PCA9685.

Chế độ Internet dùng Nano A làm nguồn lệnh CAN duy nhất. Chờ hai máy kết nối rồi bấm **CHO PHÉP** trên Nano. Còi Nano báo một tiếng ngắn. Khi app hiện **Slave permission granted**, bấm START trên ESP32 hoặc app. Còi báo hai tiếng sau HOME, một tiếng dài hơn khi dừng thường và kêu ngắt quãng tại board đọc nút khẩn tới khi nhả. START vật lý dùng chế độ đang chọn và cần app đang kết nối.

Dừng khẩn trên Nano khóa tại Nano rồi gửi STOP tới Uno qua CAN. Khi CAN đứt, watchdog 500 ms trên Uno dừng cập nhật góc. PWM cuối vẫn được giữ. Nhả nút khẩn rồi bấm **CHO PHÉP → START** mới. Thử nút và còi với nguồn công suất servo đã ngắt. Chế độ **Local** dùng ESP32 nối CAN trực tiếp và dùng các nút trên ESP32.

Dùng còi chủ động hoặc module còi có tín hiệu điều khiển mức cao. Kiểm tra điện áp và dòng của còi. Còi hai dây cần tầng kích phù hợp thay vì lấy nguồn trực tiếp từ GPIO.

Nếu app hiện **Nano E-stop active • A4 contact open**, Nano báo đường dừng đang hở. Ngắt nguồn công suất servo, nhả nút khẩn và kiểm tra cặp COM–NC cùng dây A4–GND trên Nano. Log sẽ ghi **E-stop A4 closed (LOW)** khi đầu vào trở lại bình thường. Chờ hai máy thấy nhau, bấm **CHO PHÉP** trên Nano rồi bấm **START** trên Master. Camera vẫn có thể chạy trong khi robot bị khóa. Dòng **STOP requested on this app** ghi thao tác STOP trên máy hiện tại. Dòng **Control loop stalled for 500 ms** ghi thời gian vòng điều khiển bị gián đoạn.

## Lấy lại mốc master từ app — 05/12/2026

1. Nạp [firmware UART101 mới cho ESP32-S3](../firmware/master_esp32/master_esp32.ino) và mở EXE mới. Dùng chế độ **Cục bộ** hoặc **Internet – Master** trên máy cắm ESP32.
2. Bấm STOP nếu robot đang chạy, ghi hoặc phát quỹ đạo. Đặt tay master ở tư thế HOME mong muốn.
3. Bấm **Zero master** và giữ tay master yên tới khi app báo **Master zero set • 50/50**. Thường mất khoảng một giây nếu cả 7 encoder ổn định. Nếu hết 10 giây, kiểm tra nam châm và thử lại.
4. Bấm START khi muốn chạy. Việc lấy mốc đặt góc tương đối của 7 encoder về 0 và giữ slave khóa. Nó lưu mốc trong RAM của ESP32 đến lần reset tiếp theo.

## Nạp đúng firmware

Đối chiếu board, COM và đường dẫn sketch trong bảng nạp. ESP32-S3 dùng cổng **UART/COM**, **USB CDC On Boot Disabled** và UART 115200/8N1. Ở chế độ Internet, Nano A nối với Uno B qua CAN 125 kbit/s và dùng hai module MCP2515 thạch anh 8 MHz. [Sơ đồ dây và bảng chọn sketch](setup.md#9-cài-công-cụ-và-nạp-đúng-firmware)

## Chạy lần đầu ở chế độ Local

1. Đặt Master ở tư thế mốc và đưa Slave gần HOME cơ khí trước khi cấp chuyển động. Giữ Master yên đến khi app báo `zero 50/50`. Có thể lấy mốc lại bằng nút **Zero master** khi đã STOP.
2. Cấp nguồn slave/master và đóng Serial Monitor Arduino để giải phóng COM.
3. Mở `Robot6DOF.exe`, **Quét COM**, chọn COM của **ESP32-S3**, bấm **Kết nối**. Chỉ đọc trạng thái; thao tác này không gửi START/HOME/góc. Nếu vẫn thấy log Wi-Fi cũ thì đang nạp sai sketch.
4. Chọn một chế độ bên cạnh START. Chờ dữ liệu UART mới, CAN `0x00`, `slave=1`, `PWM=1`, trạng thái `LOCKED`. Chế độ encoder còn yêu cầu cả 7 cảm biến OK và `zero 50/50`.
5. Bấm **START**. Master gửi HOME cũ, chờ slave báo góc lệnh về 0 rồi giữ ít nhất 3 giây. Sau đó mới theo encoder hoặc chạy test. Lần bật PWM đầu không có cảm biến vị trí servo slave: phần mềm không thể bảo đảm di chuyển êm từ một tư thế cơ khí bất kỳ tới HOME; vì vậy cần đặt gần HOME trước START.
6. Bật camera nếu cần: thử ID **0**, nếu không đúng thì tắt rồi thử **1**. ID **-1** chỉ là hình demo, không phải camera thật.
7. Bấm nút đỏ **DỪNG KHẨN CẤP / STOP** để khóa chuyển động. Ngắt COM/đóng app cũng yêu cầu STOP. Sau STOP/lỗi/kết nối lại, phải bấm START mới; heartbeat không tự mở khóa.

**STOP phần mềm giữ góc PWM cuối, không cắt nguồn servo.** Nếu UART bị đứt, master khóa khi heartbeat quá 500 ms; nếu CAN bị đứt, slave có watchdog 500 ms riêng. Đây không phải nút cắt nguồn phần cứng và không phải hệ thống an toàn được chứng nhận.

## Ba chế độ

| Chế độ | Cách dùng |
|---|---|
| Theo 7 encoder | Sau HOME, mỗi encoder điều khiển khớp tương ứng; lỗi từ trường/I2C sẽ khóa và nêu E nào lỗi. Giữ nguyên hướng/tỉ lệ trong `app_config.h`; chỉ sửa sau khi đối chiếu từng khớp. |
| Test góc thủ công | Không cần master cơ khí/encoder tốt. START, chờ HOME xong, kéo thanh hoặc nhập số. Gửi giá trị cuối sau 100 ms dừng chỉnh, cập nhật pose 10 Hz. Nút HOME đặt tất cả về 0. |
| Test tự động | Không cần thao tác encoder. START, HOME, rồi lần lượt từng khớp +10°, HOME, −10°, HOME; kẹp ±5°. Mỗi bước 3 giây, lặp tới STOP. |

Đổi chế độ sau STOP. START mới bắt đầu bằng HOME. Giới hạn robotAngle tính theo độ. J0 từ −80 đến 97, J1/J2 và J3 từ −70 đến 70, J4 từ −73 đến 91, J5 từ −77 đến 78, J6 từ −74 đến 89, J7 từ −76 đến 87. J2 luôn bằng J1. Uno nội suy J0–J6 theo đường cong S với MOVE và theo tuyến tính với TRACK. J7 nhận ngay góc đích hợp lệ mới nhất, kể cả khi tay đang di chuyển. [Điều khiển chuyển động trong firmware Uno](../firmware/slave_uno/README.md)

Ô **Gripper gain** mặc định **×10**. Dòng **Current gain** hiển thị hệ số ESP32 xác nhận. Trong **Activity log**, `Gripper J7 • command at limit` báo góc lệnh đã chạm −76° hoặc +87°. `command returned within limits` báo lệnh đã rời biên. App dùng lại dữ liệu trạng thái sẵn có và ghi tối đa một dòng chẩn đoán J7 mỗi giây.

HOME robotAngle bằng 0 tương ứng góc servo gốc **83,100,100,83,82,82,82,84**; không thay HOME của dự án cũ.

## Mô hình và dữ liệu

- Chỉ có mô hình **slave**, lấy hình học từ STEP người dùng gửi: `V3-Robot_6DOFSTEM_In_3D_200826.STEP`. 423 mesh sau giảm độ chi tiết, nhúng trong EXE; không cần SolidWorks/FreeCAD khi chạy.
- Xoay bằng kéo chuột, zoom bằng con lăn, nút Đặt lại góc nhìn. Mô hình chỉ cập nhật từ telemetry slave, không chạy trước theo slider.
- Cột PWM và mô hình thể hiện **góc lệnh đang xuất của Uno**, không phải góc servo đo được: slave chưa có encoder phản hồi. Mất telemetry thì hiện dữ liệu cũ/không hợp lệ.
- Trục quay/nhóm khớp được dựng từ hình học STEP; chưa hiệu chuẩn trên robot thật. Chuyển động kẹp là minh họa. Không dùng mô hình để xác nhận tránh va chạm.
- Log cửa sổ giữ 600 dòng; file xoay vòng tại `%LOCALAPPDATA%\Robot6DOF\can-uart.log`. Chụp/dán nguyên nhân đầu tiên khi robot dừng sẽ giúp chẩn đoán.

## Khi không chạy

| Dấu hiệu | Kiểm tra |
|---|---|
| Không có UART101 | Đúng COM, đóng Serial Monitor, đúng firmware mới, cổng USB-UART, CDC disabled. |
| CAN=0 hoặc slave=0 | Kiểm tra init MCP2515 hai bên, SPI, CANH/CANL, GND, termination, 125k/8MHz. Lỗi init master cần khắc phục rồi RESET. |
| zero chưa 50/50 | Giữ master yên; kiểm tra E1…E7 và từ trường nam châm. Có thể dùng chế độ test để kiểm tra slave độc lập. |
| PC_HEARTBEAT_TIMEOUT | UART/app ngừng gửi heartbeat quá 500 ms; kiểm tra USB/COM, rồi START lại. |
| PC_TARGET_TIMEOUT | Chế độ thủ công không nhận pose mới quá 500 ms. |
| SLAVE_STATUS_TIMEOUT / CAN_ERROR | Liên kết CAN mất dữ liệu hoặc MCP2515 báo lỗi; khắc phục trước START. |
| HOME_TELEMETRY_TIMEOUT | Không nhận đủ telemetry HOME trong 15 giây; kiểm tra slave và CAN. |
| E3_MAG_WEAK… | Lỗi encoder chỉ định. Chỉnh nam châm/dây; START lại sau khi OK, không tự xóa lỗi bằng heartbeat. |

Các màn hình cũ vẫn giữ: `--uart-move` là giao thức MOVE trần riêng; `--network-control` là app NMEA/UDP hai máy; `--local-test master` / `--local-test slave` cho test cũ. **Không dùng các màn hình đó để điều khiển firmware UART101 mới.**

## Phát triển / kiểm thử

Chạy mã nguồn bằng `.\.venv\Scripts\python.exe main.py --can-uart` từ thư mục gốc. UART, quét COM, camera và dựng tài nguyên chạy bằng QThread. `scripts/build.ps1` chạy kiểm thử, đóng gói và kiểm tra EXE. `--smoke-test` dùng UART/camera giả lập. [Phạm vi đã kiểm chứng](validation.md)
