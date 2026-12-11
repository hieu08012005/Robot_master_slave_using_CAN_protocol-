# Đọc AS5600 bằng ESP32-S3, xem trên Serial Monitor

**Test từng encoder riêng (10/11/2026):** mở [AS5600_Single_Test/AS5600_Single_Test.ino](AS5600_Single_Test/AS5600_Single_Test.ino). Bản này dùng Wire đọc một module, vẫn hiện góc khi cảnh báo nam châm, kèm STATUS/MD/ML/MH, AGC và MAG để chẩn đoán. Xem [hướng dẫn test từng cái](AS5600_Single_Test/README.md); mặc định SDA GPIO20, SCL GPIO19.

Mở `AS5600_UART/AS5600_UART.ino` trong Arduino IDE. Các file `.c` và `.h` cùng thư mục sẽ tự được biên dịch. Không cần cài thư viện AS5600 hoặc SoftwareWire.

Bạn mô tả 4 cảm biến nhưng liệt kê chân encoder 1–6, nên bản mặc định đọc **6 cảm biến**. Nếu chỉ dùng 4 con, sửa `#define ENCODER_COUNT 6` thành `4` trong `app_config.h`; lúc đó chỉ đọc SDA1–SDA4. Code chỉ đo góc và xuất văn bản lên Serial Monitor, không điều khiển động cơ.

## 1. Đấu dây theo cấu hình hiện tại

| Cảm biến | SDA trên ESP32-S3 | SCL trên ESP32-S3 |
| --- | --- | --- |
| Encoder 1 | GPIO20 | GPIO19 chung |
| Encoder 2 | GPIO21 | GPIO19 chung |
| Encoder 3 | GPIO47 | GPIO19 chung |
| Encoder 4 | GPIO48 | GPIO19 chung |
| Encoder 5 | GPIO45 | GPIO19 chung |
| Encoder 6 | GPIO0 | GPIO19 chung |

- Các dây SDA **tách riêng**, không nối chúng với nhau. Sáu AS5600 đều có địa chỉ I²C cố định `0x36`.
- Nối chung GND ESP32-S3 và GND các module. Dùng nguồn và mức logic **3.3 V** phù hợp với module. Với IC trần, đấu VDD5V/VDD3V3 và tụ đúng sơ đồ chế độ 3.3 V trong datasheet; không suy diễn cách đấu từ module khác.
- Mỗi SDA cần điện trở kéo lên 3.3 V riêng; đường SCL chung cũng cần kéo lên 3.3 V. Với dây ngắn có thể bắt đầu khoảng 4.7 kΩ, kiểm tra điện trở đã có trên module trước khi thêm. Không kéo SDA/SCL lên 5 V.
- Các điện trở SCL có sẵn trên sáu module sẽ mắc song song khi nối SCL chung. Ví dụ 6 × 4.7 kΩ tương đương khoảng 783 Ω. Cần kiểm tra dòng kéo xuống và sườn xung, có thể bỏ bớt điện trở SCL trên module để dùng một điện trở chung phù hợp.
- Nếu chân DIR có đưa ra ngoài, cố định DIR theo chiều quay mong muốn; không để nổi. Nam châm phải là loại từ hóa theo đường kính, đặt đúng trục chip. RAW ANGLE là vị trí trong một vòng, không đếm số vòng.

### Các chân cần chú ý trước khi nạp

**GPIO19 và GPIO20 là USB D−/D+ của ESP32-S3.** Khi dùng chúng cho encoder, không dùng cổng native USB/USB-OTG làm cổng nạp hay Serial Monitor. Dùng cổng nối qua chip USB–UART trên board (thường ghi UART/COM, xác định theo schematic/thiết bị COM thực tế). Nếu board không có cầu USB–UART, dùng adapter UART mức 3.3 V:

| ESP32-S3 | USB–UART adapter |
| --- | --- |
| GPIO43 / TX | RX |
| GPIO44 / RX | TX, dùng khi nạp |
| GND | GND |

Không nối đồng thời hai ngõ TX của hai adapter vào cùng RX ESP32. Không cấp hai nguồn khác nhau vào chân nguồn board. Chỉ xem dữ liệu thì cần TX ESP32 → RX adapter và GND; nạp bằng adapter còn cần đưa chip vào download mode theo board.

