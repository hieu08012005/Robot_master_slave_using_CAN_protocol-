# Master 101: 7 AS5600, MCP2515 CAN, Wi-Fi/WebSocket

**25/11/2026:** tự bắt đầu một lần sau zero + slave sẵn sàng liên tục 3 giây, giữ HOME 3 giây rồi theo encoder. Tốc độ 1°/40 ms, STOP/lỗi vẫn khóa tới thao tác cho phép mới. Xem [trình tự chạy và giới hạn HOME](../../../docs/archive/can101-operation.md).

**Sửa UART ngày 23/11/2026:** `HardwareSerial.begin()` nhận **RX trước TX**. Code cũ gọi `43,44` bị đảo chân, khiến ROM vẫn in nhưng log chương trình/nhận lệnh qua USB–UART không hoạt động đúng. Đã sửa thành `UART_RX_PIN, UART_TX_PIN` = **44,43**. Lỗi này giải thích mất log ứng dụng; chưa xác nhận riêng trạng thái Wi-Fi vật lý. Cần nạp lại sketch. Có thể kiểm tra Serial riêng bằng [Serial_Boot_Test](../../diagnostics/Serial_Boot_Test/README.md).

Mở `code_master_101.ino` trong Arduino IDE. Nạp cho **ESP32-S3**. Nạp bản tương ứng `../code_slave_101/code_slave_101.ino` cho **Arduino Uno ATmega328P**. Hai sketch có đủ file `.c/.h` riêng và phải cập nhật đồng bộ `protocol.c/.h`, `can_io.h` khi thay giao thức.

Đã đọc code gốc `E:\code_robot6_dof\code_uno_robot_6_dof\ArmRobot.ino`. Giữ nguyên lệnh ứng dụng ASCII **`MOVE J0 J1 J2 J3 J4 J5 J6 J7 stepDelay\n`**, quy ước robotAngle tương đối, HOME và cách đổi PWM. CAN cổ điển chỉ chở tối đa 8 byte/gói nên chuỗi này được phân mảnh và ghép lại, không thể đặt nguyên dòng MOVE vào một gói CAN. Không sửa code Uno gốc.

## 1. Đấu master

### Không thấy Wi-Fi — bổ sung 17/11/2026

Mạng mong đợi là **Robot6DOF-101**, kênh 1, SSID không ẩn, Wi-Fi 2.4 GHz. Không cần CAN hoặc lấy HOME xong để phát AP. Firmware mới khởi tạo Wi-Fi trước CAN/encoder, kiểm tra kết quả, thử lại sau 3 giây nếu lỗi và in log UART0 115200 qua cổng USB–UART:

```text
[BOOT] MASTER101 setup entered
[WIFI] Starting visible AP on channel 1...
[WIFI] AP_OK SSID=Robot6DOF-101 IP=192.168.4.1 channel=1 hidden=0
[WEB] HTTP=80 WebSocket=81 ready
[CAN] init=OK
[ENC] init=OK
[RUN] uptime=... AP=1 ...
```

`[WIFI] ERROR` cho biết bước thất bại; `AP_OK` chỉ xác nhận API thành công, vẫn cần kiểm tra bằng điện thoại thật. Nếu chỉ thấy log ESP-IDF tới `Starting scheduler` mà không có `[BOOT]`, chưa xác nhận chương trình vào `setup()`; kiểm tra đúng sketch/board/port, nhấn RESET và lấy toàn bộ log kể cả crash/reset lặp. Không kết luận nguồn hay GPIO35 chỉ từ log này.

