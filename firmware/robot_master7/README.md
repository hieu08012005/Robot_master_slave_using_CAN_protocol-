# Master 7 AS5600 → UART MOVE → robot slave

Mở **RobotMaster7/RobotMaster7.ino** trong Arduino IDE. Mã `.c/.h` nằm cùng thư mục. Bản này dành cho ESP32-S3 master, đọc 7 AS5600 với SDA riêng và SCL chung bằng driver I²C phần mềm song song. Chu kỳ đọc mục tiêu 20 ms; thời điểm chuyển đổi bên trong các AS5600 không được đồng bộ bằng phần cứng.

## Dây nối và board

| Encoder | SDA | Khớp trên slave | Giới hạn góc gửi |
|---|---|---|---|
| E1 | GPIO20 | J0, đế | -80…97° |
| E2 | GPIO21 | J1 và J2, vai | -30…30° |
| E3 | GPIO47 | J3, khuỷu | -43…67° |
| E4 | GPIO48 | J4, cổ tay 1 | -73…91° |
| E5 | GPIO45 | J5, cổ tay 2 | -77…78° |
| E6 | GPIO0 | J6, xoay | -74…89° |
| E7 | GPIO35 | J7, kẹp | -76…87° |

SCL cả 7 module → **GPIO19**. Nguồn/logic encoder 3.3 V, GND chung. SDA riêng từng module, pull-up lên 3.3 V; SCL chung cần kiểm tra tổng điện trở pull-up vì điện trở trên 7 module mắc song song. Không ghép các SDA vào một dây.

UART riêng gửi slave: **TX GPIO17 → RX UART đang được `Serial` của slave sử dụng**, nối GND chung; mặc định **115200/8N1**. GPIO18 được cấu hình RX của Serial1 nhưng không cần nối vì code slave không gửi ACK. Không nối đồng thời TX của USB–UART khác vào RX slave này. Xác định mức điện áp và chân RX theo board slave; file .ino tham chiếu chưa cho biết model board. Tên `Serial` trên một số board có thể là USB CDC: slave phải cấu hình để nhận UART phần cứng trên chân RX nối dây.

Log/các lệnh thao tác chỉ đi qua **UART0 USB–UART**, TX43/RX44, 115200; UART GPIO17 chỉ chứa khung MOVE. Chọn ESP32S3 Dev Module, **USB CDC On Boot = Disabled**, flash/PSRAM đúng module. GPIO19/20 dùng cho encoder nên không dùng cổng native USB/OTG.

**GPIO35:** theo [Espressif](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html), các module có bộ nhớ Octal có thể dùng GPIO35/36/37 nội bộ; các chân đó không dành cho thiết bị ngoài. Nếu board thuộc loại này, chuyển SDA E7 sang GPIO trống phù hợp (ví dụ GPIO4) và sửa phần tử cuối `ENCODER_SDA_PINS`. Chỉ tắt PSRAM trong IDE không chứng minh chân đã tự do về phần cứng. GPIO0/45 là chân boot/strapping; GPIO45 bị pull-up có thể ảnh hưởng điện áp flash tùy module/eFuse. Có thể chuyển E5/E6 sang GPIO4/5 và E7 sang GPIO6 nếu các chân đó trống; sửa cấu hình theo dây thực tế.

## Khởi động và HOME

1. Slave phải nạp code tham chiếu và về HOME trước. Khi slave chạy `setup()`, mọi `robotAngle` bằng 0; tư thế đó là mốc slave của dự án này.
2. Đặt master ở tư thế thẳng đứng tương ứng HOME và giữ nguyên; cấp nguồn/reset master **sau** slave.
3. Master chờ 3 giây, sau đó lấy 50 mẫu liên tục với cả 7 cảm biến `OK`. Mỗi encoder phải ở trong khoảng ±8 raw tick quanh mẫu đầu (~0.7°). Nếu di chuyển/lỗi, cửa sổ lấy mốc được làm lại. Lấy trung bình có xử lý qua 0°/360°.
4. Khi log chuyển `ZERO` → `RUN`, vị trí khởi động được xem là 0° của cả 7 khớp. Bắt đầu di chuyển master. Lệnh đầu thường là `MOVE 0 0 0 0 0 0 0 0 10`.
5. Quan sát từng khớp với dịch chuyển nhỏ. Nếu chạy ngược chiều, đổi dấu phần tử tương ứng trong `ENCODER_DIRECTIONS`, nạp lại và lấy mốc từ HOME. Mặc định +1 cho cả 7, tỉ số 1:1. Tư thế khởi động chỉ xác định offset; không tự xác định chiều quay hoặc tỉ số truyền cơ khí.