**GPIO0 và GPIO45 là chân strapping, được lấy mẫu trước khi chương trình chạy.** GPIO0 bị giữ LOW lúc reset có thể đưa chip vào download mode. GPIO45 bị SDA pull-up kéo HIGH có thể chọn điện áp flash 1.8 V trên các biến thể chưa cố định điện áp bằng eFuse, làm board dùng flash 3.3 V không boot. Không thể sửa lỗi này bằng code trong `setup()`. Không thay đổi eFuse chỉ để chạy sketch này.

Khuyến nghị chuyển SDA encoder 5 từ GPIO45 sang **GPIO4**, SDA encoder 6 từ GPIO0 sang **GPIO5**, rồi sửa:

```c
#define ENCODER_SDA_PINS {20, 21, 47, 48, 4, 5}
```

Nếu muốn dùng native USB về sau, phải chuyển cả SCL GPIO19 và SDA1 GPIO20 sang các GPIO còn trống phù hợp, rồi điều chỉnh chương trình/cấu hình USB. GPIO48 trên nhiều board còn nối LED RGB; không chạy code LED trên chân này khi đang dùng làm SDA4.

## 2. Nạp bằng Arduino IDE

1. Cài board package **esp32 by Espressif Systems** trong Boards Manager. Mã đã được kiểm tra với phiên bản ghi ở mục kiểm thử bên dưới.
2. Mở `AS5600_UART/AS5600_UART.ino` và chọn board **ESP32S3 Dev Module** hoặc cấu hình đúng board ESP32-S3 thực tế.
3. Chọn **USB CDC On Boot → Disabled**. Sketch chủ động báo lỗi biên dịch nếu bật CDC vì hai chân USB đang nối encoder.
4. Chọn **Upload Mode → UART0 / Hardware CDC** nếu menu có mục này, và chọn đúng **COM của cầu USB–UART**. Cách kết nối của dự án này dùng UART0, không dùng Hardware CDC qua chân 19/20.
5. Chọn dung lượng flash/PSRAM theo chữ in trên module và thông số board; ảnh pinout chưa đủ xác định dung lượng. Có thể để PSRAM Disabled nếu không cần.
6. Cắm đúng cổng USB–UART, chọn Port rồi Upload. Nếu không vào chế độ nạp được, kiểm tra dây GPIO0/45 trước; khi cần, giữ BOOT, nhấn RESET rồi thả BOOT theo hướng dẫn board.
7. Mở **Tools → Serial Monitor**, chọn **115200 baud**. Dữ liệu UART0 dùng **8N1**, TX GPIO43, RX GPIO44. Không cần gửi lệnh nào.

Không nạp tự động lên phần cứng bằng các script kiểm thử kèm theo.

## 3. Dữ liệu hiển thị

Mỗi khoảng 100 ms, một dòng chứa các encoder đang bật. Ví dụ rút gọn:

```text
AS5600 UART - ESP32-S3 - 115200 8N1
Channels=6 | SCL=GPIO19 | refresh=100 ms
t=100 ms | E1=90.000 deg raw=1024 [OK] | E2=-- [I2C_ERR] | ...
```

`...` chỉ là cách viết rút gọn trong ví dụ; chương trình in đủ tất cả kênh.

| Trạng thái | Ý nghĩa / cần kiểm tra |
| --- | --- |
| `OK` | Đọc I²C thành công, phát hiện nam châm và không có cờ yếu/mạnh |
| `I2C_ERR` | Không ACK một bước, SDA bị giữ LOW, hoặc SCL không lên HIGH trong thời hạn; kiểm tra nguồn/dây/pull-up |
| `NO_MAG` | I²C đọc được nhưng bit MD không phát hiện nam châm |
| `MAG_WEAK` | Bit ML báo nam châm quá yếu/xa |
| `MAG_STRONG` | Bit MH báo nam châm quá mạnh/gần |
| `INIT_ERROR` | Cấu hình GPIO không hợp lệ hoặc không khởi tạo được GPIO |

Khi không `OK`, Serial Monitor in `--` thay vì một góc dễ gây hiểu nhầm. Firmware đọc lại ở chu kỳ kế tiếp, không giữ góc cũ khi mất cảm biến. Với SCL chung bị chập LOW, mọi kênh đều lỗi; một SDA riêng bị chập LOW sẽ chỉ loại kênh đó nếu các đường khác vẫn hoạt động bình thường.