Để cô lập: tắt nguồn, tháo encoder và MCP2515, cấp ESP32 riêng bằng cáp USB tốt qua cổng USB–UART. Nạp sketch **`../WiFi_Test_101/WiFi_Test_101.ino`**; nó chỉ phát AP và trang HTTP báo Wi-Fi OK, không cấu hình chân encoder/CAN. Nếu test riêng phát được nhưng master đầy đủ không phát, nối lại từng phần khi tắt nguồn, kiểm tra điểm log cuối và nguồn/chân/bộ nhớ. Không nạp bản test lên master khi slave đang được cho phép chạy. Nếu dùng N16R8/N8R8 có Octal PSRAM, xác minh GPIO35 trước khi nối E7; đổi chân phù hợp theo schematic. Không đổi GPIO chỉ để thử khi chưa sửa dây tương ứng.

Nên dùng board package **esp32 2.0.17** đã build kiểm tra. Log người dùng gửi báo IDF v4.4.3 và chưa có log ứng dụng; không đủ xác định phiên bản board package hoặc nguyên nhân mất AP.

### Không thấy xung CAN/SPI — sửa 18/11/2026

Đã tái hiện lỗi với source thư viện **autowp-mcp2515 1.3.1** đang cài: `setNormalOneShotMode()` so sánh `CANSTAT & 0xE0` với `0x08` (bit OSM ở CANCTRL), nên trả lỗi dù chip đã vào normal/one-shot. Code cũ nhận `CAN init=FAILED`, sau đó bỏ qua polling/gửi định kỳ; vì vậy có thể chỉ thấy SPI lúc khởi động rồi im. Bản sửa trong `can_io.h` của **cả master và slave** gọi normal mode rồi bật và đọc lại OSM ở CANCTRL; đồng thời xác nhận CANSTAT normal. Vẫn giữ one-shot, không bật tự phát lại lệnh MOVE. Không cần sửa thư viện cài chung. Nạp lại cả hai sketch.

Sau RESET phải có `[BOOT] MASTER101 setup entered` và `[CAN] init=OK` trên master; Uno cũng in `[CAN] init=OK`. Nếu chỉ có `Project name: tinyuf2` / `Loaded app ... 0x410000` như log đã gửi, log đó đang chạy TinyUF2, chưa chứng minh firmware robot chạy. Kiểm tra đúng board thực tế, sketch, cổng nạp và kết quả upload trước khi đo ngoại vi; không tự đổi/ghi đè bootloader khi chưa xác định board.

Master khi đang khóa vẫn **yêu cầu gửi STOP ID 0x080, data E5 7A mỗi 50 ms**, miễn CAN khởi tạo tốt và vòng lặp chạy. Không cần cho phép chuyển động để có lưu lượng này. Uno yêu cầu gửi status ID 0x300 mỗi 100 ms, kèm telemetry. Lệnh MOVE có sau zero + lần tự bắt đầu boot (hoặc PREPARE sau dừng); slave tự bật PWM khi nhận đủ MOVE hợp lệ và heartbeat mới. Việc API chấp nhận gửi không xác nhận slave đã nhận; cần node CAN hoạt động để ACK, nguồn/termination/tốc độ đúng và không bus-off.

Đo theo thứ tự, GND logic analyzer nối GND mạch, lấy mẫu 10–24 MHz nếu máy hỗ trợ, bắt đầu capture **trước khi RESET**:

