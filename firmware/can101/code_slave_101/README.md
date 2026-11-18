# Slave 101 — Arduino Uno + MCP2515 + PCA9685

Mở `code_slave_101.ino`, chọn **Arduino Uno**. Firmware này đi cùng `../code_master_101`; hướng dẫn đầy đủ tại [README master](../code_master_101/README.md) và [giao thức CAN](../code_master_101/PROTOCOL.md).

**Dây Uno:** MCP2515 CS=D10, MOSI=D11, MISO=D12, SCK=D13, VCC=5 V, GND chung; INT không nối. PCA9685 SDA=A4, SCL=A5, OE=D5 và pull-up ngoài 10 kΩ lên 5 V. Nút dừng tiếp điểm **NC** từ D3 xuống GND; nút ARM tiếp điểm **NO** từ D4 xuống GND. Không để D3 hở khi muốn vận hành. CANH/CANL nối đúng hai đầu, mỗi đầu 120 Ω.

Thạch anh MCP2515 **8 MHz**, CAN **125 kbit/s**, transceiver **TJA1050 5 V**. Cài `autowp-mcp2515`, `Adafruit PWM Servo Driver Library` và `Adafruit BusIO`.

Bản 18/11/2026 sửa lỗi khởi tạo one-shot của autowp 1.3.1 trong wrapper `can_io.h`; cần nạp lại **cả Uno và ESP32**. Sau RESET xem `[CAN] init=OK` ở Serial Monitor 115200. Uno vẫn gửi status khi chưa ARM nếu CAN khởi tạo tốt; không cần mở servo để đo bus. Xem phần đo CAN/SPI trong README master; lưu ý **MISO Uno D12, còn SCK D13**, khác ESP32 MISO GPIO13/SCK GPIO12.

HOME robotAngle là 0 cả 8 kênh. Các zero servo giữ nguyên **83,100,100,83,82,82,82,84**, chiều **+1,-1,+1,+1,+1,+1,+1,+1**. Servo dùng CH0…CH7. Code nạp HOME lúc boot nhưng giữ OE HIGH tới khi ARM tại chỗ; đặt robot thẳng trước khi bắt đầu.

Sau master lấy zero và bấm cho phép master trên web, nhấn ARM D4 tại Uno để chạy. Lỗi/STOP/timeout 500 ms hủy mục tiêu và khóa; heartbeat không mở khóa. Muốn chạy lại phải khắc phục lỗi và thao tác lại từ master rồi ARM tại Uno. Serial Monitor 115200 chỉ để đọc thông báo, không nhận MOVE bằng UART.

Servo được nội suy 1° theo thời gian, luôn tiếp tục đọc CAN giữa các bước. J2=J1. J7 cập nhật khi cánh tay tới mục tiêu. Web hiển thị góc lệnh PWM phản hồi, không đo được góc cơ khí thực của slave.

STOP giữ góc PWM cuối, không cắt nguồn servo và không bảo đảm tải đã dừng vật lý. Xem giới hạn dừng bằng phần mềm và yêu cầu mạch dừng phần cứng trong README master. Lỗi PCA9685 tắt xung bằng OE và cần khởi động lại sau khi sửa phần cứng. External OE pull-up là cần thiết cho reset/watchdog MCU.

EEPROM địa chỉ **0–1** dùng cho session CAN; không dùng chung với dữ liệu khác. Arduino watchdog 1 giây yêu cầu bootloader Uno Optiboot tương thích; bản bootloader clone cũ cần kiểm tra riêng.
