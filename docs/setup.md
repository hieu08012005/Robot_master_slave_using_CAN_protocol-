# Hướng dẫn thiết lập mô hình thực nghiệm robot 6 DOF

Cập nhật ngày 05/12/2026. Dành cho người lắp đặt và vận hành mô hình tay master dùng 7 encoder, robot slave dùng 8 servo và ứng dụng Robot6DOF trên Windows.

Cấu hình thực nghiệm chính gồm hai laptop kết nối qua Tailscale, ESP32-S3 tại tay master, Nano Classic A làm cầu USB–CAN và Uno B điều khiển robot. Thực hiện kiểm tra logic khi chưa cấp nguồn servo, sau đó thử chuyển động nhỏ tại bàn trước khi vận hành từ hai địa điểm. Mỗi bước bên dưới có dấu hiệu đạt để người thực hiện biết khi nào được chuyển sang bước tiếp theo.

## 1 Phạm vi và cách chọn cấu hình

| Cấu hình | Phần cứng và phần mềm | Khi sử dụng |
|---|---|---|
| Cục bộ | Một laptop → USB–UART ESP32-S3 → MCP2515 → CAN → MCP2515 → Uno B → PCA9685 | Kiểm tra robot tại bàn; cần module CAN và chuyển mức SPI phù hợp ở ESP |
| Internet | Laptop Master + ESP32-S3 → Tailscale → laptop Slave + Nano A → CAN → Uno B → PCA9685 | Mô hình thực nghiệm chính của tài liệu |
| Smoke phần mềm | PC Windows, Python hoặc EXE; UART/camera giả và loopback | Kiểm tra phần mềm trước khi nối robot |

Màn hình mặc định của app có ba lựa chọn **Cục bộ**, **Internet – Master**, **Internet – Slave**. Không dùng `--network-control` hoặc `--uart-move` để điều khiển firmware UART101 của mô hình này: đó là hai màn hình với giao thức riêng.

Nếu chưa có phần cứng CAN phù hợp cho ESP32-S3, có thể đi thẳng theo cấu hình Internet và đặt hai laptop cạnh nhau trong lần thử đầu. Cả hai vẫn dùng địa chỉ Tailscale.

## 2 Sơ đồ bố trí mô hình

```text
PHÍA NGƯỜI ĐIỀU KHIỂN                       PHÍA ROBOT

Tay master 6 khớp + kẹp                      Camera USB → laptop Slave
        │ 7 encoder AS5600                                      │
        ▼                                                      │
ESP32-S3 ⇄ USB–UART ⇄ laptop Master                            │
                          ╰──── UDP qua Tailscale ────╮         │
                                                     ▼         │
                                                laptop Slave ◄─╯
                                                     ⇅ USB
                                                Nano Classic A
                                                     ⇅ SPI
                                                MCP2515 A
                                                     ⇅ CANH/CANL/GND
                                                MCP2515 B
                                                     ⇅ SPI
                                                Arduino Uno B
                                                     ⇅ I2C và OE
                                                PCA9685 CH0…CH7
                                                     │ tín hiệu PWM
                                                8 servo trên robot

Nguồn DC servo riêng → nhánh ngắt nguồn công suất → V+ / phân phối servo
GND nguồn servo nối GND điều khiển theo sơ đồ nguồn của mô hình.
```

Trong cấu hình Internet, Nano A là nguồn lệnh CAN duy nhất tại robot. Nếu chuyển từ cấu hình cục bộ, STOP và ngắt phiên cũ trước, sau đó tách đầu CAN của ESP khỏi bus robot. Không để ESP và Nano A cùng phát lệnh điều khiển.

Uno B gắn với robot; Nano A là cầu nối bổ sung. USB của Uno B chỉ phục vụ nạp chương trình hoặc xem log, không phải cổng điều khiển chính của app Slave.

## 3 Thiết bị và thông tin cần chuẩn bị

| Hạng mục | Số lượng | Yêu cầu |
|---|---:|---|
| Laptop Windows x64 | 2 | Có USB, cùng phiên bản Robot6DOF, kết nối được Tailscale |
| ESP32-S3 | 1 | Có USB–UART; các GPIO encoder phải dùng được trên đúng biến thể board |
| Tay master và AS5600 | 1 bộ / 7 encoder | Sáu khớp và một kẹp; nam châm và gá encoder ổn định |
| Arduino Nano Classic | 1 | ATmega328P, logic 5 V; không thay bằng Nano ESP32 hoặc Nano 33 |
| Arduino Uno B | 1 | Điều khiển PCA9685 và nhận CAN |
| MCP2515 có transceiver CAN | 2 | Cấu hình này dùng module 5 V, thạch anh 8 MHz ở hai đầu |
| PCA9685 | 1 | Địa chỉ I2C 0x40; có OE; CH0…CH7 nối đúng servo |
| Servo và cơ cấu robot | 8 servo | Đế, hai servo vai, khuỷu, ba trục cổ tay và kẹp |
| Nguồn DC servo | Theo mô hình | Điện áp đúng từng servo, dòng đủ tải, dây và phân phối nguồn phù hợp |
| Ngắt nguồn công suất servo | 1 | Người cạnh robot thao tác được ngay; tách khỏi STOP phần mềm |
| Camera USB | 1, tùy chọn | Cắm tại laptop Slave, nhìn thấy vùng chuyển động |
| Cáp USB dữ liệu | 3 nếu đọc log Uno B | ESP–Master, Nano–Slave, Uno–Slave tùy chọn |
| Dây CAN và điện trở kết thúc | 1 bộ | Dây xoắn H/L; 120 Ω ở mỗi đầu bus |
| Đồng hồ đo điện | 1 | Kiểm tra điện áp, thông mạch và điện trở khi đã ngắt nguồn |

Nếu thử cục bộ bằng ESP → CAN, cần thêm module CAN tại ESP và bộ chuyển mức phù hợp SPI giữa 3,3 V và 5 V, hoặc dùng lại module A sau khi dừng và đổi dây.