1. Đo **CS GPIO10 và SCK GPIO12** trên ESP32 (Uno: D10/D13). Nếu cả hai không hoạt động cả lúc RESET, kiểm tra firmware đang chạy, đúng chân và cấu hình capture trước.
2. Đo MOSI GPIO11 và MISO GPIO13 trên ESP32 (**Uno MISO là D12**). Dùng decoder **SPI mode 0, MSB first**, CS active LOW, clock khoảng 1 MHz. MISO là dữ liệu trả về; đọc byte 0 có thể không có cạnh nên không thể kết luận chỉ bằng một đường MISO phẳng. SO/MISO chỉ được chip điều khiển trong giao dịch đọc; ngoài CS active có thể high-impedance.
3. Nếu CS/SCK/MOSI hoạt động nhưng init FAILED: kiểm tra nguồn module, GND, SI↔MOSI, SO↔MISO, CS, chuyển mức SPI và thạch anh. Module TJA1050 thường cấp 5 V; MISO về ESP32 cần hạ mức 3.3 V.
4. Khi SPI/init đã tốt, đo phía logic **TXCAN/RXCAN của MCP2515** (TXD/RXD của TJA1050 nếu tiếp cận được) bằng decoder **CAN 125000 bit/s**, không đảo mức cho RXD thông thường. Xác nhận ngưỡng/điện áp chịu được của analyzer trước khi nối phía 5 V. CANH/CANL là tín hiệu vi sai, không mặc định cắm vào ngõ logic thường rồi đọc như RXD. Nếu TXD có lưu lượng mà bus không có, kiểm tra transceiver/nguồn/standby theo module; nếu có lưu lượng nhưng lỗi ACK, kiểm tra đầu CAN thứ hai, H/L, 8 MHz/125 kbit/s và hai điện trở cuối bus.

Regression mới liên kết wrapper dự án với **source autowp thật**, mô hình thanh ghi/SPI: tái hiện lỗi cũ, kiểm tra normal+OSM, bitrate, gửi STOP/TX, hủy MOVE, module vắng và trường hợp OSM không ghi được. Đây là test phần mềm, không thay phép đo phần cứng.

| Tín hiệu | ESP32-S3 | Ghi chú |
|---|---|---|
| SDA encoder E1…E7 | 20, 21, 47, 48, 45, 0, 35 | Giữ cách đấu đã test; 7 SDA tách biệt |
| SCL cả 7 encoder | 19 | Chung clock, pull-up 3.3 V |
| MCP2515 CS | GPIO10 | Qua chuyển mức 3.3 → 5 V |
| MCP2515 SI/MOSI | GPIO11 | Qua chuyển mức 3.3 → 5 V |
| MCP2515 SCK | GPIO12 | Qua chuyển mức 3.3 → 5 V |
| MCP2515 SO/MISO | GPIO13 | Qua chuyển mức 5 → 3.3 V |
| MCP2515 INT | Không nối | Firmware polling, không cần thêm chân |
| USB–UART log | TX43/RX44 | 115200/8N1, không dùng làm dây liên lạc robot |

MCP2515 + **TJA1050, thạch anh 8 MHz**, tốc độ CAN cố định **125 kbit/s**, SPI **1 MHz**, mode 0. Nguồn module TJA1050 thông thường là **5 V**; không cấp 3.3 V cho toàn bộ module 5 V rồi giả định TJA1050 hoạt động đúng. Phía ESP32 cần **bộ chuyển mức phù hợp SPI push-pull** cho CS/SCK/MOSI/MISO. Không nối SO/MISO 5 V trực tiếp vào GPIO ESP32 và không mặc định 3.3 V đáp ứng ngưỡng đầu vào MCP2515 đang cấp 5 V. Nếu module đã có chuyển mức tích hợp, xác minh schematic trước. Các module BSS138 dành I²C không phải lựa chọn mặc định cho SPI này.

Nguồn encoder/pull-up vẫn 3.3 V; chung GND các phần. SCL pull-up của 7 module mắc song song: kiểm tra điện trở tương đương và chất lượng dây. Không cấp servo từ chân 5 V Uno hoặc 3.3 V ESP32; servo dùng nguồn riêng phù hợp tải, GND chung.

GPIO35 có thể bị bộ nhớ Octal chiếm trên một số ESP32-S3; chỉ dùng nếu board của bạn cho phép. GPIO0/45 ảnh hưởng boot tùy module. Nếu cần đổi SDA, sửa `ENCODER_SDA_PINS` trong `app_config.h`; không dùng các chân SPI 10–13. GPIO48 có thể nối LED RGB trên board; không chạy LED khi dùng SDA4.

## 2. Đấu slave Uno