`ENCODER_GAINS` là góc khớp chia cho góc encoder. Mã tính chênh lệch ngắn nhất từ mốc trong [-180°,180°); dùng cho khớp có góc encoder lệch HOME dưới 180°, không đếm nhiều vòng. Nếu cơ cấu encoder quay vượt phạm vi này cần bổ sung theo dõi vòng quay trước khi dùng. Mốc nằm trong RAM, được lấy lại mỗi khi reset master. Nếu reset/slave mất nguồn giữa phiên, phải đưa cả hai về quy trình HOME và khởi động lại; master không có phản hồi để tự phát hiện slave vừa reset.

## Frame đúng theo code slave

Đã đọc trực tiếp file:

`C:\Users\ADMIN\Downloads\01. Robot6DOF\01. Robot6DOF\ArmRobot-Arduino Code\ArmRobot.ino`

```text
MOVE J0 J1 J2 J3 J4 J5 J6 J7 stepDelay\n
MOVE 5 5 5 -5 0 0 0 0 10
```

ASCII, số nguyên, một dấu cách, một LF cuối; `\n` trong dòng mẫu định dạng biểu diễn LF. Không thêm checksum/HB/EMG. `J2=J1` ở mọi frame. Gửi **robotAngle tương đối**, không gửi các giá trị servo zero 83/100/100/83/82/82/82/84; việc đổi sang góc servo và PWM nằm trong slave.

Giới hạn vai -30…30° là giao của hai servo: J1 có [-30,40] nhưng J2 có [-60,30]. Giữ góc chung tối đa 30° giúp tránh một bên vai bị kẹp giới hạn còn bên kia tiếp tục chạy. Base tối đa 97° vì `angleToPulse()` trong slave còn kẹp góc servo ở 180°, dù `maxSafe` đế ghi 200°.

Slave thực hiện `moveAllSmooth()` bằng vòng lặp chặn và `delay()`, chỉ đọc lệnh tiếp theo khi đã xong. Master giữ **một tư thế mới nhất**, giới hạn mỗi khớp thay đổi tối đa 5° mỗi frame. Khoảng chờ sau frame = `(maxDelta(J0..J6)+1)*stepDelay + 100 ms`; mặc định stepDelay=10 ms. Gripper cập nhật sau phần cánh tay theo code slave. Không gửi lại khi góc nguyên không đổi. Vì vậy lấy mẫu khoảng 50 Hz không đồng nghĩa gửi 50 frame/giây.

Khoảng chờ là ước lượng bảo thủ theo code slave, không phải ACK hoặc xác nhận robot đã đến đích. UART một chiều không biết dây bị tháo, frame mất/hỏng, hoặc servo kẹt; không có bảo đảm điều khiển vòng kín giữa hai robot.

## Lỗi và cho phép lại

- Mất một encoder, nam châm yếu/mạnh, trạng thái bất thường: khóa gửi (`FAULT`). Sau khi dữ liệu trở lại tốt vẫn giữ khóa.
- Không có mẫu mới quá 500 ms: khóa gửi khi vòng lặp được thực thi lại; đây là kiểm tra độ mới trên master, không phải watchdog dừng động cơ trên slave.
- Gửi ký tự **p** trên Serial Monitor UART0: khóa gửi. **Đây không phải lệnh E-stop cho slave**.
- Khắc phục lỗi, giữ master ổn định; gửi **r** để cho phép lại nếu đã có mốc và cả 7 mẫu hiện tại tốt. Giữ mốc cũ và dùng tư thế mới nhất; không phát lại danh sách tư thế đã bỏ lỡ.
- Nếu khóa trước khi lấy mốc xong, reset master ở tư thế HOME để lấy mốc lại.

**Code slave tham chiếu không có STOP, watchdog điều khiển, kiểm tra đủ số trường hoặc ACK. Dừng gửi ở master không hủy chuyển động slave đã nhận.** Cần cơ chế dừng riêng ở slave nếu muốn chức năng đó. Firmware tham chiếu trong Downloads được giữ nguyên.

## Cấu trúc và kiểm tra

- `app_config.h`: chân, thời gian, chiều, tỉ số truyền.
- `soft_i2c_parallel.c/.h`, `platform_esp32.c/.h`: 7 SDA, SCL chung, ACK và timeout.
- `as5600.c/.h`: raw/status 7 cảm biến; chỉ dùng mẫu có nam châm OK.
- `master_control.c/.h`: lấy zero, ánh xạ, giới hạn, khung MOVE, thời gian gửi và khóa lỗi.
- `RobotMaster7.ino`: đọc encoder, UART slave và log/thao tác UART0.
- `tests/`: mô phỏng bus 7 kênh và logic master. Chạy `python tests/run_tests.py` ở thư mục chứa README này.

Kết quả thực tế được ghi trong `VALIDATION.md`. Chưa nạp hoặc vận hành robot bằng firmware này trong phiên làm việc.
