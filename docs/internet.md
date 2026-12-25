# Robot 6DOF qua Internet bằng hai laptop và Tailscale

**Bảng nút Nano.** Mở cùng bản `dist/Robot6DOF.exe` ở hai máy. Nano đọc trực tiếp A3 (CHO PHÉP), A4 (DỪNG KHẨN) và điều khiển còi A5. Chờ hai máy kết nối, bấm CHO PHÉP trên Nano rồi START trên ESP32 hoặc app Master. `@G1` có `buttonsFresh=1` và `buttonFlags` từ Nano. Bit 0 báo khẩn và bit 1 báo quyền. App chuyển tiếp hai trường cuối qua UDP trong `g`. [Đấu dây và cách dùng](operation.md#nút-vật-lý-trên-master-và-slave)

**Bản triển khai ngày 29/11/2026.** Hệ thống cục bộ tại mốc `8dfac6e` đã được người vận hành thử trên robot. Phần Internet đã được thử bằng hai app qua UDP loopback với UART mô phỏng và bằng sketch cầu nối với logic Uno B trên máy tính. Việc đo độ trễ qua hai địa điểm và thử cơ cấu thật còn cần thực hiện tại robot.

**Lấy lại mốc master từ 05/12/2026.** Trên laptop **Internet – Master**, dừng phiên, đặt tay master ở HOME rồi bấm **Lấy lại mốc master**. ESP32 lấy 50 mẫu yên qua lệnh UART cục bộ. Dùng EXE và firmware ESP32 mới. [Các bước lấy lại mốc](operation.md#lấy-lại-mốc-master-từ-app--05122026)

### Chuẩn bị đúng phiên bản

| Thiết bị | File cần dùng | Cách nhận biết |
|---|---|---|
| Cả hai laptop Windows | Cùng file `dist/Robot6DOF.exe` từ `scripts/build.ps1` | Hàng chọn COM có ba lựa chọn **Local**, **Internet – Master**, **Internet – Slave** |
| ESP32-S3 cạnh tay master | [master_esp32.ino](../firmware/master_esp32/master_esp32.ino) | Trạng thái UART có `encoderSourceV1=1`. App có thể yêu cầu `START SOURCE` khi ESP chỉ cắm USB và encoder |
| Nano A mới cạnh robot | [gateway_nano.ino](../firmware/gateway_nano/gateway_nano.ino) | UART 115200/8N1 tự xuất dòng `@G1` khoảng 10 lần/s. Chọn board **Arduino Nano** và cổng riêng của A khi nạp |
| Uno B đang lái servo | [slave_uno.ino](../firmware/slave_uno/slave_uno.ino) | Tiếp tục dùng bản CAN101 đã chạy tốt. Phát quỹ đạo cần bản có capability TRACK. COM thứ hai trong app Slave dùng đọc log B |

Trong Arduino IDE, mở file `.ino` ngay trong thư mục sketch có các file `.c/.h` đi kèm. Trước khi đổi từ cục bộ sang Internet, STOP phiên cũ và tách đầu CAN của ESP khỏi bus robot để A là nguồn lệnh duy nhất. Khi thử lần đầu, kiểm tra COM và trạng thái khi nguồn công suất servo đang ngắt. Khi thử có nguồn, bố trí người cạnh robot có thể ngắt nguồn servo.

## 1. Hệ thống đang dùng

| Thành phần | Đã làm | Phần có thể dùng tiếp |
|---|---|---|
| Tay master và ESP32-S3 | Đọc 6 khớp và 1 kẹp mỗi 20 ms. Chờ sau boot 3 giây, lấy 50 mẫu yên làm zero. Áp chiều encoder, gain và scale kẹp, chặn góc theo cơ khí | Dùng chính 7 góc lệnh này làm nguồn dữ liệu Internet. Theo sketch hiện tại, E1…E7 dùng SDA 20/21/47/48/45/0/35, SCL chung 19 |
| App laptop hiện tại | USB–UART 115200, 8N1. Theo dõi encoder, CAN, PWM, phiên và nguyên nhân khóa. Có START/STOP, HOME, điều khiển encoder, thủ công, tự động, mô hình 3D và camera USB | Dùng lại màn hình điều khiển, mô hình và luồng serial. Scale kẹp áp dụng tại ESP; các máy còn lại nhận góc đã scale |
| Quỹ đạo | Ghi giữ yên hoặc ghi có chạy theo, lưu JSON trên PC, liệt kê, xóa, phát lại. Giới hạn 30.000 mẫu/khoảng 10 phút. Khi phát, robot về HOME, đến điểm đầu rồi mới chạy đồng hồ | Giữ thư viện tại laptop Master để dùng lại file cũ. Kẹp được ghi cùng 6 khớp |
| CAN và Uno robot | ESP hiện là bên phát lệnh CAN. Uno nhận lệnh qua MCP2515, điều khiển 8 kênh PCA9685. MOVE dùng S-curve và SPEED_SCALE; TRACK phát quỹ đạo gồm cả kẹp | Đặt Arduino mới ngay cạnh robot để đảm nhận vai trò phát CAN. Uno robot tiếp tục hiểu giao thức hiện có |
| Dừng và chẩn đoán | Heartbeat 100 ms, watchdog điều khiển 500 ms, token phiên slave, số thứ tự, CRC16, STOP ưu tiên. Có log ORDER/CRC/POSE/BUS và bản sửa thứ tự đọc RXB0/RXB1 | Chuyển chẩn đoán về cả hai app. Góc feedback hiện là góc lệnh PWM đã xuất; độ lệch cơ khí thực cần cảm biến riêng |
| Mạng hai laptop cũ | Chế độ `--network-control` đã có UDP, heartbeat, kiểm tra phiên, đo RTT, video và thao tác cho phép chạy lại. Bộ dữ liệu cũ có 6 góc | Dùng lại kỹ thuật mạng và QThread. Phiên bản Internet mới phải mang đủ 7 góc, kẹp, chế độ TRACK và trạng thái CAN. Màn hình `--uart-move` có giao thức riêng |

Cơ sở đối chiếu trong repo gồm [app và các giao thức](../main.py), [cấu hình encoder đang dùng](../firmware/master_esp32/app_config.h), [giao thức CAN](../firmware/slave_uno/protocol.h), [giới hạn thật của Uno](../firmware/slave_uno/protocol.c) và [hướng dẫn quỹ đạo](trajectories.md).

## 2. Sơ đồ và vai trò hai Arduino

Giả định thiết kế là **hai Arduino tổng cộng ở phía slave**. Board A là **Nano Classic ATmega328P 5 V làm cầu USB–CAN**. Board B là **Uno hiện tại đã gắn trên robot**. Laptop Slave mở COM của A để điều khiển. Nếu cắm USB của cả A và B vào laptop, COM của B chỉ dùng xem log hoặc nạp firmware khi đã dừng. Mở Serial Monitor có thể làm Uno reset, vì vậy nên mở trước khi cho chạy. Chọn cổng bằng vai trò board báo về sau kết nối, tránh phụ thuộc số COM.

```text
TẠI TAY MASTER                                      TẠI ROBOT SLAVE
7 AS5600 → ESP32-S3 ⇄ USB-UART ⇄ App Master          App Slave ⇄ USB-UART ⇄ Nano A
                                   ╰──── UDP qua Tailscale ────╯             ⇅ SPI
                                                                        MCP2515 A
                                                                             ⇅ CANH/L
                                                                        MCP2515 B
                                                                             ⇅ SPI
                                                              Uno B → PCA9685 → servo
                                                              Uno B → status/góc PWM/lỗi
                                                                    ↳ trả ngược về hai app
```

Hai laptop chạy cùng một EXE. Màn hình đầu có **Cục bộ**, **Internet – Master** và **Internet – Slave**. Mỗi lần chỉ một nguồn được quyền điều khiển robot. Trong chế độ Internet, phần cứng CAN của ESP ở xa có thể tháo khỏi bus; Nano A là bên duy nhất phát lệnh trên bus robot. Khi chuyển về cách dùng cũ, dừng và khóa trước khi đổi nguồn CAN.

## 3. Đấu dây tại bàn robot

```text
Laptop Slave ── USB ── Nano Classic A           MCP2515 A (5 V, 8 MHz)
                       5V   ─────────────────── VCC
                       GND  ─────────────────── GND
                       D10  ─────────────────── CS / SS
                       D11  ──────────────────► SI / MOSI
                       D12  ◄────────────────── SO / MISO
                       D13  ──────────────────► SCK
                                                INT để trống

                       MCP2515 A                MCP2515 B ── SPI ── Uno B ── PCA9685
                       CANH ─────────────────── CANH
                       CANL ─────────────────── CANL
                       GND  ─────────────────── GND
```

**Nạp và nhận diện cầu.** Trong Arduino IDE chọn **Tools → Board → Arduino AVR Boards → Arduino Nano**, chọn **Processor → ATmega328P** và COM của Nano. Nếu board dùng bootloader cũ, chọn **ATmega328P (Old Bootloader)** khi nạp. Khi chạy app, UART dùng 115200/8N1 cho cả hai lựa chọn. [Hướng dẫn chọn processor của Arduino](https://support.arduino.cc/hc/en-us/articles/4401874304274-Select-the-right-processor-for-Arduino-Nano)

Sau khi nạp, có thể mở Serial Monitor ở 115200 để kiểm tra có dòng `@G1`, rồi đóng Monitor để nhả COM. Trong EXE hiện tại chọn **Internet – Slave** và chọn COM của Nano ở ô **COM của cầu Uno A**. Đây là nhãn cũ của cổng điều khiển. Ô **Log Uno B** dành cho cổng USB riêng của robot. Kiểm tra trạng thái LOCKED, CAN 0x00, slave=1 và PWM=1 trước khi cấp quyền chạy.

Chuẩn bị một Nano Classic ATmega328P 5 V / 16 MHz, cáp USB có dữ liệu và một module MCP2515 có **transceiver CAN**, đúng loại 5 V và thạch anh 8 MHz như module B. Có thể dùng lại module trước đây ở đầu ESP nếu kiểm tra đúng phiên bản và điện áp. Sơ đồ này áp dụng cho Nano Classic 5 V và module MCP2515/TJA1050 5 V.

| Từ | Đến | Mục đích |
|---|---|---|
| USB laptop Slave | USB Nano A | Cấp nguồn logic cho Nano A và mở cổng USB–UART. Chừa D0/RX và D1/TX cho UART phần cứng |
| Nano A 5V, GND | VCC, GND của MCP2515 A loại 5 V | Nguồn logic và mốc tín hiệu |
| Nano A D10 | CS hoặc SS của MCP2515 A | Chọn chip SPI |
| Nano A D11/MOSI | SI hoặc MOSI | Dữ liệu từ Nano sang MCP2515 |
| Nano A D12/MISO | SO hoặc MISO | Dữ liệu từ MCP2515 về Nano |
| Nano A D13/SCK | SCK | Clock SPI |
| INT của MCP2515 A | Để trống | Firmware đọc trạng thái MCP2515 qua SPI |
| CANH, CANL, GND của module A | CANH, CANL, GND tương ứng của module B | Nối hai đầu CAN bằng cặp dây xoắn H/L và dây mass tham chiếu cho cấu hình hai module hiện tại |
| Uno B và MCP2515 B | Giữ SPI D10–D13 như bộ đã chạy | Uno B vẫn là slave nhận CAN |
| Uno B A4/SDA, A5/SCL, D5 | PCA9685 SDA, SCL, OE tương ứng | Giữ bộ dây điều khiển PWM và nguồn servo hiện tại |

Hai đầu bus đặt **mỗi đầu một điện trở 120 Ω giữa H và L**. Kiểm tra jumper/điện trở có sẵn trước khi gắn thêm. Với bus hai đầu đã ngắt nguồn, hai điện trở song song cho kết quả xấp xỉ 60 Ω giữa H và L. Đặt cả hai controller ở **125 kbit/s, MCP 8 MHz**. Giữ nguồn công suất servo riêng theo bộ đã hoạt động. Khi A và B đều cắm USB, nối mass tham chiếu theo sơ đồ, tránh nối chung hai đường +5 V từ hai cổng USB. Đối chiếu [pinout chính thức Nano Classic](https://docs.arduino.cc/resources/pinouts/A000005-full-pinout.pdf) và [dây robot đang dùng](../firmware/slave_uno/README.md).

## 4. Phần mềm trên mỗi thiết bị

| Thiết bị | Trách nhiệm trong chế độ Internet |
|---|---|
| ESP32-S3 | Thêm chế độ nguồn encoder qua UART, nhận diện bằng capability mới. Người dùng có thể xem log, zero, scale, lỗi từ trường; sau lệnh bắt đầu lấy mẫu, xuất 7 góc đã hiệu chuẩn, số mẫu và thời gian. Firmware hiện kiểm tra slave CAN trước START, kể cả RECORD_HOLD, nên phải thêm đường lấy mẫu độc lập với CAN cục bộ. Chế độ nguồn encoder không được mở quyền phát CAN |
| App Master | Chọn chế độ, quản lý quỹ đạo, ghép phiên với app Slave, phát góc theo thời gian và hiển thị trạng thái robot từ đầu xa. Nguồn lệnh duy nhất tại một thời điểm là encoder, thủ công, auto hoặc file. Với encoder/ghi theo, lỗi E1…E7 hoặc mẫu cũ phải dừng phiên |
| App Slave | Mở COM cầu A, chọn địa chỉ laptop Master, kiểm tra phiên và độ mới của từng gói. Có nút **Cho phép chạy** tại chỗ và **STOP**. Chuyển đích mới nhất xuống cầu, trả trạng thái B về Master. Hiển thị riêng tình trạng Internet, UART và CAN |
| Nano A mới | Sketch cầu chuyên dụng cho AVR. Ghép khung UART bằng bộ đệm cố định, kiểm tra checksum, giới hạn và phiên. Chạy state machine CAN hiện có: STOP, heartbeat, phân mảnh MOVE/TRACK, đọc trạng thái và lỗi. Giám sát riêng sự sống của app Slave và tuổi đích. Hết quyền hoặc dữ liệu cũ thì dừng phát lệnh và khóa |
| Uno B hiện tại | Mục tiêu phiên bản đầu là dùng nguyên firmware đã thử tốt ở `8dfac6e`. Điều kiện chấp nhận là A tái tạo đúng hành vi CAN của master cũ kể cả HOME, watchdog, token và đọc đúng thứ tự mảnh |

Serial, UDP, quét COM, camera và xử lý JPEG tiếp tục chạy trong QThread. GUI chỉ lấy bản trạng thái mới nhất. Bên Slave dùng hai lựa chọn COM phân biệt rõ **Cầu điều khiển A** và **Log Uno robot B** nếu cần. Đổi COM, vai trò, IP hoặc nguồn lệnh khi đang hoạt động phải STOP và đóng phiên trước.

## 5. Hợp đồng dữ liệu đã triển khai

### 5.1 Góc dùng chung

Dùng độ nguyên tương đối so với HOME. Giữ thứ tự 7 giá trị của quỹ đạo hiện có trên cả Internet và file. Khi đóng gói CAN, cầu A nhân đôi góc vai sang hai kênh giống nhau. Firmware B xử lý chiều quay riêng của từng servo vai.

| Encoder | Chức năng | Kênh servo | Góc lệnh min…max |
|---|---|---|---|
| E1 | Đế | J0 | −80…97° |
| E2 | Vai | J1 và J2 | −70…+70° |
| E3 | Khuỷu | J3 | −70…+70° |
| E4 | Cổ tay 1 | J4 | −73…91° |
| E5 | Cổ tay 2 | J5 | −77…78° |
| E6 | Xoay đầu công tác | J6 | −74…89° |
| E7 | Kẹp | J7 | −76…87° |

Ví dụ `[10,-5,12,0,3,-8,20]` trên mạng thành `MOVE 10 -5 -5 12 0 3 -8 20 20\n` trước khi tính CRC và phân mảnh CAN. Số cuối là stepDelay. Đề xuất dùng 20 ms cho encoder, 40 ms cho HOME/test và TRACK theo cấu hình đang chạy. Bên nhận từ chối toàn bộ gói sai giới hạn, số trường hoặc kiểu dữ liệu.

### 5.2 ESP ⇄ PC Master

Giữ UART0 RX44/TX43, **115200/8N1**. Tận dụng framing ASCII `@payload*XX\n`, XOR các byte từ sau `@` đến trước `*`, hai chữ số hex. Các lệnh PC hiện có dạng `C boot epoch seq op ...`. Đề xuất thêm capability `encoderSourceV1` và lệnh `START SOURCE`. Có thể tái dùng khung mẫu `R boot epoch sampleSeq millis J0 J1 J3 J4 J5 J6 J7` ở 50 Hz. Mỗi mẫu mang thời gian lấy mẫu trên ESP. Trạng thái tách riêng gồm zero, valid[7], scale, boot, epoch và nguyên nhân dừng. App kiểm tra checksum, thứ tự và độ mới. Với nguồn firmware cũ, hiện rõ cần nạp firmware hỗ trợ Internet.

### 5.3 App Master ⇄ App Slave qua tailnet

Đề xuất UDP hai chiều, một JSON UTF-8 trên một datagram, tối đa **1.200 byte**, protocol `R6NET`, phiên bản 1. Dùng cổng đề xuất **15060/UDP** cho Internet mới để tránh nhầm với chế độ mạng cũ 15050. Hai app bind IP Tailscale cục bộ và đúng port đã chọn, chỉ nhận từ endpoint peer đã cấu hình. Mỗi chiều có sequence riêng kiểu uint32, so sánh vòng nửa miền. Phiên dùng ID ngẫu nhiên 128 bit do Slave cấp mới sau ghép đôi. JSON ví dụ một đích đã vào RUNNING:

```json
{"p":"R6NET","v":1,"type":"POSE","sid":"447d371561af468ca49ad3100ef6b732","nonce":"85dfcf4a314246eeb943415354300839","seq":421,"echo":73,"mode":"ENCODER","n":202,"sample":5102,"q":[10,-5,12,0,3,-8,20]}
```

| Gói | Chiều, nhịp dự kiến | Ý nghĩa bên nhận |
|---|---|---|
| HELLO | Master → Slave mỗi 100 ms | Mang nonce của lần mở kết nối Master. STATUS phản hồi cùng nonce và echo số HELLO trong trường `ping` |
| STATUS | Slave → Master mỗi 100 ms | Gồm `sid,seq,ping,allow,program,op,g,why,diag,drops,video`. `allow` là quyền điều khiển tay; `program=true` cho phép một START RECORD_FOLLOW/PLAYBACK mới mà không cần nút cho phép. `seq` làm challenge. `g` là mảng 25 hoặc 27 số từ G1, hoặc null khi chưa có dữ liệu cầu đủ mới. `drops` đếm khoảng trống số POSE trong phiên |
| START | Master → Slave | Mang sid đã cấp quyền, mode và echo. Master chờ STATUS có op phù hợp và trạng thái cầu STARTING/RUNNING. START được gửi lại khi chưa xác nhận. Slave đang chạy bỏ START trùng |
| HB | Master → Slave mỗi 100 ms | Chứng minh Master còn chạy và thấy STATUS gần đây. Bản thân HB không tạo quyền hoặc thay cho mẫu điều khiển |
| POSE | Master → Slave khoảng 20 Hz với MOVE, 25 Hz với TRACK | Kiểm tra sid, seq, echo, mode, nguồn mẫu và q[7]. Chỉ giữ đích mới nhất. Khi mất một datagram trực tiếp, dùng đích mới kế tiếp nếu còn hạn. Không gửi bù cả hàng lệnh |
| STOP | Master → Slave khi thao tác/lỗi | STOP đi trước kiểm tra thứ tự POSE. Slave thu quyền, đổi sid và gửi `!` tới cầu. `fault=false` chỉ khi kết thúc chương trình hoặc STOP chủ động; lỗi có `fault=true` (thiếu trường cũng xem là lỗi), gửi thêm `FAULT` tới Nano để giữ khóa chương trình đến lần PERMIT mới. Master thấy sid mới qua STATUS. Khóa của Uno B được đọc riêng qua cờ armed |
| Chẩn đoán trong STATUS | Slave → Master | `why` cho biết nguyên nhân ở app Slave, `diag` chuyển chẩn đoán CAN gần nhất. `g` có token, lỗi cầu, lỗi slave và cờ góc mới |

**Độ mới qua hai đồng hồ.** Slave lưu giờ monotonic khi phát từng challenge. Chỉ nhận gói điều khiển có echo của challenge thuộc phiên và còn dưới 500 ms tính từ khi phát. Master cũng hết hạn nếu không còn STATUS mới trong 500 ms. Dùng đồng hồ cục bộ để đo tuổi mẫu ESP/COM, khoảng ngừng và RTT. Không lấy hai giờ Windows trừ nhau. Với encoder đứng yên, số mẫu vẫn phải tiến dù bảy góc bằng lần trước; khi ESP ngừng lấy mẫu, Master phải ngừng cấp đích và phát STOP. Mẫu sai không gia hạn watchdog. Bản tin JSON không cần gửi toàn bộ log hoặc dữ liệu mesh 3D.

### 5.4 App Slave ⇄ Nano A và Nano A ⇄ Uno B

**Khôi phục có thao tác người dùng:** STATUS thêm `ackPose` là counter POSE mới nhất đã được chuyển sang UART; app Master giữ tối đa 64 cặp counter/con trỏ Playback để lưu mốc đã xác nhận, không dùng thời gian tiếp tục trôi khi mất mạng một chiều. START thêm `resume=true` chỉ cho ENCODER/PLAYBACK, vẫn kiểm tra sid/seq/challenge và quyền Slave mới. Khi đó Nano nhận `START RESUME ENCODER` hoặc `START RESUME PLAYBACK` trong frame UART hiện có. RESUME yêu cầu góc Slave mới, E-stop đóng và PERMIT; giữ góc hiện tại, bỏ pha HOME. START thường không đổi.

Bit 3 (`8`) của `panelFlags` G1 báo Nano hỗ trợ RESUME và HOME riêng; app mới vẫn đọc Nano cũ nhưng không bật khôi phục khi thiếu bit này. `START HOME` dùng mode mạng/G1 bằng 6: HOME → giữ 3 giây → khóa, không theo encoder hoặc phát quỹ đạo sau đó. Lệnh HOME vẫn cần quyền/độ mới/CAN/PWM; lỗi encoder Master không ngăn HOME. Local ESP32-S3 báo `resumeV1=1` trong JSON UART và hỗ trợ cùng ba lệnh ASCII mới. Không đổi khung CAN, checksum hay watchdog 500 ms.

UART cầu dùng **115200/8N1**, XOR và LF, tối đa 150 byte trước LF. App nhận diện cầu qua `@G1`. Lệnh có dạng `@C boot epoch seq START mode*XX`, cùng tiền tố cho `HB`, `MOVE ...`, `TRACK ... 40`. Byte `!` yêu cầu khóa ngay. `XX` là checksum XOR hai chữ số hex. App Slave tạo frame UART sau khi kiểm tra gói Internet.

Bản chương trình 21/12/2026 thêm `@C boot epoch seq FAULT*XX`: khóa và chốt lỗi tại Nano, `reasonA=8`. `!` sau đó không xóa chốt. `START RECORD_FOLLOW` và `START PLAYBACK` được nhận khi Nano khỏe, E-stop đóng và chưa chốt lỗi, dù chưa nhấn PERMIT; các chế độ khác vẫn cần PERMIT. Sau lỗi/watchdog/E-stop, nhả rồi bấm PERMIT mới mở lại quyền. START luôn là thao tác chủ động; HB không cấp quyền.

Cầu trả trạng thái ASCII ở 10 Hz và gửi D1 khi nhận chẩn đoán lỗi trên CAN. Thứ tự trường đúng theo firmware:

```text
@G1 boot epoch millis state home trackReady token canOK err onlineB pwmOK armedB reasonB trackCap anglesFresh reasonA mode q0 q1 q2 q3 q4 q5 q6 q7*XX
@D1 token fault seq got need eflg*XX
```

Firmware Nano có bảng nút nối thêm `panelFresh panelFlags` trước `*XX`, tổng 27 số. Bit 0 của `panelFlags` là E-stop, bit 1 là quyền nút PERMIT, bit 2 là quyền START chương trình không cần nút (không chốt lỗi và E-stop đóng). App vẫn kiểm tra độ mới UART, CAN/PWM, trạng thái khóa và challenge mạng trước START. Nano cũ không có bit 2 vẫn yêu cầu cấp quyền như trước; cần cập nhật app cả hai laptop và Nano để bỏ nút cho chương trình.

`state` bằng 0/1/2 tương ứng LOCKED/STARTING/RUNNING. Mode 0…5 lần lượt là ENCODER, MANUAL, AUTO, RECORD_HOLD, RECORD_FOLLOW, PLAYBACK. Ghi giữ yên chạy tại Master. `reasonA` bằng 0 khi chưa có lỗi, 1 khi nhận STOP, 2 khi thiếu heartbeat/đích, 3 khi HOME quá hạn, 4 khi đổi token, 5 khi lỗi trạng thái/CAN/capability và 6 khi bộ phát CAN tự khóa. `reasonB` do Uno B trả về. Khi A chưa xác nhận HOME, A chỉ phát đích HOME. Với PLAYBACK, A yêu cầu MOVE đến điểm đầu rồi mới cho phép TRACK.

| CAN ID đang có | Bên phát | Công dụng |
|---|---|---|
| 0x080 / 0x100 | A | STOP ưu tiên / heartbeat gắn token của B |
| 0x200 / 0x210 | A | MOVE / TRACK phân mảnh theo protocol.c, có token, seq, index, bit cuối và CRC16 của nội dung lệnh |
| 0x300 | B | Status, token, armed, reason, sequence đã nhận, cờ CAN và PWM |
| 0x301 / 0x302 | B | Hai nửa của cùng snapshot góc PWM; chỉ ghép khi seq và token khớp |
| 0x303 / 0x304 | B | Capability TRACK theo token / chẩn đoán lỗi RX như ORDER, CRC, POSE, BUS |

Tái dùng logic `test_master`, `protocol` và wrapper CAN đã sửa thứ tự RX. Cầu AVR cần bộ đệm cố định và log theo sự kiện; đo SRAM/stack khi build và khi UART/CAN cùng tải. Mỗi cầu chỉ giữ một pose chờ. Khi STOP, hủy cả mảnh CAN đang gửi và lệnh chưa phát.

## 6. Tín hiệu và thao tác vận hành

1. **Chuẩn bị mạng.** Cài Tailscale trên hai laptop, đăng nhập cùng tailnet. Trên mỗi máy chạy `tailscale ip -4` và `tailscale status`. Ghi lại IP của mình và peer. Chạy `tailscale ping <IP-peer>` ở hai phía để xem máy kia có tới được và đường truyền là direct hay qua relay. RTT của app sẽ đo trên chính luồng điều khiển. Xem [các loại kết nối Tailscale](https://tailscale.com/docs/reference/connection-types).
2. **Cấu hình quyền.** Cho phép đúng hai máy trao đổi UDP 15060 trong chính sách tailnet và Windows Firewall, giới hạn rule theo IP peer và IP/interface Tailscale. Không cần chuyển tiếp cổng điều khiển 15060 từ router ra Internet. Nếu dùng chính sách grants, kiểm tra cả các quyền rộng đang có vì các grant được cộng lại. Xem [Tailscale grants](https://tailscale.com/docs/features/access-control/grants).
3. **Mở phía Slave.** Đặt robot gần HOME. Chọn Internet – Slave, COM chính của A, tùy chọn COM log riêng của B. Nhập lần lượt IPv4 Tailscale của laptop Slave và IPv4 của Master, rồi bấm **Kết nối**. Kiểm tra UART OK, LOCKED, slave=1, PWM=1 và CAN 0x00.
4. **Mở phía Master rồi cấp quyền tại Slave.** Chọn Internet – Master, COM ESP, nhập IPv4 Master rồi IPv4 Slave, cùng port với Slave. Bấm **Kết nối**. Chờ hai app hiện **Peer online**. Trên Slave bấm **Cho phép chạy tại Slave** và kiểm tra **Quyền đã cấp**. Với encoder, Master cần zero 50/50 và cả bảy cảm biến OK. Hai máy đều hiển thị góc PWM do Uno B trả về.
5. **START theo encoder.** Master lấy mẫu ESP, gửi START và cập nhật đích mới nhất. Slave kiểm tra quyền tại chỗ rồi yêu cầu A chạy HOME. A gửi heartbeat và MOVE HOME trên CAN. Khi B báo tám góc PWM bằng 0 liên tục trong 3 giây, A bắt đầu dùng đích encoder mới nhất. HOME quá 15 giây thì khóa. Luồng khi chạy là `mẫu ESP → q mạng → q UART → MOVE CAN → PWM → STATUS ngược về Master`.
6. **Đang chạy.** Theo dõi góc đích và góc PWM trong bảng, tuổi gói peer và số gói pose bỏ. Master còn hiển thị thời gian từ HELLO đến STATUS phản hồi, gồm cả thời gian chờ phát STATUS. Người cạnh robot có thể bấm STOP ngay tại Slave. Với STOP từ Master, độ trễ phụ thuộc mạng. Nếu đường truyền đứt, watchdog tại chỗ xử lý.
7. **Dừng và kết nối lại.** Cầu gửi STOP, Uno B giữ góc PWM cuối, app hiển thị LOCKED và nguyên nhân đầu tiên. Sau mất mạng, đổi token, reset board hoặc đổi COM, xóa quyền và đích cũ. Ghép phiên mới, cấp phép lại ở Slave, rồi bấm START mới ở Master.

| Chức năng trên Master | Thực thi trong chế độ Internet |
|---|---|
| Ghi giữ yên | ESP xuất mẫu về PC Master ở 50 Hz. Nếu đang điều khiển robot, phải STOP và nhận LOCKED trước khi chuyển sang ghi giữ yên. Sau đó có thể ghi riêng tại Master, không gửi START chuyển động, HOME hoặc POSE sang Slave. Lưu JSON trên Master |
| Ghi có chạy theo | Xin quyền như chạy encoder. Qua HOME mới bắt đầu bản ghi. Mạng nhận pose khoảng 20 Hz, file PC Master lưu mẫu gốc 50 Hz. Lỗi nguồn/mất phiên làm ngắt bản ghi theo và khóa robot |
| Phát lại | Master đọc file trên PC. Sau HOME, gửi điểm đầu bằng MOVE, đợi cầu xác nhận góc PWM mới trùng điểm đầu. Sau đó mới chạy đồng hồ file và gửi TRACK mỗi 40 ms. Kết thúc khi Slave xác nhận điểm cuối hoặc báo timeout. Góc đã ghi bao gồm scale kẹp lúc ghi |
| Test thủ công / tự động | Cùng trình tự cho phép, START, HOME và STOP. Ở MANUAL, đích đến từ giao diện Master. Ở AUTO, cầu A chạy profile từng khớp ±10°, kẹp ±5° sau HOME. Cả hai chế độ đều cần heartbeat từ Master |
| Camera / log | Camera laptop Slave có thể xem cục bộ ngay trong vai trò Slave. Nếu cần xem ảnh từ Master, dùng luồng video UDP riêng, ví dụ 15061, theo worker JPEG đã có. Ưu tiên điều khiển khi thiếu băng thông. Nhãn log ghi rõ ESP, PC Master, PC Slave, cầu A hay Uno B |

## 7. Mất kết nối và nguyên nhân khóa

| Sự kiện | Hành vi dự kiến và cách kiểm tra |
|---|---|
| Rút USB ESP hoặc encoder lỗi khi chạy theo | Master báo lỗi nguồn, gửi STOP và dừng cấp mẫu. Slave không được làm mới lease bằng đích cũ |
| Internet mất một chiều, peer ngủ, app Master treo | Challenge/STATUS/HB hoặc POSE hết hạn 500 ms. Slave hủy quyền và yêu cầu A STOP. Đo thời gian tới lệnh STOP tại từng tầng; khoảng 500 ms là ngưỡng cục bộ, không bảo đảm servo thực dừng cơ học trong 500 ms |
| App Slave treo, rút USB A | A hết HB/đích và khóa; nếu A mất nguồn thì B hết heartbeat/CAN pose và khóa bằng watchdog hiện có |
| CAN đứt, Uno B reset, token đổi hoặc RX lỗi | A ngừng phát chuyển động. Tìm dòng **Cầu/CAN đổi trạng thái** kèm token và reason, hoặc **CAN RX** khi B gửi được chẩn đoán. COM log tùy chọn tại Slave cho xem thêm dòng `[LOCK]` của B. Bảng góc hiện dấu gạch khi thiếu phản hồi mới |
| UDP trùng, đảo thứ tự, trễ, từ IP khác hoặc phiên trước | Bỏ gói, không đổi đích hoặc kéo dài lease. STOP có ưu tiên riêng trong phiên hợp lệ. Kết nối lại không phát quỹ đạo còn dang dở |
| Lỗi chỉ ở video hoặc ổ đĩa | Video bỏ frame cũ. Báo lỗi lưu file trên Master, giữ bản ghi tạm để lưu lại. Worker video/file không chặn vòng điều khiển |

Log chỉ ghi chuyển trạng thái, START/STOP, nguyên nhân khóa và thống kê lỗi gộp tối đa một lần/giây cho mỗi loại. Hiển thị riêng **STOP đã yêu cầu**, **cầu đã nhận** và **Uno B đã khóa**. STOP phần mềm giữ lệnh PWM cuối; người cạnh robot cần có cách ngắt nguồn servo trực tiếp khi nghiệm thu.

## 8. Trình tự triển khai và nghiệm thu

| Bước | Việc thực hiện | Điều kiện đạt |
|---|---|---|
| 1. Kiểm tra nguồn encoder | Thêm SOURCE cho ESP; thử với laptop Master và tay master khi không có CAN ở đầu ESP | Mở COM không gây chuyển động, đủ 7 mẫu, đúng dấu/zero/scale. Mất cảm biến có nguyên nhân rõ |
| 2. Thử cầu trên bàn | Nạp sketch A, nối MCP A–B, kiểm tra capability, token, status và lỗi RX trước khi cấp nguồn công suất servo | CAN 125k/8MHz, hai nửa góc ghép đúng, xử lý STOP trong lúc phân mảnh, reset không tự START |
| 3. Thử app và giao thức | Hai app/loopback với UART mô phỏng, sau đó hai laptop trên LAN và tailnet. Chèn gói mất/trùng/trễ, đổi phiên, đóng app khi đang chạy | Mỗi START chỉ chạy một lần, dữ liệu cũ không gia hạn quyền, STOP không phải chờ GUI/video. Lưu log hai phía để đối chiếu |
| 4. Thử trên robot | Có người tại Slave; bắt đầu gần HOME với bản ghi nhỏ, thử riêng vai đồng bộ và kẹp, sau đó thử END/STOP ở cả hai máy | Xác nhận chiều, biên độ, trình tự HOME, điểm đầu/cuối và quyền tại chỗ. Rút từng kết nối phải khóa và cần START mới |
| 5. So sánh vận hành | Ghi giữ yên, ghi theo, lưu/xóa/phát file cũ và mới, manual, auto, scale. Đo RTT trung vị/p95, khoảng trống giữa pose, số gói bỏ và thời gian khóa trên mạng thật | Báo cáo riêng direct/relay, có/không video. Đối chiếu bản cục bộ đã chạy tốt; chạy lại test giao thức, GUI và EXE cho cả hai vai trò |

## 9. Quyết định cần chốt khi bắt đầu làm phần cứng

- Tài liệu dùng **Nano Classic 5 V + MCP2515/TJA1050 8 MHz** làm cầu A. Đối chiếu đúng tên board, điện áp và ký hiệu thạch anh trên module bạn có trước khi nạp hoặc cấp điện.
- Một cáp USB điều khiển tới A là đủ để vận hành. Cáp USB thứ hai tới B phục vụ chẩn đoán. Giao diện cần cho nhận biết hai vai trò kể cả khi Windows đổi số COM.
- Thư viện quỹ đạo đặt trên PC Master. Phía Slave nhận đích theo thời gian để người ở Master có thể STOP và theo dõi một phiên duy nhất. Khi mạng không đủ độ mới, hệ thống khóa và yêu cầu thao tác lại.
- Để thử camera, sau khi hai app báo Peer online, cho phép cổng UDP điều khiển + 1 (mặc định 15061) từ Slave sang Master trong tailnet và firewall. Bật camera tại Slave, chọn camera USB tại đó, bật nhận bằng nút camera ở Master. Ảnh và lệnh chạy qua hai worker riêng.
- Nếu START bị mờ, kiểm tra theo thứ tự COM đúng firmware → hai IP nhập đảo thứ tự ở hai máy → peer online → quyền tại Slave → CAN/PWM → zero và từ trường. Nếu mất mạng, dừng ở cả hai đầu, khôi phục liên lạc, cấp quyền mới rồi mới START. Nếu chỉ cần ghi giữ yên, người cầm master có thể ghi với ESP đã zero dù peer chưa online.