| Tín hiệu | Uno | Ghi chú |
|---|---|---|
| MCP2515 CS | D10 | SPI chip select |
| MCP2515 SI/MOSI | D11 | SPI phần cứng |
| MCP2515 SO/MISO | D12 | SPI phần cứng |
| MCP2515 SCK | D13 | SPI phần cứng |
| MCP2515 INT | Không nối | Polling |
| MCP2515 VCC/GND | 5 V/GND | Uno và module cùng logic 5 V |
| PCA9685 SDA/SCL | A4/A5 | Địa chỉ 0x40, I²C 400 kHz |
| PCA9685 OE | D5 | **Thêm pull-up 10 kΩ từ OE lên 5 V**, kiểm tra/loại bỏ pull-down mạnh trên module nếu có |
| STOP nối dây tùy chọn | D3 → tiếp điểm NC → GND | Mặc định không dùng; chỉ cần đóng khi USE_PHYSICAL_STOP=1 |
| D4 | Không dùng | Không cần nút ARM ở bản mới |

OE HIGH tắt xung PCA9685 khi khởi động/reset hoặc lỗi PWM. Pull-up ngoài đảm bảo OE không trôi LOW khi Uno reset. Đầu ra servo dùng CH0…CH7 giống code gốc. D0/D1 chỉ dành Serial Monitor 115200, không nhận lệnh chuyển động ở bản CAN này.

Nối CANH ↔ CANH, CANL ↔ CANL, GND ↔ GND giữa hai module. Dùng đôi dây xoắn H/L, đặt **120 Ω giữa H/L ở mỗi đầu bus** (tổng hai điện trở), kiểm tra jumper termination đã có để tránh lắp dư. Với hai đầu đã tắt nguồn, điện trở H–L thường xấp xỉ 60 Ω.

## 3. Cài thư viện và nạp

Đã build với:

- esp32 by Espressif Systems **2.0.17**, Arduino AVR Boards **1.8.6**.
- **autowp-mcp2515 1.3.1**.
- **WebSockets 2.7.2** (Markus Sattler / Links2004), chỉ master cần.
- **Adafruit PWM Servo Driver Library 3.0.3**, **Adafruit BusIO 1.17.4**, chỉ slave cần.

Cài bằng Library Manager. Không cần thư viện AS5600 riêng. Master chọn **ESP32S3 Dev Module**, **USB CDC On Boot: Disabled**, chọn dung lượng flash/PSRAM đúng module. Nạp và xem log qua cổng **USB–UART**, không qua native USB GPIO19/20 đang nối encoder. Slave chọn **Arduino Uno**. Tên thư mục và tên .ino chính đã khớp để Arduino IDE nhận diện.

## 4. Lấy HOME và bắt đầu

1. Lắp master và slave ở tư thế thẳng tương ứng HOME cơ khí. Nguồn, chiều servo và giới hạn cơ khí phải phù hợp code gốc.
2. Bật slave: nạp các giá trị HOME vào PCA9685 nhưng **giữ OE HIGH và khóa chuyển động tới MOVE hợp lệ kèm heartbeat mới**. Điều này tránh reset Uno tự phát lệnh HOME khi hệ đang ở tư thế khác.
3. Bật master, giữ cả 7 khớp đứng yên. Chờ 3 giây, sau đó 50 mẫu liên tục (~1 giây) báo `OK`, biến động mỗi kênh không quá ±8 raw tick quanh mẫu đầu. Mẫu lỗi/di chuyển làm lấy mốc lại. Zero chỉ lưu RAM.
4. Kết nối Wi-Fi **Robot6DOF-101**, mật khẩu mặc định **robot101can**; mở **http://192.168.4.1**. Trình duyệt dùng WebSocket cổng 81, không cần Internet. Có thể đổi tên/mật khẩu trong `network_config.h`; đây là AP cục bộ, không mở cổng ra Internet.
5. Khi 7 cảm biến tốt, zero đủ 50/50, AP sẵn sàng và CAN có slave/PWM tốt liên tục 3 giây, master tự gửi heartbeat + HOME một lần. Khi slave báo armed, giữ HOME 3 giây rồi theo encoder. Sau STOP/lỗi cần **Cho phép master gửi lại** hoặc Serial START; không tự mở lại.
6. Slave tự chạy sau lệnh CAN đầy đủ, đúng CRC/session/giới hạn và heartbeat mới. Không cần nút D3/D4 mặc định; nếu USE_PHYSICAL_STOP=1 thì NC D3 phải đóng. Giữ master ở HOME khi bắt đầu và thử nhỏ từng trục trước.

