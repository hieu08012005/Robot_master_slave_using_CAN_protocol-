# Test CAN độc lập — ESP32-S3 / Uno + MCP2515

Mở **CAN_Test_101.ino** trong Arduino IDE. Đây là sketch test riêng, không đọc encoder, không Wi-Fi, không điều khiển servo. Test sử dụng normal mode + one-shot để **thật sự phát ra bus**, không dùng loopback nội bộ. Cấp nguồn riêng cho phần thử CAN; vô hiệu hóa truyền động khi thay firmware robot bằng bản test.

## Chân nối

| MCP2515 | ESP32-S3 mặc định | Uno nếu dùng làm node thứ hai |
|---|---|---|
| CS | GPIO10 | D10 |
| SI / MOSI | GPIO11 | D11 |
| SO / MISO | GPIO13 | D12 |
| SCK | GPIO12 | D13 |
| INT | Không nối | Không nối |
| VCC | 5 V đối với module TJA1050 5 V | 5 V |
| GND | GND chung | GND chung |

Phía ESP32 dùng chuyển mức **phù hợp SPI push-pull** giữa logic 3.3 V và module 5 V, đặc biệt MISO phải hạ về 3.3 V; không nối MISO 5 V trực tiếp vào GPIO ESP32. Kiểm tra schematic nếu module đã có chuyển mức. Module MCP2515 dùng **thạch anh 8 MHz**, CAN **125 kbit/s**, SPI **1 MHz/mode 0**. Giữ đúng các chân trên, không nhầm SCK/MISO giữa ESP32 và Uno.

## Cài và nạp

- Thư viện **autowp-mcp2515 1.3.1**. Nếu báo thiếu `mcp2515.h`, cài qua Library Manager.
- ESP32-S3: chọn **ESP32S3 Dev Module**, dung lượng flash/PSRAM đúng module, **USB CDC On Boot: Disabled**, nạp/xem Serial qua cổng **USB–UART**. Chỉ chọn board này khi phần cứng thực tế là DevKit ESP32-S3 tương ứng; không suy ra model board chỉ từ log TinyUF2.
- Serial Monitor **115200**, nhấn RESET một lần sau upload. Phải thấy `[BOOT] CAN_TEST101`, sau đó `[CAN] init=OK`.
- Có thể nạp **cùng sketch này** cho Arduino Uno bằng cách chọn **Arduino Uno**. Sketch tự đổi chân SPI và ID cho Uno. Không cần PCA9685/nút ARM/encoder.

## Frame liên tục

ESP32 lần lượt gửi **ID chuẩn 11 bit 0x123, 0x124, 0x125**, mỗi **100 ms một frame**, DLC=8, không RTR. Uno dùng 0x321/0x322/0x323 nếu nạp cùng sketch. Thay `TEST_SEND_MS` trong `test_config.h` để đổi chu kỳ; giá trị tối thiểu thực tế còn phụ thuộc thời gian frame và Serial.

```text
ID 0x123 DATA AA 55 F0 0F 00 00 00 00
ID 0x124 DATA AA 55 F0 0F 01 00 00 00
ID 0x125 DATA AA 55 F0 0F 02 00 00 00
ID 0x123 DATA AA 55 F0 0F 03 00 00 00
...
```

Bốn byte cuối là bộ đếm 32 bit little-endian. ID test khác ID chuyển động CAN101, không mang lệnh MOVE.

**Một module vẫn có thể phát thử để quan sát xung**, nhưng cần node CAN thứ hai đang hoạt động, cùng tốc độ để ACK. Logic analyzer chỉ nghe **không ACK**. Thiếu ACK có thể thấy Error/ACK error; không phải cứ có Error là frame bị tạo sai. Chế độ one-shot chỉ thử một lần mỗi chu kỳ, tránh tự phát lại liên miên; sketch tiếp tục tạo frame mới dù lần trước lỗi. Nếu bus-off, sketch báo rồi thử khởi tạo lại sau 2 giây. Với bus bị ngắn mạch/sai nguồn/không có mức recessive hợp lệ, không bảo đảm TX thực sự ra ngoài.

Để test hoàn chỉnh: nạp cùng sketch vào ESP32 và Uno, nối **CANH↔CANH, CANL↔CANL, GND chung**, dùng **120 Ω giữa H/L ở mỗi đầu** (hai đầu tắt nguồn thường đo ~60 Ω). Hai MCP2515 ở normal/one-shot sẽ tự ACK frame hợp lệ của nhau. Khi thành công có log `[TX RESULT] ACKED` và `[RX]` của node kia. ACK chỉ xác nhận tầng CAN, không xác nhận một ứng dụng robot đã xử lý lệnh.

## Đọc Serial và logic analyzer

`[TX ATTEMPT]` nghĩa là đã yêu cầu truyền, **không phải đã ACK**. Sketch đọc TXREQ, TX0IF và các cờ TXERR/ABTF/MLOA để báo kết quả; timeout 20 ms sẽ hủy TXREQ. Mỗi giây in số lần thử/ACK/lỗi cùng thanh ghi CANCTRL/CANSTAT/CNF1/2/3/EFLG/TEC/REC/TXB0/interrupt. Đúng 8 MHz–125 kbit/s có CNF1/2/3 = **01/B1/85**; CANCTRL normal+OSM có `(CTRL & E8)=08`, CANSTAT normal có `(STAT & E0)=00`. Không nhất thiết toàn byte STAT luôn bằng 00 vì chứa mã ngắt.

- Bắt đầu capture trước RESET, sample rate **10–24 MHz** nếu máy hỗ trợ, nối GND analyzer vào GND mạch.
- Đo **CS/SCK/MOSI/MISO**: decoder **SPI mode 0, MSB first, CS active LOW**, clock 1 MHz. Không dùng decoder CAN cho MISO.
- Đo **RXD/TXD phía logic của TJA1050** nếu tiếp cận được: decoder **CAN 125000 bit/s**, thường không đảo mức; một bit dài **8 µs**. Kiểm tra analyzer chịu được điện áp phía module trước khi kẹp. CANH/CANL là đường vi sai; không mặc định đo bằng đầu logic thường như RXD.
- `init=FAILED`: kiểm tra nguồn/module, đúng chân SPI, GND, chuyển mức. Sketch tự thử lại sau 2 giây, nên CS/SCK sẽ có giao dịch lặp để đo. Đọc cấu hình về toàn FF/00 thường gợi ý cần kiểm tra SPI/nguồn; không chỉ dựa một đường MISO phẳng để kết luận.
- Chỉ thấy `Project name: tinyuf2`, không có `[BOOT] CAN_TEST101`: chưa thấy sketch test đang chạy; kiểm tra board/cổng/upload trước.

Bản test tránh lỗi `setNormalOneShotMode()` trong autowp 1.3.1: vào normal, bật riêng CANCTRL.OSM và đọc lại để xác nhận. Không sửa thư viện cài chung.

## Kiểm chứng

Đã biên dịch bằng Arduino CLI với esp32 2.0.17 / Arduino AVR Boards 1.8.6 và autowp-mcp2515 1.3.1: ESP32-S3 (CDC disabled) **280265 byte flash / 18912 byte RAM**, Uno **6598 byte flash / 251 byte RAM**. Chưa nạp board hoặc xác nhận tín hiệu/ACK trên phần cứng trong phiên này.
