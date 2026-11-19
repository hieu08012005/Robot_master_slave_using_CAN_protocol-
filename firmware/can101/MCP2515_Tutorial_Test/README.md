# Test MCP2515 theo tutorial How2Electronics

Tham khảo [ESP32 CAN Bus Communication with MCP2515 Module](https://how2electronics.com/esp32-can-bus-communication-with-mcp2515-module/). Bản này dùng trình tự `reset → setBitrate → setNormalMode`, **CAN 500 kbit/s / thạch anh 8 MHz**, ID dữ liệu **0x036 / DLC2** và phản hồi ứng dụng **0x037 / DLC0** như bài. Mã được viết riêng cho bài test phần cứng của bạn.

Để chỉ thử MCP2515, thay nhiệt độ DS18B20 bằng **bộ đếm giả lập 16 bit**, và xem kết quả bằng Serial Monitor thay màn hình OLED. Không cần OneWire/DallasTemperature/SSD1306, không cần encoder/Wi-Fi/PCA9685. Đây là dữ liệu giả, không phải góc robot hay nhiệt độ đo được. Dùng bộ đếm giúp nhìn thấy gói thay đổi trên analyzer.

## 1. Nạp hai sketch

- **ESP32-S3 gửi:** mở `Sender_Test/Sender_Test.ino`.
- **Uno nhận:** mở `Receiver_Test/Receiver_Test.ino`.
- Receiver cũng hỗ trợ ESP32-S3 nếu có board thứ hai. Hai sketch tự chọn chân cho ESP32-S3 hoặc Uno theo board đang biên dịch.
- Cài **autowp-mcp2515 1.3.1** trong Arduino Library Manager. Serial Monitor **115200**.
- ESP32-S3 DevKit: chọn **ESP32S3 Dev Module**, đúng flash/PSRAM, **USB CDC On Boot: Disabled**, nạp và xem log qua **USB–UART**. Chọn board theo phần cứng thực tế; GPIO trong tutorial dành ESP32 thường nên đã đổi cho ESP32-S3 của bạn. Uno chọn **Arduino Uno**.
- Tắt/vô hiệu hóa nguồn truyền động khi thay firmware điều khiển robot bằng sketch test.

Các file `test_config.h` và `can_board.h` được đặt đủ trong từng thư mục để mỗi sketch nạp độc lập. Nếu đổi cấu hình chung, đổi giống nhau ở cả hai. Bản robot CAN101 và CAN_Test_101 cũ vẫn ở 125 kbit/s; chúng **không tương thích tốc độ** với test 500 kbit/s này.

## 2. Nối dây

| MCP2515 | ESP32-S3 | Uno |
|---|---:|---:|
| CS | GPIO10 | D10 |
| SI/MOSI | GPIO11 | D11 |
| SO/MISO | GPIO13 | D12 |
| SCK | GPIO12 | D13 |
| INT | Không nối, polling | Không nối, polling |
| VCC | 5 V cho module TJA1050 5 V | 5 V |
| GND | GND chung | GND chung |

Phía ESP32 cần **chuyển mức phù hợp SPI push-pull** với module 5 V; MISO về ESP32 phải ở mức 3.3 V. Không nối MISO 5 V trực tiếp vào GPIO ESP32. Nếu module có chuyển mức tích hợp, kiểm tra schematic. Không cấp 3.3 V cho cả module TJA1050 5 V rồi giả định CAN hoạt động bình thường.

Nối hai module **CANH↔CANH, CANL↔CANL, GND↔GND**. Mỗi đầu bus có **120 Ω H–L**; nếu module đã có jumper termination thì tính cả điện trở đó. Hai đầu tắt nguồn thường đo tổng xấp xỉ 60 Ω. Giữ dây H/L ngắn, xoắn đôi khi test.

## 3. Trình tự và frame

1. Sau RESET, cả hai Serial phải có `[CAN] init=OK - normal mode`; ESP32 gửi có boot `TUTORIAL_CAN_TX`, Uno nhận có `TUTORIAL_CAN_RX`.
2. Sender gửi bộ đếm big-endian: `ID 0x036, DLC2, 00 00`, tiếp đó `00 01`, `00 02`... Hai byte giống nhau ở các lần thử lại cùng một bộ đếm.
3. Receiver in `[RX] ... counter=...`, rồi yêu cầu phát `ID 0x037, DLC0`.
4. Sender chờ tối đa 500 ms cho phản hồi 0x037; nếu thiếu thì thử lại, tối đa 3 lần. Kết thúc lượt, chờ 1 giây rồi chuyển bộ đếm tiếp theo. Khi đủ hai node và tốt đường truyền, thường có một gói dữ liệu + một gói phản hồi mỗi khoảng 1 giây. Nếu thiếu phản hồi, mỗi lượt kéo dài hơn do timeout/retry.

Log `Submitted` chỉ báo thư viện đã chấp nhận yêu cầu truyền. `[APP ACK] Received...` là sender thực sự đọc được **frame phản hồi ứng dụng**, khác **bit ACK phần cứng của CAN**. Bit ACK phần cứng do node CAN hoạt động tự tạo; logic analyzer chỉ nghe không tạo ACK. Phản hồi DLC0 không chứa bộ đếm, nên đây chỉ là xác nhận đơn giản để test, không chứng minh phản hồi thuộc một bộ đếm cụ thể khi bus có gói trễ.

Normal mode cho phép MCP2515 **tự truyền lại ở phần cứng khi lỗi/thiếu ACK**. Vì vậy **MAX_ATTEMPTS=3 chỉ giới hạn lần gọi gửi ở ứng dụng**, không giới hạn tổng số lần phát vật lý; một node đơn lẻ có thể tạo nhiều xung/error và các buffer có thể bận. Muốn nhận và xác nhận hoàn chỉnh, cần cả Sender và Receiver cùng chạy 500 kbit/s. Nếu chỉ test với một module, dùng analyzer để xem thử phát và chấp nhận chưa thể có phản hồi ứng dụng. Thay bitrate/chuyển mức/nguồn không được giải quyết chỉ bằng tăng retry.

EFLG/TEC/REC giúp kiểm tra lỗi; khi lỗi đã khắc phục nhưng bộ điều khiển chưa phục hồi, RESET cả hai rồi test lại. Init lỗi sẽ được thử lại mỗi 2 giây. Mã dùng `setNormalMode()` như bài, không gọi hàm `setNormalOneShotMode()` có lỗi đã gặp ở autowp 1.3.1.

## 4. Logic analyzer

- Decoder **CAN: 500000 bit/s**, một bit **2 µs**. Không để 125000 từ bản test cũ. Capture 10–24 MHz nếu máy hỗ trợ, GND analyzer chung GND mạch.
- Đo RXD/TXD phía logic transceiver nếu tiếp cận được và analyzer chịu được mức điện áp đó; thường bỏ `Inverted`. CANH/CANL là đường vi sai, không mặc định giống đầu RXD logic.
- Đo CS/SCK/MOSI/MISO thì dùng **decoder SPI, mode 0, MSB first, CS active LOW**, clock **1 MHz**. Trên ESP32 **SCK=12/MISO=13**; Uno **SCK=D13/MISO=D12**.
- Nếu Serial chỉ có `Project name: tinyuf2` mà không có `TUTORIAL_CAN_TX/RX`, chưa thấy sketch này chạy; kiểm tra board/cổng/upload trước khi suy luận lỗi MCP2515.

## 5. Kiểm chứng

Đã build thành công ngày 19/11/2026 bằng Arduino CLI, esp32 2.0.17 / AVR 1.8.6 / autowp-mcp2515 1.3.1:

| Sketch | Board | Flash | RAM tĩnh |
|---|---|---:|---:|
| Sender_Test | ESP32-S3, CDC disabled | 278709 byte | 18888 byte |
| Receiver_Test | ESP32-S3, CDC disabled | 278349 byte | 18888 byte |
| Sender_Test | Uno | 5556 byte | 238 byte |
| Receiver_Test | Uno | 5074 byte | 240 byte |

Đã đối chiếu `test_config.h`/`can_board.h` giống nhau giữa hai sketch. Chưa nạp hoặc xác nhận xung/ACK trên phần cứng trong phiên này; build không thay thế kiểm tra đường CAN thực. Không thay code điều khiển robot hoặc GUI Windows, không cần GUI/frozen EXE smoke cho phần bổ sung firmware riêng này.