Đây là lấy mốc tương đối: tư thế encoder khởi động = robotAngle 0. Không tự xác định chiều quay hoặc tỉ số truyền; `ENCODER_DIRECTIONS` và `ENCODER_GAINS` mặc định +1 và 1:1, phải đối chiếu cơ khí. E1…E7 ánh xạ J0, J1/J2, J3, J4, J5, J6, J7. Sai chiều thì đổi +1↔−1 cho đúng encoder và lấy HOME lại. Chênh lệch được tính trong [-180°,180°); nếu trục encoder quay nhiều vòng cần thiết kế theo dõi vòng trước khi dùng.

| Khớp | HOME servo (`zero`) | Chiều servo | Giới hạn robotAngle gửi |
|---|---:|---:|---|
| J0 | 83 | +1 | -80…97° |
| J1 | 100 | -1 | -30…30° |
| J2 | 100 | +1 | Bằng J1 |
| J3 | 83 | +1 | -43…67° |
| J4 | 82 | +1 | -73…91° |
| J5 | 82 | +1 | -77…78° |
| J6 | 82 | +1 | -74…89° |
| J7 | 84 | +1 | -76…87° |

Vai giới hạn -30…30 là giao hai servo vai; Base tối đa 97 vì hàm PWM gốc kẹp servo ở 180°. Giữ oscillator PCA9685 **27 MHz**, servo **50 Hz**, pulse **150…460** như code gốc. Servo chưa được đo hiệu chuẩn lại trong phiên này.

## 5. CAN và xử lý chuyển động

Xem `PROTOCOL.md` cho định dạng gói chi tiết. Chuỗi ứng dụng vẫn ví dụ:

```text
MOVE 10 15 15 -20 5 0 30 10 10
```

Có **LF** cuối dòng. Không thêm NMEA DAT/HB/EMG vào chuỗi. CRC/session nằm ở lớp đóng gói CAN, không thay nội dung MOVE. Hai chương trình mới phải đi cùng nhau; code Uno UART gốc không thể nhận MCP2515 nếu chưa nạp firmware mới.

Master lấy mẫu mục tiêu ~50 Hz, gửi một pose mới nhất khoảng 10 Hz. Không xếp hàng lịch sử động tác. Một chuỗi đang truyền được hoàn tất với snapshot nhất quán, chuỗi tiếp theo lấy pose mới nhất. Mỗi gói cách tối thiểu 3 ms để Uno có thời gian đọc buffer MCP2515. One-shot tránh bộ CAN tự giữ và phát lại lệnh chuyển động sau khi dây được cắm lại; gói lỗi/mất làm hủy cả chuỗi hoặc khóa.

Slave ghép trọn chuỗi, xác minh thứ tự/session/CRC/9 số/giới hạn/J2=J1, rồi thay mục tiêu hiện tại. Nội suy 1° mỗi `stepDelay` (mặc định 10 ms, 5…40 ms), **không dùng vòng while di chuyển chặn**. Kẹp J7 cập nhật sau khi tay đến mục tiêu như code gốc; nếu master di chuyển liên tục, kẹp có thể chờ tới khi tay ổn định.