Trước khi lắp, ghi tên chính xác của servo, điện áp định mức, model nguồn, dòng định mức, biến thể ESP32-S3, loại module MCP2515 và nhãn thạch anh. Chưa biết servo/nguồn thì chưa chốt được điện áp hoặc dòng nguồn; không suy ra chúng từ điện áp 5 V của Arduino.

## 4 Bố trí cơ khí và nguồn điện

### 4.1 Bố trí tại bàn

1. Cố định đế robot, thu gọn dây và để dây tránh khớp quay/kẹp.
2. Dọn vùng quét của tay robot; chưa gắn vật tải trong lần chạy đầu.
3. Đặt camera nhìn được robot và bố trí người vận hành cạnh Slave để giám sát và ngắt nguồn công suất.
4. Kiểm tra tư thế HOME theo cơ khí đã hiệu chuẩn. Không dùng lực xoay servo đang có điện để đưa về HOME.
5. Chỉ thay dây, cắm lại servo hoặc sửa gá khi đã ngắt nguồn liên quan. Phần nguồn và thử chuyển động lần đầu nên có người hướng dẫn kỹ thuật cùng kiểm tra; dùng bộ nguồn DC đóng kín phù hợp, không tự đấu phần điện lưới.

### 4.2 Phân biệt các đường nguồn

| Đường nguồn | Cấp cho | Chú ý |
|---|---|---|
| USB ESP / 3,3 V phù hợp | ESP32-S3, phía logic encoder | Pull-up SDA/SCL về 3,3 V; không đưa 5 V vào GPIO ESP |
| USB Nano / 5 V logic | Nano A và MCP2515 A loại 5 V | Không lấy nguồn servo tại đây |
| USB Uno / 5 V logic | Uno B, MCP2515 B, VCC logic PCA9685 | Không nối chập hai nguồn +5 V USB của A và B |
| Nguồn servo riêng | V+ PCA9685 hoặc hệ phân phối servo đã thiết kế | Dòng servo không đi qua chân 5 V của Uno hoặc cáp USB |
| GND | Mốc tín hiệu chung phía robot | Nối GND A, CAN A/B, Uno, PCA và nguồn servo; tránh để dòng servo lớn đi qua dây GND logic mảnh |

