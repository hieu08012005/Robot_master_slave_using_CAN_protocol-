# Mô tả hệ thống robot 6 bậc tự do Master–Slave qua CAN

## 1. Mục đích

Hệ thống cho phép robot Slave mô phỏng chuyển động của tay điều khiển Master. ESP32-S3 đo góc các khớp Master bằng 7 cảm biến AS5600, truyền mục tiêu qua CAN đến Arduino Uno để điều khiển servo. Người dùng theo dõi trạng thái và yêu cầu dừng trên trang web do ESP32-S3 cung cấp.

## 2. Linh kiện sử dụng

| Linh kiện | Số lượng | Chức năng |
|---|---:|---|
| Board ESP32-S3 | 1 | Đọc encoder, xử lý góc, truyền CAN và phát Wi-Fi/WebSocket |
| Arduino Uno ATmega328P | 1 | Nhận lệnh CAN, điều khiển robot Slave |
| Module encoder từ AS5600 và nam châm từ hóa theo đường kính | 7 bộ | Đo 6 khớp chuyển động và cơ cấu kẹp của Master |
| Module MCP2515 + TJA1050, thạch anh 8 MHz | 2 | Giao tiếp CAN cho Master và Slave |
| Bộ chuyển mức logic 3,3 V ↔ 5 V phù hợp SPI | 1 bộ | Ghép ESP32-S3 với module CAN 5 V |
| Module PCA9685 16 kênh PWM | 1 | Phát xung điều khiển servo qua I²C |
| Servo của robot Slave | 8 | Điều khiển đế, hai servo vai, khuỷu, ba trục cổ tay và kẹp; loại servo theo cơ cấu thực tế |
| Nút dừng tiếp điểm thường đóng (NC), tùy chọn | 0–1 | Chỉ dùng khi bật USE_PHYSICAL_STOP=1; mặc định không bắt buộc nút D3 |
| Điện trở kết thúc CAN 120 Ω | 2 | Đặt tại hai đầu bus; tính cả điện trở có sẵn trên module |
| Điện trở kéo lên OE 10 kΩ và điện trở kéo lên I²C phù hợp | Theo mạch | Giữ trạng thái chân ổn định; kiểm tra điện trở sẵn trên module |
| Nguồn logic, nguồn servo riêng, dây CAN xoắn đôi và dây nối | Theo tải | Cấp nguồn và kết nối; dòng nguồn servo chọn theo tải thực tế |
| Khung cơ khí Master/Slave; điện thoại hoặc máy tính có Wi-Fi | 1 bộ hệ thống | Cơ cấu robot và giao diện giám sát |

Nguồn servo dùng riêng, các mạch nối chung GND. Không cấp nguồn servo trực tiếp từ chân nguồn board điều khiển.

## 3. Trình tự hoạt động

1. **Chuẩn bị và khởi động:** đặt các khớp Master và Slave thẳng ở tư thế HOME. Uno nạp góc HOME nhưng giữ đầu ra PCA9685 bị vô hiệu hóa đến khi nhận lệnh hợp lệ đầu tiên từ master.
2. **Lấy mốc Master:** ESP32-S3 chờ 3 giây, sau đó thu 50 mẫu liên tục khi cả 7 AS5600 hoạt động tốt và đứng yên. Tư thế này được lấy làm góc tương đối 0°, tương ứng HOME của Slave.
3. **Kết nối giám sát:** người dùng kết nối Wi-Fi `Robot6DOF-101`, mở `http://192.168.4.1`. Trang web cập nhật dữ liệu qua WebSocket.
4. **Cho phép vận hành:** bản test 25/11/2026 tự bắt đầu một lần khi zero và slave sẵn sàng liên tục 3 giây. Master gửi heartbeat và HOME, giữ HOME 3 giây sau khi slave báo armed rồi theo góc; Slave tự bật PWM sau lệnh đầy đủ, đúng CRC/session/giới hạn và CAN/PWM tốt. Không cần nút ARM, D3/D4 để trống được mặc định.
5. **Đo và xử lý góc:** Master đọc 7 encoder khoảng 50 Hz, tính độ lệch so với mốc khởi động, áp dụng chiều quay, tỉ số truyền và giới hạn góc. Các encoder ánh xạ vào J0, J1/J2, J3, J4, J5, J6 và J7; hai servo vai J1/J2 nhận cùng robotAngle.
6. **Truyền CAN:** mục tiêu mới nhất được gửi khoảng 10 Hz qua MCP2515, tốc độ bus 125 kbit/s. Giữ chuỗi lệnh `MOVE J0 J1 J2 J3 J4 J5 J6 J7 stepDelay\n`; chuỗi được chia thành nhiều gói CAN và bổ sung CRC, số thứ tự, mã phiên để kiểm tra khi ghép lại.
7. **Điều khiển Slave:** Uno chỉ chấp nhận lệnh đầy đủ, đúng kiểm tra và giới hạn. Servo được cập nhật từng bước 1°, cách nhau ít nhất 40 ms theo cấu hình hiện tại, không chặn việc nhận CAN. PCA9685 phát PWM 50 Hz; kẹp J7 cũng chia bước sau khi phần cánh tay đạt mục tiêu lệnh.
8. **Phản hồi và dừng:** Uno gửi trạng thái và góc lệnh PWM về Master để hiển thị web. Khi có STOP, lỗi hoặc quá 500 ms thiếu heartbeat/lệnh MOVE mới, hệ thống khóa chuyển động và hủy mục tiêu chờ. Sau khi khắc phục, phải cho phép lại trên web; Slave cần heartbeat và MOVE hợp lệ mới để chạy, heartbeat đơn lẻ không mở khóa.

## 4. Quy ước HOME và giới hạn mô tả

HOME là đặt góc lệnh, chưa có công tắc hành trình/feedback để xác nhận homing từ tư thế bất kỳ. Cần đặt robot gần HOME trước khi bật servo. Tại HOME, cả 8 giá trị **robotAngle bằng 0°**. Góc zero servo theo code Uno gốc lần lượt là **83°, 100°, 100°, 83°, 82°, 82°, 82°, 84°**; J1 đảo chiều so với J2. Chiều encoder và tỉ số truyền cần hiệu chỉnh theo lắp ráp cơ khí.

Web hiển thị góc đo Master, góc mục tiêu và góc lệnh PWM Slave. Slave chưa có encoder phản hồi nên chưa đo được sai lệch góc cơ khí thực tế. Nút dừng web là chức năng phần mềm, giữ PWM cuối và không cắt nguồn động cơ; không thay thế mạch dừng khẩn cấp phần cứng. Firmware đã biên dịch và kiểm thử mô phỏng; việc đo 7 encoder trên phần cứng đã được người dùng xác nhận, còn toàn bộ hệ CAN–servo–web cần nghiệm thu thực tế.
