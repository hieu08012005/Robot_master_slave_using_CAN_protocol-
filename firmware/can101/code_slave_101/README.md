# Slave 101 — Uno nhận góc CAN, không cần nút ARM

**Bản 23/11/2026:** Uno tự bật PWM khi nhận **MOVE đầy đủ, đúng CRC/session/sequence/giới hạn**, heartbeat mới trong 300 ms và CAN/PWM tốt. Không cần nút ARM D4. Mặc định **không bắt buộc STOP D3** (`USE_PHYSICAL_STOP=0` trong `slave_config.h`), để D3/D4 trống được.

**Nạp lại cả Uno và master:** master cũ đợi slave armed rồi mới gửi MOVE sẽ không khởi động được phiên bản này. Đã cập nhật `Master_CAN_Angle_Test` và `code_master_101` để gửi heartbeat + MOVE khởi đầu. Frame và giới hạn servo giữ nguyên. Receiver_Test 500 kbit/s không điều khiển servo và không thay thế firmware này.

## Dây và nạp

- MCP2515: **CS=D10, MOSI=D11, MISO=D12, SCK=D13**, VCC=5 V cho module TJA1050, GND chung, INT không nối.
- PCA9685: **SDA=A4, SCL=A5, OE=D5**, pull-up ngoài **10 kΩ từ OE lên 5 V**. Servo CH0…CH7, nguồn servo riêng phù hợp tải, GND chung. OE phải nối đúng để Uno có thể bật/tắt PWM.
- Hai module: CANH↔CANH, CANL↔CANL, GND chung, 120 Ω H–L tại mỗi đầu.
- **CAN125000 bit/s, MCP2515 8 MHz**. IDE chọn **Arduino Uno**; autowp-mcp2515 1.3.1, Adafruit PWM Servo Driver 3.0.3, Adafruit BusIO 1.17.4. Serial **115200**.
- Muốn có STOP nối dây: đặt `USE_PHYSICAL_STOP=1`, rồi nối tiếp điểm **NC từ D3 xuống GND**. Khi bật tùy chọn, D3 hở sẽ khóa. D4 không dùng.

## Chạy

1. Đặt robot ở HOME cơ khí rồi bật Uno. robotAngle HOME=0; zero servo vẫn **83,100,100,83,82,82,82,84**, chiều **+1,-1,+1,+1,+1,+1,+1,+1**. OE giữ HIGH trước lệnh hợp lệ đầu tiên.
2. Serial Uno phải có `[CAN] init=OK`, `SLAVE101 ... AUTO-CAN`, `[STOP INPUT] D3 enabled=0` ở cấu hình mặc định.
3. Với master test: nạp **Master_CAN_Angle_Test** mới, mở Serial ESP32 **115200**, chọn Newline, gửi **START**. Với master encoder/web: lấy zero rồi bấm **Cho phép master gửi lại**. Không nhấn nút ở Uno.
4. Slave nhận heartbeat + góc, chỉ bật PWM khi đủ MOVE hợp lệ. Log `[RUN] Valid CAN pose accepted; PWM enabled` xác nhận bước này.

Heartbeat đơn lẻ, mảnh MOVE chưa đủ, sai CRC/token/sequence, vượt giới hạn hoặc PWM/CAN lỗi không mở khóa. STOP CAN hoặc watchdog 500 ms vẫn hủy mục tiêu; heartbeat không tự chạy lại. Sau dừng/lỗi, master giữ khóa tới **START mới** hoặc **Cho phép master gửi lại**; slave sau đó cần heartbeat đúng phiên và MOVE hợp lệ mới. Không phát lại lịch sử động tác. Token đổi khi slave chuyển từ chạy sang khóa để loại lệnh phiên trước.

Servo chính nội suy 1°/stepDelay; J2=J1, kẹp J7 nhận setpoint khi tay tới mục tiêu. Status 0x300 và góc lệnh PWM 0x301/302 vẫn gửi khi CAN hoạt động. Góc PWM không phải góc đo cơ khí thực. Serial Uno chỉ xem log, không nhận MOVE bằng UART.

STOP giữ setpoint PWM cuối, không cắt nguồn servo hoặc xác nhận tải đã dừng thực. Lỗi PWM đưa OE HIGH và cần khắc phục/khởi động lại. STOP D3 là tùy chọn; mạch dừng nguồn truyền động độc lập phụ thuộc hệ thực tế.

EEPROM **0–1** dành riêng session; watchdog MCU 1 giây cần bootloader Uno Optiboot phù hợp. Xem [master](../code_master_101/README.md), [giao thức](../code_master_101/PROTOCOL.md), [master test](../Master_CAN_Angle_Test/README.md).