PCA9685 có **VCC cho logic** và **V+ cho servo**. Kiểm tra ký hiệu trên module trước khi đấu, không coi hai chân là một. Điện áp V+ phải phù hợp cả servo lẫn giới hạn của module thực tế. [Hướng dẫn đấu PCA9685 của Adafruit](https://learn.adafruit.com/16-channel-pwm-servo-driver/hooking-it-up).

STOP phần mềm giữ lệnh PWM cuối trong tình huống dừng thông thường; servo có thể vẫn giữ lực. OE tắt xung cũng không thay cho ngắt nguồn công suất. Cơ cấu chịu trọng lực cần được đỡ phù hợp khi mất lực servo.

## 5 Đấu tay master và ESP32-S3

### 5.1 Bảng encoder

Các kênh SDA tách riêng, SCL dùng chung. Đi dây theo tên **GPIO**, không theo số thứ tự chân header.

| Encoder | Khớp điều khiển | SDA tại ESP32-S3 | SCL |
|---|---|---:|---:|
| E1 | Đế J0 | GPIO20 | GPIO19 chung |
| E2 | Vai J1 và J2 | GPIO21 | GPIO19 chung |
| E3 | Khuỷu J3 | GPIO47 | GPIO19 chung |
| E4 | Cổ tay J4 | GPIO48 | GPIO19 chung |
| E5 | Cổ tay J5 | GPIO45 | GPIO19 chung |
| E6 | Xoay đầu công tác J6 | GPIO0 | GPIO19 chung |
| E7 | Kẹp J7 | GPIO35 | GPIO19 chung |

Kiểm tra sơ đồ module AS5600 để cấp nguồn đúng cho module đang có, đồng thời bảo đảm SDA/SCL không bị kéo lên 5 V. GND encoder nối GND ESP. SCL của nhiều module có thể có nhiều điện trở pull-up song song; kiểm tra điện trở tương đương và tín hiệu nếu đọc không ổn định. Không nối chung cả bảy SDA thành một đường.

Các chân cần đối chiếu trên đúng board:

- GPIO19/20 đang dùng cho encoder, không đồng thời dùng native USB trên hai chân này. Dùng cổng USB–UART của board để nạp/xem log theo cấu hình dự án.
- GPIO35 có thể bị flash/PSRAM Octal chiếm. Nếu biến thể board không cho dùng, cần chọn GPIO còn trống và sửa `ENCODER_SDA_PINS` trước khi nạp.
- GPIO0/45 liên quan cấu hình boot trên ESP32-S3; dây/module không được ép mức làm board khởi động sai.
- GPIO48 có thể gắn LED RGB trên một số board; không điều khiển LED đó khi dùng làm SDA.

Đối chiếu hạn chế GPIO với [tài liệu Espressif](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/gpio.html) và schematic của board thực tế.

### 5.2 UART và giá trị encoder hiện tại

UART0 dùng **TX43, RX44**, 115200 baud, 8N1. Nếu dùng USB–UART rời có mức logic phù hợp: TX ESP nối RX adapter, RX ESP nối TX adapter và chung GND. Không đấu thêm adapter khi cầu trên board vẫn đang lái cùng đường UART.

Trong `firmware/master_esp32/app_config.h`:

```c
#define ENCODER_DIRECTIONS {-1, -1, 1, -1, -1, -1, 1}
#define ENCODER_GAINS {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f}
```

Đây là cấu hình đang có trong dự án, cần kiểm tra lại với cách lắp tay master thực tế. Sửa dấu/gain khi đã xác định đúng encoder; sau đó nạp lại ESP và lấy zero lại.

**Điều kiện đạt:** ESP boot bình thường; cả E1…E7 có dữ liệu hợp lệ; xoay riêng từng trục chỉ làm thay đổi kênh tương ứng. Bước này chưa cấp quyền chạy robot.

## 6 Đấu Nano A với MCP2515 A

| Nano Classic A | MCP2515 A | Ghi chú |
|---|---|---|
| 5V | VCC | Chỉ áp dụng module CAN loại 5 V đã chọn |
| GND | GND | Chung mốc tín hiệu |
| D10 | CS / SS | Chọn chip |
| D11 | SI / MOSI | Nano phát dữ liệu SPI |
| D12 | SO / MISO | Nano nhận dữ liệu SPI |
| D13 | SCK | Clock SPI |
| Không nối | INT | Firmware polling |

Chừa D0/RX và D1/TX cho USB–UART. Nano A dùng firmware `gateway_nano`, không dùng sketch tutorial hoặc firmware ESP master.

Đối chiếu kiểu board và pinout tại [Arduino Nano Classic](https://docs.arduino.cc/hardware/nano/). Board Nano đời khác có thể dùng vi điều khiển/logic khác và không thuộc cấu hình này.

## 7 Đấu Uno B với CAN và PCA9685

### 7.1 CAN phía Uno

| Uno B | MCP2515 B |
|---|---|
| 5V / GND | VCC / GND của module 5 V |
| D10 | CS / SS |
| D11 | SI / MOSI |
| D12 | SO / MISO |
| D13 | SCK |
| Không nối | INT |

### 7.2 PCA9685

| Uno B hoặc nguồn | PCA9685 | Yêu cầu |
|---|---|---|
| 5 V logic | VCC | Nguồn logic, tách V+ |
| GND logic và GND nguồn servo | GND | Chung mốc |
| A4 / SDA | SDA | I2C |
| A5 / SCL | SCL | I2C |
| D5 | OE | Thêm pull-up 10 kΩ từ OE lên 5 V; kiểm tra module không kéo OE xuống mạnh |
| Nguồn DC servo qua nhánh ngắt công suất | V+ / phân phối servo | Đúng cực và điện áp định mức |

Firmware dùng PCA9685 tại **0x40**, PWM **50 Hz**, I2C **400 kHz**. Địa chỉ thực tế phải khớp các jumper A0…A5 trên module.

Mặc định `USE_PHYSICAL_STOP=0` trong `slave_config.h`, nên D3 không có chức năng STOP vật lý đang được bật. D4 không dùng làm ARM. Nếu triển khai tiếp điểm NC D3–GND, phải đổi cấu hình và nạp lại; không coi một nút mới đấu dây là đã có hiệu lực. Tiếp điểm đó vẫn không phải bộ cắt nguồn servo.

### 7.3 Thứ tự servo

| PCA9685 | Servo | Encoder nguồn | Giới hạn robotAngle |
|---|---|---|---|
| CH0 | J0 đế | E1 | −80…+97° |
| CH1 | J1 vai thứ nhất | E2 | −30…+30° |
| CH2 | J2 vai thứ hai | E2 | −30…+30°, J2=J1 |
| CH3 | J3 khuỷu | E3 | −43…+67° |
| CH4 | J4 cổ tay 1 | E4 | −73…+91° |
| CH5 | J5 cổ tay 2 | E5 | −77…+78° |
| CH6 | J6 xoay đầu công tác | E6 | −74…+89° |
| CH7 | J7 kẹp | E7 | −76…+87° |

Xác định dây tín hiệu, V+ và GND theo nhãn chân servo/module. Không chỉ dựa vào màu dây. Không tự đổi thứ tự CH1/CH2 hoặc đảo dấu một servo vai để khắc phục lệch cơ khí.

HOME lệnh tương đối là tám số 0; các góc servo tham chiếu trong firmware là `83,100,100,83,82,82,82,84`. Firmware áp chiều riêng cho hai servo vai. Không đưa trực tiếp các góc servo tham chiếu này vào ô robotAngle của app. Giới hạn mã nguồn không bảo đảm tránh va chạm ở mọi tư thế, cần xác nhận lại trên mô hình.

## 8 Nối bus CAN và kiểm tra khi chưa cấp nguồn

1. Ngắt USB và nguồn DC trước khi đo điện trở hoặc sửa dây.
2. Nối CANH A–CANH B, CANL A–CANL B và GND A–GND B; không nối H với L.
3. Dùng một cặp dây xoắn cho H/L, giữ dây nhánh ngắn và cố định đầu nối.
4. Đặt 120 Ω giữa H/L tại mỗi đầu. Kiểm tra điện trở/jumper đã có trên module để không lắp dư.
5. Khi bus đã ngắt mọi nguồn, đo H–L: với hai điện trở 120 Ω song song, giá trị kỳ vọng khoảng 60 Ω. Khoảng 120 Ω gợi ý thiếu một đầu; rất thấp hoặc hở cần kiểm tra lại. Đây là phép kiểm tra termination, chưa xác nhận chất lượng truyền CAN.
6. Kiểm tra không chập VCC–GND, nguồn logic không bị nối nhầm V+ và cực servo không đảo.
7. Cả hai firmware dùng **125.000 bit/s**, chọn MCP **8 MHz**. Đọc nhãn thạch anh của module; nếu không đúng, chưa chạy theo cấu hình hiện tại.

**Điều kiện đạt:** dây và termination phù hợp, không có chập nguồn phát hiện được, chỉ một nguồn lệnh CAN. Chuyển sang cấp nguồn logic, vẫn ngắt nguồn công suất servo.

## 9 Cài công cụ và nạp đúng firmware

### 9.1 Bộ phiên bản đã được dự án sử dụng

| Thành phần | Phiên bản tham chiếu |
|---|---|
| esp32 by Espressif Systems | 2.0.17 |
| Arduino AVR Boards | 1.8.6 |
| autowp-mcp2515 | 1.3.1 |
| Adafruit PWM Servo Driver Library | 3.0.3 |
| Adafruit BusIO | 1.17.4 |

Cài board package trong Boards Manager và thư viện trong Library Manager. Firmware UART master không cần WebSockets, không cần thư viện AS5600 riêng. Các phiên bản trên là mốc dự án đã dùng, không phải yêu cầu nâng lên phiên bản mới nhất.

### 9.2 Chọn sketch và board

Mở file `.ino` ngay trong thư mục có đầy đủ `.c/.h`; không chép riêng một file `.ino` ra thư mục khác.

| Thiết bị | Sketch tính từ thư mục repo | Thiết lập Arduino IDE |
|---|---|---|
| ESP32-S3 | `firmware/master_esp32/master_esp32.ino` | ESP32S3 Dev Module, USB CDC On Boot Disabled, Flash/PSRAM đúng board, cổng USB–UART |
| Nano A | `firmware/gateway_nano/gateway_nano.ino` | Arduino Nano, Processor ATmega328P, COM của A |
| Uno B | `firmware/slave_uno/slave_uno.ino` | Arduino Uno, COM của B |

Nếu Nano upload không thành công, xác minh cáp/COM rồi kiểm tra lựa chọn ATmega328P hoặc ATmega328P (Old Bootloader) phù hợp board. Không đổi sang ATmega168 nếu board thực là ATmega328P. [Hướng dẫn processor Nano của Arduino](https://support.arduino.cc/hc/en-us/articles/4401874304274-Select-the-right-processor-for-Arduino-Nano).

Nạp từng board với nguồn servo đang ngắt. Ghi nhãn ESP / Nano A / Uno B lên cáp; rút và cắm từng board để xác định COM trong Device Manager. Số COM có thể đổi giữa hai laptop.

### 9.3 Kiểm tra sau nạp

| Thiết bị | Kiểm tra ở Serial Monitor 115200 |
|---|---|
| ESP | Có log UART101 và telemetry; firmware hỗ trợ Internet có `encoderSourceV1=1`; không phải log Wi-Fi AP cũ |
| Nano A | Có frame bắt đầu `@G1`, trạng thái lặp khoảng 10 Hz |
| Uno B | Có log khởi động/CAN/PWM; nếu CAN init lỗi, đọc stage và thanh ghi chẩn đoán |

Đóng Serial Monitor sau kiểm tra để nhả COM cho ứng dụng. Mở COM Uno có thể làm board reset; thiết lập cổng log trước khi cấp quyền chạy, không mở Monitor lúc robot đang vận hành.

Dùng sketch trong repo `E:\App_robot_6dof\firmware`, không mặc định các bản xuất tại `E:\code_robot6_dof` đã có mọi bản sửa RX/telemetry/Internet.

## 10 Cài ứng dụng trên hai laptop

### 10.1 Chạy bằng EXE

1. Chép cùng một bản EXE có ba lựa chọn Cục bộ / Internet – Master / Internet – Slave sang hai máy, ví dụ đặt tại `C:\Robot6DOF\Robot6DOF.exe`.
2. Trên máy phát triển, build từ thư mục gốc và dùng `dist\Robot6DOF.exe` trên cả hai laptop. Xem lệnh build ở mục 17.
3. So sánh SHA256 hai bản bằng PowerShell:

```powershell
Get-FileHash 'C:\Robot6DOF\Robot6DOF.exe' -Algorithm SHA256
```

Hai laptop phải cho cùng hash. Bản Internet tại máy phát triển được kiểm tra ngày 05/12/2026 có SHA256 `A90A85902AD0EEBCFC8375A095C6BB1CE1D13BB0DDEA182463923792A1905066`. Nếu build lại, ghi hash mới thay vì yêu cầu trùng mốc cũ.

4. Cài driver USB–UART theo đúng chip của board nếu Windows chưa nhận COM.
5. Chạy EXE; không cần Python khi dùng bản đóng gói. Bản đang có chưa thay thế nghiệm thu trên một máy Windows sạch khác.

### 10.2 Chạy từ source khi phát triển

```powershell
cd E:\App_robot_6dof
py -3.10 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -m pip check
.\.venv\Scripts\python.exe main.py
```

Dùng Python x64. Mốc môi trường đã kiểm tra là Python 3.10.6; dependencies được khóa trong `requirements.txt`. Nếu clone ở ổ đĩa khác, thay đường dẫn repo trong lệnh.

## 11 Thiết lập Tailscale và cổng mạng

### 11.1 Đăng nhập và lấy địa chỉ

1. Cài Tailscale trên hai laptop theo [hướng dẫn chính thức](https://tailscale.com/docs/how-to/quickstart).
2. Đăng nhập để hai máy có quyền liên lạc trong cùng tailnet; nếu do đơn vị quản lý, nhờ quản trị viên cấp quyền đúng hai thiết bị.
3. Trên từng máy chạy:

```powershell
tailscale ip -4
tailscale status
```

4. Ghi IPv4 Tailscale thực tế của từng máy, sau đó kiểm tra `tailscale ping` tới địa chỉ máy còn lại.

Ví dụ minh họa bên dưới dùng Master `100.90.0.10`, Slave `100.90.0.20`; **phải thay bằng địa chỉ thực tế**:

```powershell
# Trên Master
tailscale ping 100.90.0.20

# Trên Slave
tailscale ping 100.90.0.10
```

Ghi nhận direct hoặc relay theo kết quả; hai loại đường đi có thể cho độ trễ khác nhau. [Các loại kết nối Tailscale](https://tailscale.com/docs/reference/connection-types).

App Internet hiện chỉ chấp nhận hai IPv4 Tailscale khác nhau thuộc `100.64.0.0/10`, hoặc loopback để kiểm thử. Dù cùng Wi-Fi, vẫn nhập IP Tailscale; không nhập `192.168.x.x`, tên MagicDNS hoặc IPv6 vào hai ô này. Ping thành công chỉ xác nhận liên lạc Tailscale, chưa chứng minh cổng UDP ứng dụng đã thông.

### 11.2 Cổng ứng dụng và firewall

| Luồng | Cổng mặc định | Chiều |
|---|---:|---|
| Điều khiển và status | UDP 15060 | Hai chiều Master–Slave |
| Video | UDP 15061 | Slave → Master |

Trong chính sách tailnet và Windows Firewall, cho phép hai máy trao đổi các luồng trên, giới hạn theo peer. Không tắt toàn bộ firewall hoặc mở port router ra Internet công cộng. Nếu đổi cổng điều khiển, hai app phải cùng cổng và video dùng cổng + 1.

Ví dụ rule Windows bên dưới dành cho người quản trị, chạy PowerShell Administrator sau khi thay IP và đường dẫn EXE. Chúng chỉ thêm quyền nhận cho app; nếu tổ chức chặn outbound thì cần thêm quyền gửi tương ứng theo chính sách tại nơi thử.

```powershell
# Laptop Master: nhận control và video từ Slave
New-NetFirewallRule -Name 'Robot6DOF-Lab-Master-In' `
  -DisplayName 'Robot6DOF lab Master UDP' -Direction Inbound -Action Allow `
  -Protocol UDP -LocalPort 15060,15061 -LocalAddress 100.90.0.10 `
  -RemoteAddress 100.90.0.20 -Program 'C:\Robot6DOF\Robot6DOF.exe' -Profile Any

# Laptop Slave: nhận control từ Master
New-NetFirewallRule -Name 'Robot6DOF-Lab-Slave-In' `
  -DisplayName 'Robot6DOF lab Slave UDP' -Direction Inbound -Action Allow `
  -Protocol UDP -LocalPort 15060 -LocalAddress 100.90.0.20 `
  -RemoteAddress 100.90.0.10 -Program 'C:\Robot6DOF\Robot6DOF.exe' -Profile Any
```

Chỉ chạy đoạn tương ứng trên từng máy. Không chạy lặp nếu rule đã có. Khi chạy source, rule theo chương trình phải trỏ tới Python đang dùng; không mặc định rule EXE áp dụng cho Python.

Kiểm tra ứng dụng đang giữ cổng khi đã bấm Kết nối:

```powershell
Get-NetUDPEndpoint -LocalPort 15060 -ErrorAction SilentlyContinue |
  Select-Object LocalAddress,LocalPort,OwningProcess
```

Không dùng `Test-NetConnection -Port 15060` làm bằng chứng UDP đạt, vì tùy chọn đó kiểm tra TCP.

## 12 Kiểm tra logic và ghép hai app khi nguồn servo đang ngắt

### 12.1 Phía Slave

1. Cấp nguồn logic Nano A, Uno B và các module; giữ nguồn công suất servo ngắt.
2. Cắm Nano A vào laptop Slave, tùy chọn cắm Uno B để đọc log.
3. Mở app, chọn **Internet – Slave**, bấm **Quét COM**.
4. Chọn COM Nano A ở ô chính. Nhãn hiện tại có thể ghi **COM của cầu Uno A**; board thực là Nano Classic A.
5. Nếu cần, chọn COM Uno B tại **Log Uno B (tùy chọn)**. Hai COM phải khác nhau.
6. Ô **IP Tailscale máy này** nhập IP Slave; ô **IP Tailscale máy kia** nhập IP Master; port 15060.
7. Bấm **Kết nối**. Chưa bấm Cho phép chạy và chưa START.

### 12.2 Phía Master

1. Đặt tay master ở tư thế mốc và giữ yên.
2. Cắm ESP32-S3 vào laptop Master. Firmware chờ khoảng 3 giây rồi lấy 50 mẫu ổn định, khoảng 1 giây khi đủ điều kiện.
3. Mở app, chọn **Internet – Master**, chọn COM ESP.
4. Ô máy này nhập IP Master; ô máy kia nhập IP Slave; port 15060.
5. Bấm **Kết nối**. Kiểm tra nguồn encoder hỗ trợ Internet và zero đủ 50/50.

| Trường | Master theo ví dụ | Slave theo ví dụ |
|---|---|---|
| Vai trò | Internet – Master | Internet – Slave |
| COM chính | ESP32-S3 | Nano A |
| IP máy này | 100.90.0.10 | 100.90.0.20 |
| IP máy kia | 100.90.0.20 | 100.90.0.10 |
| UDP | 15060 | 15060 |

### 12.3 Điều kiện đạt trước khi cho phép chuyển động

- Hai app hiện **Peer online**; không còn lỗi bind UDP hoặc COM.
- UART cầu có dữ liệu G1 mới; robot ở **LOCKED**.
- Status cho thấy Uno B online (`slave=1`), phần PWM được khởi tạo (`PWM=1`), không có lỗi CAN đang báo (`CAN 0x00` trong dòng lỗi).
- Với chế độ encoder, E1…E7 đều OK, zero 50/50; quan sát góc đích khi di chuyển nhẹ từng trục master.
- Chỉ kết nối app không tạo quyền chạy, không tự HOME.

`PWM=1` xác nhận khởi tạo phần điều khiển, không chứng minh servo có nguồn hoặc cơ cấu đã sẵn sàng. `CAN=0x00` không chứng minh mọi gói CAN đều hợp lệ; nếu có reason/fault, đọc chẩn đoán thay vì bỏ qua.

## 13 Lần chạy robot đầu tiên

### 13.1 Chuẩn bị cấp công suất

STOP và xác nhận LOCKED trước khi thay đổi phần nguồn. Kiểm tra lại gá cơ khí, đúng thứ tự servo và tư thế gần HOME; người cạnh robot giữ quyền ngắt công suất. Cấp nguồn servo theo thiết kế của mô hình, sau đó xác nhận nguồn logic không reset và status còn mới. Nếu xuất hiện reset, sụt áp hoặc servo hoạt động bất thường, ngắt công suất và kiểm tra nguồn/dây trước khi tiếp tục.

Lần đầu bật PWM, firmware chưa có cảm biến vị trí servo thực. HOME có thể tạo chuyển động từ tư thế hiện tại về mốc; không bảo đảm êm nếu servo đang ở vị trí cơ khí bất kỳ. Giữ vùng robot trống trước START.

### 13.2 Thử thủ công trước

1. Tại Master chọn **Test góc thủ công**; đặt các góc về 0.
2. Tại Slave bấm **Cho phép chạy tại Slave**, chờ trạng thái quyền đã cấp.
3. Tại Master bấm **START** đúng một lần.
4. Theo dõi robot về HOME. Gateway chờ telemetry tám góc lệnh bằng 0 liên tục khoảng 3 giây; HOME quá khoảng 15 giây sẽ khóa.
5. Khi RUNNING, thử riêng một trục với thay đổi nhỏ, ví dụ 2–3° nếu cơ khí cho phép. Quan sát chiều và độ lệch thực; trở về 0 trước khi thử trục kế.
6. Đặc biệt kiểm tra hai servo vai cùng phối hợp; không có hiện tượng ghì/chống nhau. Kiểm tra kẹp với biên độ nhỏ.
7. Bấm STOP tại Slave và kiểm tra chuyển động theo lệnh đã khóa. Không dùng việc servo còn giữ lực để kết luận STOP không hoạt động.
8. Cấp quyền mới và START mới để thử STOP từ Master. Không kỳ vọng robot tự chạy lại khi đường truyền phục hồi.

Không chạy test tự động trước khi từng trục và HOME đã được kiểm tra. AUTO có thể lặp các góc thử cho đến STOP.

### 13.3 Chuyển sang theo encoder

1. STOP và xác nhận LOCKED.
2. Đặt tay master ở mốc. Nếu cần lấy zero mới, giữ yên rồi reset ESP; chờ zero 50/50. Zero hiện chỉ lưu RAM.
3. Chọn **Theo 7 encoder**, ban đầu để scale kẹp ×1.
4. Cấp quyền tại Slave, START tại Master, chờ HOME hoàn tất.
5. Di chuyển riêng từng khớp master một biên độ nhỏ. Ghi lại encoder, chiều góc lệnh và chiều chuyển động robot.
6. Nếu sai ánh xạ/chiều, STOP, ngắt công suất trước khi sửa dây hoặc firmware; không thử bù bằng cách đưa khớp gần giới hạn.
7. Với kẹp, nhập hệ số rồi bấm **Áp dụng scale**, chờ app xác nhận hệ số ESP đang áp dụng. Phạm vi ×0,1…×10; reset ESP đưa về ×1. Thử nhỏ trước khi tăng hệ số.

Các góc lệnh được giới hạn theo firmware, nhưng tư thế kết hợp vẫn có thể va chạm. Mô hình 3D hiển thị PWM command, chưa có phản hồi vị trí cơ khí để xác nhận robot đã tới đích.

## 14 Camera và ghi phát quỹ đạo

### 14.1 Camera

1. Cắm camera tại laptop Slave, đặt sao cho quan sát được vùng làm việc.
2. Chờ Peer online rồi bấm **Bật camera** tại Slave với Camera ID 0. Nếu sai camera, tắt rồi thử ID 1 hoặc thiết bị khác.
3. Tại Master bấm nút camera để nhận video; mở quyền UDP control + 1, mặc định 15061, từ Slave sang Master.
4. ID −1 là ảnh demo, không phải camera thật.
5. Thử có/không video và so sánh chất lượng điều khiển. Nếu video mất, quan sát status và người tại robot; không suy ra chuyển động đã dừng chỉ vì ảnh đứng.

### 14.2 Ghi giữ yên

1. STOP robot, chờ LOCKED.
2. Tại Master mở tab **Quỹ đạo**, bỏ chọn tùy chọn cho slave chạy theo khi ghi.
3. Bắt đầu ghi, di chuyển tay master chậm trong một đoạn ngắn, kết thúc ghi, đặt tên và Lưu.
4. Kiểm tra chương trình xuất hiện trong danh sách. Có thể ghi giữ yên khi peer chưa online nếu ESP đã zero và nguồn mẫu hợp lệ.

File lưu tại `%LOCALAPPDATA%\Robot6DOF\trajectories` trên PC Master. Sao lưu thư mục này khi đổi máy/tài khoản Windows. Bản chưa bấm Lưu nằm trong RAM và có thể mất khi đóng app.

### 14.3 Ghi có chạy theo và phát lại

1. Dùng bản ghi ngắn, biên độ nhỏ đã được kiểm tra. Ghi chạy theo cần cấp quyền tại Slave, START/HOME và nguồn encoder tốt.
2. Khi phát, chọn chương trình và thực hiện thao tác cấp quyền tại Slave theo trạng thái app.
3. App thực hiện HOME → điểm đầu → playback theo thời gian → kết thúc/STOP. Không bỏ qua HOME hoặc điểm đầu bằng cách gửi lệnh ngoài app.
4. Bản ghi lưu khoảng 50 Hz; đích TRACK gửi khoảng 40 ms/lần. Tần số này không phải cam kết servo thực bám chính xác theo từng mẫu.
5. Xác nhận dừng khi hết chương trình, không tự lặp và không tiếp tục sau mất mạng.

Phát quỹ đạo cần Uno có capability TRACK. `SPEED_SCALE` trong Uno điều chỉnh S-curve ở MOVE/HOME, không đổi đồng hồ playback 1×. Chi tiết định dạng file và thao tác xem [hướng dẫn quỹ đạo](trajectories.md).

## 15 Kiểm tra mất kết nối và dừng

Thực hiện phần chèn lỗi trước với nguồn servo ngắt để kiểm tra trạng thái/log; sau đó mới lặp một số tình huống ở chuyển động nhỏ đã được đánh giá tại bàn. Không thay dây CAN có điện để tạo lỗi; muốn mô phỏng CAN mất liên lạc thì dừng, ngắt công suất và chuẩn bị phương án ngắt phù hợp trước.

| Phép thử | Thực hiện | Kết quả cần thấy |
|---|---|---|
| STOP tại Slave | Bấm STOP khi phiên được phép | Thu quyền, hủy đích, cầu khóa; không phụ thuộc lệnh STOP đi qua Internet |
| STOP tại Master | Bấm STOP phía điều khiển | Slave nhận yêu cầu và khóa; thời gian phụ thuộc đường truyền |
| Mất peer | Ngắt kết nối mạng của một laptop theo điều kiện thử | Watchdog hết hạn, thu quyền; phục hồi mạng không tự chạy |
| Đóng app Master | Đóng bình thường | Dừng phiên; mở lại cần ghép/cấp quyền/START mới |
| Mất UART nguồn | Ngắt USB ESP khi không có chuyển động nguy hiểm | Mất mẫu mới, phiên encoder khóa |
| Mất USB Nano A | Thử ban đầu khi servo không cấp nguồn | A/B phát hiện mất liên lạc hoặc mất nguồn tương ứng, không giữ phiên chuyển động vô hạn |
| Uno B reset | Thử ở bàn khi servo không cấp nguồn | Token đổi, phiên cũ mất hiệu lực; không tự START |
| Camera tắt | Tắt camera trong phiên kiểm tra | Video dừng; GUI và STOP vẫn hoạt động |

Watchdog điều khiển có ngưỡng 500 ms tại các tầng tương ứng. Đây là ngưỡng phát hiện phần mềm cục bộ, không phải chứng nhận robot dừng cơ học trong 500 ms. Đo thời gian phản ứng thực tế và ghi điều kiện mạng/tải máy.

Sau lỗi: STOP → đọc nguyên nhân đầu tiên → xử lý nguyên nhân → kết nối/ghép phiên lại nếu cần → cấp quyền tại Slave → START mới. Không xóa kiểm tra checksum, watchdog, token hoặc giới hạn để làm robot chạy qua lỗi.

## 16 Chạy cấu hình cục bộ khi cần đối chứng

1. STOP, đóng phiên Internet và ngắt công suất trước khi đổi dây.
2. Tách Nano A khỏi vai trò phát CAN. Đấu ESP với MCP2515 tại đầu master theo bảng sau, có chuyển mức SPI phù hợp nếu module CAN là logic 5 V.

| ESP32-S3 | MCP2515 phía ESP |
|---|---|
| GPIO10 | CS |
| GPIO11 | SI / MOSI |
| GPIO12 | SCK |
| GPIO13 | SO / MISO |
| GND | GND |

Không nhầm **SCK12/MISO13 của ESP** với **SCK13/MISO12 của Uno/Nano**. Không nối MISO 5 V trực tiếp vào ESP; không mặc định module TJA1050 chạy đúng khi cấp toàn bộ module bằng 3,3 V. Đối chiếu schematic module và thiết kế chuyển mức trước khi dùng.

3. Dùng `master_esp32` trên ESP và `slave_uno` trên Uno; không nạp firmware Wi-Fi/test tự khởi động cũ.
4. Mở app **Cục bộ**, chọn COM ESP, Kết nối. Kiểm tra CAN/slave/PWM/zero, sau đó cấp công suất và START theo trình tự đã kiểm tra.
5. So sánh chiều góc, STOP, HOME, ghi/phát giữa cục bộ và Internet trên cùng bài thử. Không đồng thời để hai đầu master có quyền phát CAN.

## 17 Kiểm thử phần mềm và build khi thay mã

Các lệnh chạy từ thư mục repo. UDP loopback thật cần quyền mạng ngoài sandbox bị hạn chế; smoke WebGL cần phiên Windows có đồ họa. Không dùng một lần timeout trong sandbox làm kết luận robot/phần mềm hỏng.

```powershell
.\.venv\Scripts\python.exe -m pip check
.\.venv\Scripts\python.exe -m unittest discover -s tests -v
.\.venv\Scripts\python.exe main.py --smoke-test
.\.venv\Scripts\python.exe main.py --uart-move --smoke-test
.\.venv\Scripts\python.exe main.py --network-control --smoke-test
```

Host test firmware cần GCC/G++ trong PATH:

```powershell
.\.venv\Scripts\python.exe firmware\tests\run_tests.py
.\.venv\Scripts\python.exe firmware\tests\run_pc_uart_tests.py
.\.venv\Scripts\python.exe firmware\tests\run_angle_master_tests.py
```

Regression driver thật cần đường dẫn thư viện đã cài:

```powershell
.\.venv\Scripts\python.exe firmware\tests\run_can_io_test.py --library 'C:\path\to\Arduino\libraries\autowp-mcp2515'
```

Đổi đường dẫn thư viện theo máy thực. Build ứng dụng mới:

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\build.ps1
```

Script kiểm thử, build và chạy smoke test trên EXE. File đầu ra mặc định là `dist\Robot6DOF.exe`. Sau build, chép cùng file sang hai laptop và ghi lại hash.

**Mốc xác minh phần mềm ngày 05/12/2026:** lần chạy cuối đạt 48/48 unittest, control/UART loopback khoảng 50,9 Hz, watchdog serial và GUI mất UDP khoảng 500,0 ms. Bốn script firmware trên đạt. Ba smoke source và ba smoke bản EXE Internet đạt exit 0. Lượt xác minh này không build EXE mới, không nạp board và không thử robot thật. Một lần suite trước đó có lỗi chờ log RX của GUI MOVE; chạy riêng rồi chạy lại toàn suite đều đạt, nguyên nhân tính không ổn định chưa được xác định.

## 18 Xử lý lỗi khi thiết lập

| Dấu hiệu | Kiểm tra theo thứ tự |
|---|---|
| Không xuất hiện COM | Cáp có dữ liệu → cổng USB → driver đúng chip → Device Manager → cắm riêng từng board |
| COM không mở được | Đóng Serial Monitor/app khác → chọn đúng board → kiểm tra COM có đổi không |
| ESP chỉ có ROM log hoặc app không nhận UART101 | Firmware đúng thư mục → USB–UART đúng cổng → CDC Disabled → TX43/RX44 → 115200/8N1 |
| ESP không boot khi cắm encoder | Kiểm tra GPIO0/45 và module kéo mức → biến thể board → chân GPIO35/flash/PSRAM |
| Zero không đạt 50/50 | Giữ tay yên → đúng SDA từng encoder → SCL/GND/pull-up → vị trí và từ trường nam châm |
| Lỗi E nào đó | Xác định đúng E theo bảng → kiểm tra dây/nam châm; không đổi đồng loạt các hướng encoder |
| Nano không có G1 | Đúng COM → đúng `gateway_nano` → board Nano Classic/processor → 115200 |
| CAN init FAILED | Nguồn module → CS/MOSI/MISO/SCK → thạch anh → diagnostic stage RESET/BITRATE/NORMAL/ONE_SHOT |
| slave=0 | Uno hoạt động → hai đầu CAN cùng 125k/8MHz → H/L/GND → termination → chỉ một nguồn điều khiển |
| PWM=0 | VCC/GND PCA → SDA A4/SCL A5 → địa chỉ 0x40 → OE/pull-up → log I2C/PWM |
| Peer offline | Tailscale hai phía → đúng IP máy này/máy kia → cùng port → quyền tailnet → firewall → app cũ chiếm cổng |
| App báo cần IPv4 Tailscale | Thay IP Wi-Fi/tên máy bằng IPv4 Tailscale; hai ô phải khác nhau |
| START mờ hoặc bị từ chối | Đúng firmware → peer → quyền tại Slave → LOCKED/CAN/PWM → zero và encoder nếu chạy theo |
| HOME timeout | Telemetry mới → CAN/PWM → tư thế/góc lệnh HOME → token có đổi hoặc board có reset không |
| reason4 nhưng CAN=00 | Đọc RX fault ORDER/CRC/POSE/BUS; kiểm tra cả hai firmware có bản sửa RX; không coi CAN00 là mọi gói hợp lệ |
| Robot chạy sai chiều hoặc vai ghì | STOP và ngắt công suất → đúng kênh servo → HOME cơ khí → hướng encoder/servo theo cấu hình đã hiệu chuẩn |
| Robot reset khi servo chạy | Kiểm tra nguồn servo, dòng tải, dây/GND và tách nguồn logic; không kết luận reset chỉ từ một mã log |
| Video không lên | Camera đúng máy/ID → quyền camera → Slave bật gửi, Master bật nhận → UDP control+1 → ứng dụng khác chiếm webcam |
| Không phát được quỹ đạo | File hợp lệ → thư viện tại PC Master → capability TRACK → quyền tại Slave → trạng thái phiên/HOME |

Thu log đầu tiên tại lỗi, không chỉ chụp màn hình sau khi reset. Log app nằm tại `%LOCALAPPDATA%\Robot6DOF\can-uart.log`. Với CAN, giữ các dòng `[LOCK]`, `[RX]`, `[SLAVE RX]` hoặc **CAN RX**, token và thời điểm tương ứng ở hai phía.

## 19 Phiếu ghi cấu hình và nghiệm thu

### 19.1 Thông tin cấu hình

| Trường | Giá trị điền khi thực nghiệm |
|---|---|
| Ngày giờ, người thực hiện, người tại robot | |
| Commit source / hash EXE cả hai máy | |
| ESP32-S3 model, Flash/PSRAM, GPIO có đổi | |
| Nano A processor/bootloader, COM | |
| Uno B COM, firmware, SPEED_SCALE | |
| MCP A/B, nhãn thạch anh, bitrate | |
| Servo từng kênh, điện áp, HOME đã hiệu chuẩn | |
| Nguồn servo, dòng định mức, cách ngắt công suất | |
| IP Tailscale Master / Slave, UDP | |
| Direct/relay, mạng đang dùng, có/không video | |
| Zero, chiều encoder, gain, scale kẹp | |
| Tên/hash chương trình quỹ đạo | |

### 19.2 Tiêu chí hoàn thành từng bước

| Hạng mục | Đạt/chưa đạt | Số đo hoặc bằng chứng |
|---|---|---|
| Kiểm tra nguồn, phân cực, dây và termination | | |
| Nạp đúng ba firmware, phân biệt ba COM | | |
| Đủ 7 encoder, zero và ánh xạ đúng | | |
| G1/status/token mới, CAN và PWM hoạt động | | |
| Hai app Peer online, chưa cấp quyền không chạy | | |
| HOME và từng trục chạy nhỏ đúng chiều | | |
| STOP tại Slave và Master | | |
| Mất peer/UART, reset, reconnect không tự chạy | | |
| Ghi giữ yên, ghi theo, lưu và phát một lượt | | |
| Camera và điều khiển khi có/không video | | |
| Lặp lại trên hai địa điểm thực tế | | |

### 19.3 Cách ghi số liệu

- Ghi riêng RTT hiển thị tại app với kết quả `tailscale ping`; chúng không phải cùng phép đo. Không lấy thời gian Windows của hai máy trừ nhau để suy ra độ trễ một chiều.
- Với mỗi điều kiện mạng/camera, dùng cùng khoảng thời gian thử đã chọn, ghi số mẫu và thời lượng. Nếu thu được chuỗi số liệu, báo trung vị, p95, cực đại và số gói mất/bỏ, kèm cách thu.
- Đánh giá độ lệch cơ khí bằng thước đo góc/cảm biến độc lập hoặc phương pháp quay phim đã hiệu chuẩn; cột PWM và mô hình 3D chỉ là góc lệnh.
- Ghi thời điểm yêu cầu STOP, thời điểm phần mềm/board báo khóa và phản ứng cơ khí quan sát được thành các đại lượng riêng. Không gộp watchdog, trễ mạng và thời gian dừng cơ khí thành một số.
- Mỗi lỗi lưu nguyên nhân đầu tiên và thao tác khôi phục; chỉ đánh dấu đạt sau khi khắc phục và thử lại.

## 20 Kết thúc buổi thực nghiệm

1. STOP tại Master/Slave, xác nhận LOCKED và kết thúc mọi bản ghi/phát.
2. Lưu chương trình quỹ đạo cần giữ, chép log và hoàn thành phiếu nghiệm thu.
3. Đỡ cơ cấu theo yêu cầu cơ khí, ngắt nguồn công suất servo, sau đó tắt camera/ngắt kết nối app và nguồn logic.
4. Chỉ tháo dây khi đã ngắt nguồn; giữ nhãn board/cáp cho buổi thử sau.
5. Nếu thay mã hoặc cấu hình, ghi commit và hash EXE/firmware mới; chạy lại kiểm tra liên quan trước buổi tiếp theo.

Các phần còn cần nghiệm thu trên bộ thật là nguồn/tải servo, chiều và HOME cơ khí, độ bám quỹ đạo, độ trễ hai địa điểm và phản ứng khi lỗi. Kết quả phần mềm/mô phỏng không thay thế các mục này.

## 21 Tài liệu đối chiếu

- [Vận hành UART và CAN cục bộ](operation.md).
- [Kiến trúc và giao thức Internet](internet.md).
- [Ghi và phát quỹ đạo](trajectories.md).
- [Firmware ESP32-S3 UART](../firmware/master_esp32/README.md).
- [Firmware Uno slave và chẩn đoán RX](../firmware/slave_uno/README.md).
- [Kiểm thử firmware CAN](../firmware/tests/README.md).
- [Kết quả kiểm chứng lịch sử](validation.md).