Đọc RAW ANGLE 12 bit từ `0x0C/0x0D`: `góc = raw × 360 / 4096`. Dải raw 0…4095 tương ứng 0…359.912° sau làm tròn ba chữ số. Số chữ số hiển thị không làm tăng độ phân giải cảm biến. Đây là góc trục encoder, chưa có offset zero, tỉ số truyền hoặc hiệu chuẩn khớp robot. STATUS được đọc riêng từ `0x0B`; hai giao dịch không phải cùng một thời điểm vật lý.

UART xuất văn bản đọc bằng mắt, **không phải khung NMEA DAT/HB/EMG hoặc lệnh MOVE của ứng dụng điều khiển robot**. Không dùng luồng này như dữ liệu điều khiển tương thích ứng dụng khi chưa bổ sung bộ mã hóa giao thức phù hợp.

## 4. Cấu trúc để nâng cấp

| File | Chức năng |
| --- | --- |
| `AS5600_UART.ino` | `setup()`, `loop()`, UART Arduino và lịch lấy mẫu |
| `app_config.h` | Số kênh, danh sách GPIO, baud rate, chu kỳ xuất |
| `platform_esp32.c/.h` | GPIO ESP-IDF chế độ open-drain, delay µs và kiểm tra trùng chân |
| `soft_i2c_parallel.c/.h` | START, repeated START, STOP, ACK/NACK, timeout và khôi phục bus |
| `as5600.c/.h` | Đọc thanh ghi, giải mã trạng thái nam châm và đổi raw sang góc |
| `uart_report.c/.h` | Tạo dòng văn bản, chặn gửi dòng bị cắt vì buffer thiếu |
| `tests/test_firmware.c` | Mô phỏng cảm biến ở mức cạnh SCL/SDA, kiểm tra lỗi và dữ liệu |
| `tests/run_tests.py` | Biên dịch và chạy kiểm thử C trên máy tính, không truy cập board |

Các module `.c` dùng C thuần; header có `extern "C"` để liên kết với file `.ino` biên dịch C++. Không dùng thư viện `Wire` vì cấu trúc dây có một SCL và nhiều SDA riêng. Cùng địa chỉ và thanh ghi được phát lên mọi SDA đồng thời; từng SDA được đọc độc lập. Không đổi SDA bằng cách liên tục gọi `Wire.begin()`.

`I2C_HALF_PERIOD_US=10` cho xung chậm (tối đa lý thuyết 50 kHz, thực tế thấp hơn do chi phí GPIO). Chương trình không dùng clock stretching vô hạn: chờ SCL lên HIGH tối đa theo `I2C_SCL_TIMEOUT_US`. Từng giao dịch kiểm tra SDA rảnh; nếu cần phát 9 xung và STOP để thử phục hồi trước khi đọc. Firmware chỉ đọc thanh ghi dữ liệu/trạng thái; không ghi cấu hình hoặc burn OTP AS5600.

## 5. Kiểm thử

Chạy host tests với Python và GCC trong PATH:

```powershell
python tests/run_tests.py
```

Biên dịch bằng Arduino CLI nếu có board package ESP32 cài sẵn:

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32s3:CDCOnBoot=default,USBMode=hwcdc,UploadMode=default --build-path .build/esp32s3 AS5600_UART
```

Build output, cache và binary kiểm thử nằm trong `.build/`, không đưa vào Git. Kết quả kiểm thử thực tế được ghi ở `VALIDATION.md`. Chưa thể xác nhận độ ổn định điện, nam châm hay góc thực tế nếu chưa thử trên ESP32-S3 và các cảm biến đã đấu dây.

## Tài liệu gốc

- [Datasheet AS5600, ams OSRAM](https://look.ams-osram.com/m/7059eac7531a86fd/original/AS5600-DS000365.pdf): địa chỉ, thanh ghi, nguồn, timing và cờ MD/ML/MH.
- [UART Arduino ESP32, Espressif](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/serial.html).
- [Kết nối USB/UART ESP32-S3, Espressif](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/get-started/establish-serial-connection.html): GPIO19/20 và cầu USB–UART.
- [Schematic checklist ESP32-S3, Espressif](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html): nguồn flash, eFuse và GPIO45.