Web hiện raw/góc tuyệt đối và trạng thái 7 encoder, góc mục tiêu master, góc PWM Uno báo về, trạng thái CAN/khóa. **Góc PWM không phải góc đo thực của slave**; chưa có cảm biến feedback tại slave. Khi dữ liệu cũ/mất WebSocket, màn hình hiện cảnh báo và ẩn số tương ứng. Wi-Fi chạy task riêng, không chặn vòng lấy mẫu/CAN. Mất trang web không tự dừng chế độ master bằng tay; nếu cần dừng khi Wi-Fi mất phải bổ sung yêu cầu vận hành đó.

## 6. Dừng và khôi phục

- Bấm **DỪNG KHẨN CẤP** trên web: master khóa gửi MOVE, hủy phần chưa gửi, phát STOP ưu tiên CAN. Slave hủy mục tiêu chờ và **giữ góc PWM cuối đã phát**. UI phân biệt “đã yêu cầu” và “slave báo khóa”.
- STOP D3 là tùy chọn: USE_PHYSICAL_STOP=0 mặc định không cần nút; khi =1, nhấn hoặc đứt dây NC sẽ khóa.
- Một encoder lỗi/từ trường yếu/mạnh, CAN lỗi/overflow, master quá hạn mẫu hoặc mất slave: master khóa. Slave độc lập khóa nếu quá **500 ms thiếu heartbeat mới hoặc thiếu MOVE hoàn chỉnh mới**. Heartbeat/pose lặp số thứ tự không gia hạn độ mới.
- STOP/watchdog không được heartbeat tự xóa. Khắc phục lỗi, giữ master ổn định, bấm cho phép master trên web, slave tự chạy khi nhận heartbeat và MOVE hợp lệ mới. Không cần ARM, không phát lại chuỗi cũ; heartbeat đơn lẻ không mở khóa.
- Khi lỗi I²C/PWM, Uno đưa OE HIGH, khóa vĩnh viễn cho phiên đó; kiểm tra phần cứng rồi khởi động lại từ HOME.
- Uno có watchdog MCU 1 giây (cần bootloader Uno Optiboot phù hợp), OE pull-up ngoài tắt xung trong reset. Reset một board giữa phiên: đặt lại cả hai về HOME, bật lại theo quy trình; master không thể biết góc vật lý của slave sau reset.

**Nút web là dừng bằng phần mềm, không phải mạch E-stop an toàn được chứng nhận.** CAN/Wi-Fi có thể lỗi. Giữ PWM dừng thay đổi lệnh nhưng servo vẫn có thể tiếp tục tới góc cuối đã nhận; không có encoder slave để xác nhận dừng cơ khí. Gripper nhận setpoint tức thời theo code gốc. Với yêu cầu dừng vật lý, dùng nút khẩn cấp phần cứng cắt/khống chế nguồn truyền động và cơ cấu giữ tải phù hợp; tắt xung/nguồn có thể làm tay robot mất lực giữ. Không dùng nút web thay cho mạch đó.

## Tài liệu và kiểm thử

- `../../tests/run_tests.py`: host tests C cho giao thức, ghép gói, CRC, stop/rearm/watchdog/calibration.
- `../../tests/web_smoke.cjs`: Chrome headless với WebSocket giả lập, kiểm tra desktop/mobile và trạng thái STOP. Không truy cập robot thật.
- `VALIDATION.md`: kết quả build/test và giới hạn.
- [Microchip MCP2515 datasheet](https://ww1.microchip.com/downloads/aemDocuments/documents/APID/ProductDocuments/DataSheets/MCP2515-Family-Data-Sheet-DS20001801K.pdf).
- [NXP TJA1050 datasheet](https://www.nxp.com/docs/en/data-sheet/TJA1050.pdf).
- [Adafruit PCA9685 pinouts/OE](https://learn.adafruit.com/16-channel-pwm-servo-driver/pinouts).
- [Espressif ESP32-S3 pin restrictions](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html).
