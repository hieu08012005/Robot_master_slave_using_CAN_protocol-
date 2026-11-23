# Test Serial ESP32-S3 qua cổng USB–UART

Sketch chỉ kiểm tra chương trình vào setup/loop và nhận chữ từ máy tính; không khởi tạo MCP2515, encoder, Wi-Fi hay servo. Dùng cổng trên board ghi **UART/COM**, chọn đúng COM trong Arduino IDE, **ESP32S3 Dev Module**, **USB CDC On Boot: Disabled**, Serial Monitor **115200**, kết thúc dòng **Newline**.

UART0 trên DevKit dùng **RX=GPIO44, TX=GPIO43**. API bắt buộc **RX trước TX**:

```cpp
Serial.begin(115200, SERIAL_8N1, 44, 43);
```

Đã đối chiếu [API Espressif](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/serial.html#begin) và HardwareSerial.h của core 2.0.17 đang cài. Bản CAN trước truyền nhầm `43,44`, khiến ứng dụng đổi TX sang GPIO44/RX sang GPIO43; ROM vẫn dùng UART mặc định nên có thể thấy ESP-ROM nhưng mất log ứng dụng và không gửi START được.

Sau upload, mở Serial Monitor rồi nhấn RESET một lần:

```text
[BOOT] SERIAL_BOOT_TEST - UART0 RX44 TX43
[ALIVE] t=1000 ms
[ALIVE] t=2000 ms
```

Gửi `START` + Enter phải hiện `[RX] START`. Sketch này không phát góc hoặc CAN. Khi cả hai chiều hoạt động, nạp lại `../Master_CAN_Angle_Test/Master_CAN_Angle_Test.ino` đã sửa Serial, rồi gửi START để test robot với slave AUTO-CAN.

Nếu vẫn chỉ thấy ROM, kiểm tra upload báo thành công, đúng sketch/board/COM và bảo đảm GPIO43/44 không bị mạch ngoài chiếm. Có thể tháo MCP2515/encoder khi tắt nguồn để thử Serial riêng; giữ phần truyền động vô hiệu hóa khi thay firmware master bằng sketch chẩn đoán. Không suy ra reset loop hoặc lỗi nguồn chỉ từ hai log ROM xuất hiện do người dùng bấm RESET.

Build PASS với Arduino CLI, esp32 2.0.17, ESP32S3 Dev Module/CDC disabled: **260205 byte flash / 18408 byte RAM**. Chưa thử UART vật lý trong phiên này; cần xác nhận `[ALIVE]` và `[RX] START` trên board thật. Không cần thư viện ngoài Arduino ESP32.
