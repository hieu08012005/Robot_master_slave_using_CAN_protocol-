# Robot 6-DOF — app UART/CAN, camera USB và mô hình slave

**Điều khiển qua Internet bằng hai laptop (29/11/2026).** Bản EXE bàn giao trên máy này nằm ở `dist/Internet/Robot6DOF.exe`. Mở cùng bản trên cả hai laptop. Chọn **Internet – Master** trên máy cắm ESP32-S3 và **Internet – Slave** trên máy cắm Nano Classic A làm cầu USB–CAN. Cả hai app cần thấy peer trước khi người cạnh robot bấm **Cho phép chạy tại Slave**. Sau đó người cầm tay master mới bấm **START**. Mặc định app mở ở **Cục bộ**. [Hướng dẫn đấu dây, cài đặt và vận hành hai laptop](THIET_KE_MASTER_SLAVE_INTERNET.md)

**Sửa khóa `reason=4 / CAN=0x00` — 28/11/2026:** tái hiện bằng thư viện MCP2515 thật và mô hình SPI: RXB1 giữ mảnh cũ trong lúc RXB0 nhận mảnh mới, hàm đọc cũ có thể trả `0,2,1`, khiến MOVE hợp lệ bị từ chối ORDER dù EFLG=0. Wrapper mới xử lý mảnh rollover đang chờ trước RXB0 vừa được nạp lại. Uno thêm chẩn đoán lỗi ghép gói, master chuyển lên app bằng `[SLAVE RX]`. Nạp lại **cả hai sketch trong repo này**; không cần thay EXE. Xem [README slave](firmware/can101/code_slave_101/README.md). Chưa xác nhận trên bus/robot thật của người dùng; giữ kiểm tra CRC/thứ tự/giới hạn và cơ chế khóa.

**Ghi/phát quỹ đạo — 28/11/2026:** tab **Quỹ đạo** trên app UART/CAN mặc định ghi 7 góc lệnh master, gồm kẹp, mỗi 20 ms. Slave giữ yên khi ghi; có tùy chọn chạy theo sau HOME. Kết thúc, đặt tên và lưu thành chương trình JSON trên PC; chọn chương trình để chạy lại một lượt hoặc xóa. Tối đa 10 phút / 30.000 mẫu. Nạp cả master UART và Uno mới, dùng EXE đã build lại. Xem [hướng dẫn quỹ đạo](HUONG_DAN_QUY_DAO.md) về thao tác, thư mục lưu, log và giới hạn kiểm chứng. Các chế độ encoder/thủ công/tự động, scale kẹp và màn hình MOVE cũ được giữ lại.

**Bản hiện tại 26/11/2026:** bấm đúp `dist/Robot6DOF.exe` mở app điều khiển **ESP32-S3 qua USB-UART**, không dùng Wi-Fi ESP32. Chọn COM, xem log, START/STOP, test slave thủ công/tự động, camera USB tại laptop và mô hình slave từ STEP. **Kết nối không tự chạy; phải START.** Dùng firmware mới [code_master_uart_101](firmware/can101/code_master_uart_101/README.md) và Uno `code_slave_101`. Xem [hướng dẫn vận hành mới](HUONG_DAN_APP_UART_CAN.md) trước khi nạp/chạy.

**Sửa bám encoder chậm:** nạp lại cả master UART và Uno: encoder 1°/20 ms, CAN pose 50 ms, TX UART có bộ đệm/không chờ snapshot. HOME/test vẫn 1°/40 ms; START/STOP/watchdog, HOME và góc giới hạn không đổi. Không cần đổi EXE. Kết quả mô phỏng đổi 30°: tới đích 1231 → 639 ms, chưa đo trên servo thật.

**Giao diện tiếng Anh và bảng nút Nano (07/12/2026).** Mở `dist/EnglishDashboard/Robot6DOF.exe` để dùng màn hình chính, camera lớn và khung 3D thu gọn. Nano A đọc CHO PHÉP ở A3, dừng khẩn ở A4 và còi ở A5. ESP32 có còi GPIO7. [Hướng dẫn chạy và đấu dây](HUONG_DAN_APP_UART_CAN.md#nút-vật-lý-trên-master-và-slave)

Mô hình STEP thể hiện góc lệnh PWM slave báo về, không phải góc đo thực; trục/chiều 3D và kẹp chưa hiệu chuẩn cơ khí. App giữ nguyên màn hình MOVE cũ qua `--uart-move`; màn hình NMEA/UDP hai laptop cũ mở bằng `--network-control`. Các mục lịch sử bên dưới mô tả các chế độ riêng đó.

**CAN robot 25/11/2026:** [Hướng dẫn chạy](firmware/can101/HUONG_DAN_CHAY_CAN101.md): chia bước tay/kẹp 1°/40 ms, tự bắt đầu một lần sau điều kiện chờ, giữ HOME cũ; STOP/lỗi vẫn khóa tới START/PREPARE mới. Bản test góc và bản encoder đều đã cập nhật; không đổi ứng dụng Windows.

Ứng dụng Windows dùng **PyQt5**, UART **115200 / 8N1**. Riêng chế độ cũ `--network-control` dùng điều khiển **UDP 50 Hz** và video **JPEG qua UDP**, hai laptop chọn Master hoặc Slave qua IPv4 Tailscale/LAN. Chế độ UART/CAN mặc định mới chỉ cần một laptop và camera cục bộ.

Mã ứng dụng nằm trong **một file `main.py`**, chia thành các phần có trách nhiệm rõ ràng. Thư mục `tests/` chỉ chứa kiểm thử, không cần đưa lên máy chạy `.exe`.

**Tài liệu bàn giao:** xem [HANDOVER.md](HANDOVER.md) để nắm trạng thái dự án, bản đồ mã nguồn, hợp đồng firmware, thao tác test/vận hành, lỗi đã xử lý, bản EXE, kế hoạch nghiệm thu phần cứng và quy trình tiếp tục bảo trì. Kết quả kiểm chứng đã ghi nhận nằm trong [VALIDATION.md](VALIDATION.md).

## Firmware đọc encoder AS5600 — bổ sung 03/11/2026

**Chẩn đoán Uno CAN init=FAILED (24/11/2026):** `code_slave_101` in bước lỗi RESET/BITRATE/NORMAL/ONE_SHOT và thanh ghi MCP2515, lặp mỗi 2 giây khi chưa khởi tạo được. Xem [README slave](firmware/can101/code_slave_101/README.md); log giúp phân biệt SPI mất phản hồi (FF/00) với lỗi chuyển chế độ. Không thay giao thức, góc test hoặc thao tác START.

**Sửa mất log Serial (23/11/2026):** các sketch CAN ESP32-S3 đã sửa thứ tự UART thành **RX44, TX43** theo API `Serial.begin(baud, config, rxPin, txPin)`. Lỗi cũ có thể chỉ hiện ROM, mất log chương trình và không nhận START dù cắm đúng cổng UART/COM. Có sketch [Serial_Boot_Test](firmware/can101/Serial_Boot_Test/README.md), bản xuất `E:\code_robot6_dof\Serial_Boot_Test`, chỉ in ALIVE/echo để kiểm tra hai chiều; cần nạp lại master sau khi test.

**Master test góc tới slave (23/11/2026):** [Master_CAN_Angle_Test](firmware/can101/Master_CAN_Angle_Test/README.md), bản xuất `E:\code_robot6_dof\Master_CAN_Angle_Test`. ESP32-S3 tự gửi profile từng khớp ±10° (kẹp ±5°), HOME xen kẽ mỗi 3 giây, pose 10 Hz, J2=J1 và giữ giới hạn servo gốc. Dùng **CAN125 kbit/s / 8 MHz**, session/heartbeat/CRC/fragment tương thích **code_slave_101**; gõ START trên Serial; Uno tự chạy từ MOVE hợp lệ, không cần nút D3/D4 mặc định. STOP/! khóa cho tới START mới. Không cần encoder/Wi-Fi, khác test tutorial 500 kbit/s.

**Test MCP2515 theo tutorial (19/11/2026):** bộ [MCP2515_Tutorial_Test](firmware/can101/MCP2515_Tutorial_Test/README.md), bản xuất `E:\code_robot6_dof\MCP2515_Tutorial_Test`, có Sender_Test và Receiver_Test. Dùng **500 kbit/s / 8 MHz / normal mode**, ID dữ liệu 0x036/DLC2 và phản hồi ứng dụng 0x037/DLC0, bộ đếm giả lập, Serial 115200. ESP32-S3 gửi/Uno nhận hoặc hai ESP32-S3; decoder cần đặt **500000 bit/s**, khác CAN101 và test cũ 125000. Xem README để đấu chân và phân biệt phản hồi ứng dụng với bit ACK CAN.

**Test CAN độc lập (18/11/2026):** sketch [CAN_Test_101](firmware/can101/CAN_Test_101/README.md), bản xuất `E:\code_robot6_dof\CAN_Test_101`. Chỉ MCP2515 8 MHz/CAN 125 kbit/s, gửi một frame mỗi 100 ms, ID 0x123/124/125 và dữ liệu có bộ đếm; Serial phân biệt lần thử với ACK thực tế. Có thể nạp cùng sketch lên Uno làm node thứ hai (ID 0x321/322/323). Không Wi-Fi/encoder/servo; xem README để đo SPI và CAN đúng chân.

**Chẩn đoán Wi-Fi CAN101 (17/11/2026):** master có log boot/AP/CAN/encoder, khởi tạo Wi-Fi trước ngoại vi và thử lại khi lỗi. Sketch kiểm tra Wi-Fi độc lập ở [firmware/can101/WiFi_Test_101](firmware/can101/WiFi_Test_101/README.md), bản xuất `E:\code_robot6_dof\WiFi_Test_101`. Xem mục “Không thấy Wi-Fi” trong README master.

**CAN 101 + WebSocket (15/11/2026):** [firmware/can101/code_master_101/README.md](firmware/can101/code_master_101/README.md) mô tả cặp ESP32-S3 master/Uno slave dùng MCP2515 8 MHz/TJA1050, CAN 125 kbit/s. Bản xuất tại `E:\code_robot6_dof\code_master_101` và `E:\code_robot6_dof\code_slave_101`. Giữ chuỗi MOVE ở tầng ứng dụng, phân mảnh/CRC/session trên CAN; servo chạy không chặn, watchdog 500 ms, master stop latch và slave tự bật PWM sau MOVE hợp lệ (không ARM). ESP32 phát Wi-Fi và web theo dõi có STOP. Đây là cặp firmware riêng; không thay giao thức UART của ứng dụng Windows.

**Master 7 encoder điều khiển slave:** xem [firmware/robot_master7/README.md](firmware/robot_master7/README.md). Sketch `RobotMaster7` được xuất tại `E:\code_robot6_dof\robot 6 dof 100`, lấy tư thế khởi động làm HOME và gửi MOVE qua UART riêng GPIO17. E7 dùng SDA GPIO35; đọc lưu ý bộ nhớ Octal trước khi dùng chân này. Góc vai chung J1/J2 được giới hạn -30…30° theo giao giới hạn hai servo trong code slave tham chiếu.

Sketch Arduino IDE cho ESP32-S3 nằm trong [firmware/as5600_uart](firmware/as5600_uart/README.md), gồm các module `.c/.h` và file `AS5600_UART.ino`. Bản làm việc được xuất tại `E:\code_robot6_dof` theo yêu cầu. Mặc định đọc 6 AS5600 có SDA riêng GPIO20/21/47/48/45/0 và SCL chung GPIO19; có thể cấu hình chỉ đọc 4 kênh. Xuất góc/trạng thái lên Serial Monitor bằng UART0 115200/8N1 qua cầu USB–UART. Đọc lưu ý GPIO19/20 dùng chung native USB và GPIO0/45 ảnh hưởng khởi động trong README firmware trước khi nạp.

Luồng đo này là văn bản cho Serial Monitor, chưa phải dữ liệu NMEA DAT/HB/EMG hoặc lệnh MOVE dùng bởi ứng dụng. Firmware đo không thay đổi giao thức điều khiển hay thực hiện chuyển động robot.

**Test từng module (10/11/2026):** mở [AS5600_Single_Test.ino](firmware/as5600_uart/AS5600_Single_Test/AS5600_Single_Test.ino) trong Arduino IDE. Sketch độc lập dùng Wire, SDA GPIO20/SCL GPIO19, UART 115200/8N1; vẫn xuất góc khi cảnh báo nam châm, kèm STATUS/MD/ML/MH/AGC/MAG. Xem [hướng dẫn test một encoder](firmware/as5600_uart/AS5600_Single_Test/README.md) để lần lượt thay module vào cùng bộ dây.

## Điều khiển trực tiếp 3D + UART MOVE — bổ sung 27/10/2026

**Bấm đúp [uart_move.cmd](uart_move.cmd)** để mở màn hình điều khiển MOVE riêng. Cũng có thể mở màn hình cũ bằng `--network-control` rồi bấm **3D + UART MOVE**, hoặc chạy:

```powershell
.\.venv\Scripts\python.exe main.py --uart-move
.\dist\Robot6DOF.exe --uart-move
```

Launcher ưu tiên EXE trong `dist`; nếu chưa có EXE thì dùng `.venv`. Sau khi sửa source phải build lại để launcher chạy bản mới. Mã của cả hai màn hình vẫn nằm trong một **`main.py`**. Màn hình Master/Slave và test local cũ tiếp tục dùng giao thức NMEA/UDP như các phần bên dưới.

### Mô hình HTML và kẹp J7

Mô hình lấy từ file người dùng cung cấp `E:\3D_robot_6_dof\V4_1\viewer\MASTER_V4_1_XEM_CHUYEN_DONG.html`, nhúng nén cùng Three.js vào `main.py`. Không cần Internet, CDN, thư mục CAD hoặc file HTML bên ngoài khi chạy. File gốc không bị sửa. PyQtWebEngine hiển thị 165 mesh gốc và ba mesh minh họa kẹp J7 gắn tại đầu tay cầm, tổng 168 mesh.

Các góc J1–J6 trên HTML gốc được ánh xạ lần lượt thành **J0, J1/J2, J3, J4, J5, J6** trên app. Thêm **J7** cho kẹp: +87 mở hết, -76 đóng hết. Hình học và khoảng mở kẹp là minh họa, chưa hiệu chuẩn theo cơ khí Slave. Xoay, zoom, dịch mô hình bằng chuột; có nút phối cảnh/nhìn trước/nhìn bên/vừa khung. Mô hình là preview của góc đặt, không phải góc đo thực từ robot. Xem [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) về thư viện nhúng.

### UART MOVE và giới hạn cố định

Quét COM tự động mỗi hai giây khi chưa kết nối; có nút Quét COM để cập nhật ngay. Chọn đúng MCU rồi bấm **Kết nối**. Baudrate cố định **115200 / 8N1**, không flow control. Kết nối hoặc mở lại COM không tự gửi HOME, không phát lệnh đang giữ từ lần trước. Realtime mặc định tắt.

| Điều khiển | Trường UART | Góc min / max | Ban đầu |
|---|---|---|---|
| Base | J0 | -80 / +97 | 0 |
| Shoulder | J1 và J2 cùng giá trị | -30 / +40 | 0 |
| Elbow | J3 | -43 / +67 | 0 |
| Wrist 1 | J4 | -73 / +91 | 0 |
| Wrist 2 | J5 | -77 / +78 | 0 |
| Rotate | J6 | -74 / +89 | 0 |
| Gripper | J7 | -76 / +87 | 0 |
| stepDelay | Tham số cuối, ms | 5 / 40 | 20 |

Góc nguyên theo độ, biểu diễn **robotAngle tương đối**. Không đổi sang microsecond hoặc góc tuyệt đối servo tại laptop; firmware thực hiện quy đổi theo cơ khí. Thanh trượt và ô số đồng bộ hai chiều, J2 không có thanh trượt riêng.

```text
MOVE <J0> <J1> <J2> <J3> <J4> <J5> <J6> <J7> <stepDelay>\n
MOVE 10 15 15 -20 5 0 30 87 20\n
```

Trên dây là ASCII, một dấu cách giữa các trường và **một byte LF** kết thúc; `\n` trong ví dụ diễn tả byte LF. Không thêm `$`, checksum, HB hoặc EMG vào giao thức MOVE. J2 luôn tự sao chép J1 khi encode; kiểm tra lại đủ bảy góc/giới hạn trước khi ghi UART.

1. Kéo slider/nhập số để xem mô phỏng; khi Realtime tắt, bấm **Gửi lệnh** để gửi pose hiện tại.
2. Bật **Gửi thời gian thực (Realtime)**: gửi pose cuối sau **100 ms không còn thay đổi** góc hoặc stepDelay. Khi kéo liên tục, chờ dừng thay đổi mới gửi; không phát lại từng vị trí trung gian. Chỉ bật checkbox không tự gửi lệnh.
3. **MIN / HOME (0°) / MAX** cạnh mỗi khớp gửi ngay một pose đầy đủ khi COM online, kể cả Realtime tắt. Hai nút kẹp cũng gửi ngay.
4. **RESET ALL HOME** đặt mọi góc 0, stepDelay 20, gửi đúng một khung `MOVE 0 0 0 0 0 0 0 0 20\n` khi online. Không gửi các pose trung gian của thao tác reset.
5. Khi chưa kết nối, các nút preset/reset chỉ đổi mô phỏng và ghi log, không giữ lệnh để gửi sau khi kết nối.
6. Terminal hiển thị **TX** sau khi ghi đủ khung UART, **RX** là phản hồi MCU; có log xoay vòng `%LOCALAPPDATA%\Robot6DOF\uart-move.log`. TX thành công không phải ACK từ firmware. Phản hồi không có LF vẫn hiển thị theo từng đoạn giới hạn.

**Ngắt/mất COM:** hủy debounce và mailbox chờ, tắt Realtime, đóng cổng trong worker, không tự reconnect/resend. GUI không chờ I/O hoặc thread shutdown. Lệnh đã được MCU nhận có thể vẫn đang thực hiện. **Giao thức MOVE được yêu cầu chưa có STOP/EMG/heartbeat/watchdog**: app không tự chèn lệnh dừng của NMEA vào MOVE. Firmware phải xác định cách dừng motor khi mất UART; watchdog 500 ms ở các phần Master/Slave bên dưới thuộc chế độ cũ. HOME là lệnh chuyển động về 0, không phải E-stop.

### Kiểm chứng màn hình MOVE không cần MCU

```powershell
.\.venv\Scripts\python.exe -m unittest discover -s tests -v
.\.venv\Scripts\python.exe main.py --uart-move --smoke-test
```

Smoke MOVE dùng **`loop://` nội bộ** của pyserial, không mở COM vật lý: kiểm tra TX/RX chính xác, khởi tạo WebGL, pose 3D, J2=J1 và kẹp J7. Exit 0 nếu đạt, 1 nếu lỗi; timeout readiness 20 giây. Smoke này cần session Windows có đồ họa; GUI điều khiển bình thường chỉ kết nối COM do người vận hành chọn. Script build chạy cả source và frozen MOVE smoke.

## 1. Chạy từ mã nguồn

Đã kiểm tra trên Windows x64, Python 3.10.6. Bộ dependency hiện tại dùng Python **3.10–3.13 x64**; nên dùng **3.10 hoặc 3.12** để build cùng bộ thư viện này. Không dùng Python 32-bit.

```powershell
cd E:\App_robot_6dof
py -3.10 -m venv .venv
.\.venv\Scripts\python.exe -m pip install --upgrade pip
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe main.py
```

Nếu Python 3.10 không được đăng ký trong `py`, thay `py -3.10` bằng đường dẫn đầy đủ đến `python.exe`. Môi trường `.venv` đã được tạo trong dự án này.

## 2. Thiết lập Tailscale và kết nối

1. Cài Tailscale trên cả hai laptop và đăng nhập vào cùng tailnet. Xem IPv4 từng máy bằng `tailscale ip -4`.
2. Trên Master, nhập **IP Tailscale của Slave**. Trên Slave, nhập **IP Tailscale của Master**. Không nhập IP của chính máy đang chạy ứng dụng.
3. Chọn cùng **Port**, mặc định **15050** trên hai máy. Control dùng UDP **15050**, video dùng UDP **15051** (`Port+1`). Mỗi máy chỉ chạy một instance cho mỗi cặp port. Bản cũ dùng 5050; cổng đó có thể bị dịch vụ Windows CDPSvc chiếm, nên bản mới chuyển sang 15050.
4. Cho phép ứng dụng nhận UDP trong Windows Firewall; nếu tailnet có ACL/grants, cho phép đúng hai thiết bị giao tiếp UDP ở hai port này. Không cần mở port trên router ra Internet.
5. Chọn mode trước khi kết nối. Mode, địa chỉ và giới hạn khớp bị khóa trong lúc UART/mạng đang chạy.

**Master:** cắm MCU Master → Quét COM → chọn COM → Connect → Start Network. MCU phải gửi `DAT` liên tục, khuyến nghị ít nhất 50 Hz. Các slider chỉ hiển thị, không dùng để ra lệnh chuyển động.

**Slave:** cắm MCU Slave → chọn COM → Connect → Start Network → chọn camera index, chất lượng JPEG (mặc định 65%), FPS (20), chiều rộng (640) → Start Camera. Khi đã nhận DAT còn mới và UART hoạt động, bấm **Cho phép chạy lại (Slave)** để bắt đầu đẩy góc xuống MCU.

Trước khi cho phép chạy, đặt Min/Max của từng khớp theo robot thực tế (mặc định ±180°). Kiểm tra vị trí Master phù hợp với vị trí Slave: khi cho phép chạy, app gửi góc Master hiện tại, không tự nội suy quỹ đạo hay giới hạn tốc độ.

Sau watchdog/E-stop, Slave giữ trạng thái dừng. Khi kết nối đã phục hồi, **người vận hành bấm Cho phép chạy lại**. Nếu Master bị khóa E-stop, bấm **Reset E-stop (Master)** trước, sau đó cho phép Slave chạy lại. Không tự động khôi phục chuyển động chỉ vì mạng đã nối lại.

## Test cả hai mode trên một laptop (không cần MCU / Tailscale)

Đóng các bản app cũ. **Bấm đúp `test_local.cmd`** trong thư mục dự án: script kiểm tra cổng trên cả hai IP loopback, chọn chung một cặp cổng còn trống (ưu tiên 15050/15051), rồi mở hai cửa sổ từ `.exe` mới, hoặc từ `.venv` nếu chưa có `.exe`. Nếu cổng ưu tiên bận, script thử 16050, 17050, 18050, 23000 hoặc 30000. Cặp cổng đã chọn hiện trong cả hai GUI.

Hoặc chạy riêng từng cửa sổ từ PowerShell:

```powershell
cd E:\App_robot_6dof
Start-Process .\dist\Robot6DOF.exe -ArgumentList '--local-test master'
Start-Process .\dist\Robot6DOF.exe -ArgumentList '--local-test slave'
```

Chạy bằng Python, dùng hai terminal nếu muốn:

```powershell
.\.venv\Scripts\python.exe main.py --local-test master
.\.venv\Scripts\python.exe main.py --local-test slave
```

| Cấu hình tự động | Master local | Slave local |
|---|---|---|
| Bind IP | 127.0.0.1 | 127.0.0.2 |
| Target IP | 127.0.0.2 | 127.0.0.1 |
| Port control / video | 15050 / 15051 mặc định | Cùng cặp port với Master |
| UART | MCU giả lập phát sáu góc hình sin | MCU giả lập nhận/kiểm tra DAT và EMG |
| Video | Nhận JPEG qua UDP thật | Phát ảnh test có hình chuyển động |

Không chỉ đổi Target IP thành 127.0.0.1 trên hai bản app thường: chúng vẫn bind `0.0.0.0` và sẽ tranh cổng. Cờ `--local-test` bind riêng hai IP loopback của Windows; không cần tạo adapter mạng hoặc COM ảo.

1. Hai cửa sổ tự khởi động UART giả lập và mạng. Slave tự phát ảnh test. Xem J1–J6 thay đổi trên cả hai cửa sổ, RTT/Hz và hình ảnh về Master.
2. Trên **Slave**, bấm **Cho phép chạy lại (Slave)**. Đèn chuyển xanh, bộ đếm **DAT gửi xuống MCU** tăng. Khung UART cuối hiển thị checksum đúng. Đây là MCU giả lập, không kết nối robot thật.
3. Trên **Master**, bấm **Ngắt UDP để test watchdog**. Toàn bộ gói control đi/đến Master bị ngắt, gồm cả EMG; Slave tự phát hiện không còn DAT sau khoảng 500 ms, đèn đỏ và bộ đếm **EMG gửi xuống MCU** tăng. Watchdog không dựa vào việc Master gửi sẵn EMG.
4. Bấm **Khôi phục UDP**. Góc được nhận lại, nhưng Slave vẫn dừng. Bấm **Cho phép chạy lại (Slave)** để tiếp tục tăng bộ đếm DAT.
5. Có thể thử nút **DỪNG KHẨN CẤP**. Nếu bấm ở Master, cần Reset E-stop (Master) trước rồi cho phép Slave chạy lại. Nếu bấm ở Slave, chỉ cần cho phép Slave chạy lại sau khi dữ liệu/mạng còn mới.
6. Để thử webcam laptop: ở Slave bấm Stop Camera, đổi `Ảnh test` thành camera `0`, rồi Start Camera. Chỉ cửa sổ Slave mở webcam; Master xem luồng video nhận qua UDP.

Hai bản test dùng cài đặt và log riêng (`local-master.log`, `local-slave.log`), không ghi đè IP Tailscale của mode thường. Mỗi lần mở test đặt lại IP loopback, port 15050 (hoặc cổng launcher đã chọn qua `--port`) và nguồn `Ảnh test`. Mode test chỉ cho chọn UART giả lập. Sau khi test, đóng cả hai cửa sổ; mở `.exe` bình thường để điều khiển qua MCU/Tailscale.

Nếu mở riêng và muốn chọn port khác, thêm `--port 16050` cho **cả hai** lệnh `--local-test`. Nếu lỗi `[WinError 10013]` hoặc `[WinError 10048]`, xem dòng cảnh báo và log: app chỉ rõ thao tác và IP/port lỗi. Đổi cùng Port trên hai cửa sổ rồi Start Network lại. Trường hợp Master đã nhấn E-stop, cần Reset E-stop (Master) rồi cho phép Slave chạy lại. Với video, chọn `Ảnh test` trước; camera index 8 không phải nguồn ảnh test.

Trên máy đã kiểm tra, UDP `0.0.0.0:5050` thuộc `svchost.exe` / `CDPSvc`. Không cần tắt dịch vụ Windows để dùng ứng dụng. Có thể kiểm tra bằng `Get-NetUDPEndpoint -LocalPort 5050` và `netsh interface ipv4 show excludedportrange protocol=udp`. [Microsoft giải thích WSAEACCES 10013 và socket bị giữ độc quyền](https://learn.microsoft.com/en-us/windows/win32/winsock/windows-sockets-error-codes-2).

Test này kiểm tra phần mềm UART/UDP/video/watchdog trên cùng máy. Nó không mô phỏng đầy đủ đường mạng Internet, độ trễ Tailscale, driver COM hoặc phần cứng robot.

## 3. UART — hợp đồng bắt buộc với firmware MCU

Khung ASCII, kết thúc bằng LF (`\n`), có thể nhận CRLF:

```text
$TYPE,J1,J2,J3,J4,J5,J6*CS\n
```

`CS` là XOR 8-bit của **các byte ASCII giữa `$` và `*`**, viết thành hai ký tự hex. Không XOR `$`, `*`, checksum hoặc ký tự xuống dòng.

Ví dụ đúng (chuỗi thực chứa LF, không chứa hai ký tự `\` và `n`):

```text
$DAT,0.00,45.50,-30.20,90.00,0.00,15.00*74\n
$HB,0,0,0,0,0,0*0A\n
$EMG,0,0,0,0,0,0*4F\n
```

**Checksum của ví dụ DAT trong yêu cầu là `74`, không phải `4A`.** App tính lại checksum; khung dùng `4A` sẽ bị bỏ.

| TYPE | MCU Master → laptop | Laptop Slave → MCU Slave |
|---|---|---|
| DAT | 6 góc float hữu hạn, đơn vị độ | 6 góc, làm tròn hai chữ số thập phân |
| HB | Báo sống; không thay thế DAT mới | Khi đang cho phép chạy, tối đa mỗi 200 ms |
| EMG | Yêu cầu E-stop, khóa Master | Dừng ngay, sáu trường `0` |

App Master gửi HB về MCU mỗi 200 ms. MCU Slave cũng có thể gửi HB/DAT làm telemetry; app không sử dụng chúng làm góc điều khiển. Nếu MCU Slave gửi EMG, app khóa điều khiển Slave.

Khung lỗi checksum, sai TYPE, thiếu trường, NaN/Inf, vượt ±360° hoặc quá 256 byte bị bỏ. Khung DAT hợp lệ nhưng ngoài Min/Max đã cấu hình kích hoạt E-stop. Master chỉ cập nhật độ tươi của nguồn khi nhận **DAT hợp lệ**; HB không giữ sống lệnh góc.

**Firmware phải triển khai:**

- Đọc đến LF, xác minh checksum, số trường và giới hạn khớp trước khi dùng DAT.
- EMG dừng chuyển động/hủy lệnh chờ theo phần cứng. Không dùng các số 0 trong EMG để đưa robot về góc 0.
- HB không xóa trạng thái dừng. Sau khi người vận hành cho phép chạy trong app, firmware có thể coi DAT mới sau EMG là yêu cầu chạy lại, hoặc yêu cầu thao tác reset phần cứng riêng nếu thiết kế firmware cần.
- MCU cần watchdog riêng: không nhận DAT hợp lệ trong tối đa 500 ms thì dừng. Watchdog laptop không thể gửi EMG nếu laptop mất điện, tiến trình bị kill hoặc cáp UART bị rút. E-stop vật lý và giới hạn tốc độ/gia tốc thuộc firmware/hệ thống robot.

App không có ACK cho DAT hoặc EMG. Đèn xanh cho biết đường truyền phần mềm còn hoạt động và app đang gửi lệnh; không xác nhận robot đã dừng/chuyển động trên phần cứng.

## 4. Giao thức control UDP

Gói nhị phân **70 byte**, big-endian (`struct` format `!4sBB16sQdQ6f`):

| Trường | Kiểu / số byte | Ý nghĩa |
|---|---|---|
| Magic | 4 byte | `R6CT` |
| Version | uint8 | 1 |
| Kind | uint8 | 1 DAT, 2 HB, 3 EMG, 4 PING, 5 PONG |
| Session | 16 byte | UUID mới cho mỗi lần Start Network |
| Sequence | uint64 | Tăng cho mọi gói gửi trong session |
| Timestamp | float64 | Unix time, giây |
| Nonce | uint64 | Challenge chống chấp nhận lệnh cũ |
| J1…J6 | 6 × float32 | Góc độ |

Master gửi DAT từ giá trị UART mới nhất **mỗi 20 ms**, không gửi bù thành burst khi OS bị trễ. Nếu UART không có DAT mới trong 500 ms hoặc Master đang E-stop, dừng DAT, gửi HB và EMG. Không phát góc 0 giả khi chưa có dữ liệu.

Hai phía gửi PING mỗi 100 ms, trả PONG ngay. GUI hiển thị **RTT** theo đồng hồ monotonic tại máy gửi; không hiển thị phép trừ timestamp giữa hai laptop thành độ trễ một chiều vì hai đồng hồ có thể lệch nhau.

Slave chỉ nhận DAT khi nonce khớp challenge nó đã phát trong **500 ms gần nhất**. Master echo challenge mới nhất của Slave trong DAT. Nhờ vậy, dữ liệu cũ trong đường truyền không được coi là lệnh mới mà không cần đồng bộ đồng hồ. Gói sai định dạng, sai IP/port, trùng hoặc đảo thứ tự bị bỏ. Thay đổi session đối tác giữ robot ở E-stop và cần cho phép chạy lại.

Watchdog tính từ **DAT hợp lệ cuối cùng** bằng `time.monotonic()`. NetworkThread kiểm tra watchdog; SerialThread cũng kiểm tra ngay trước khi gửi xuống MCU. Khi dừng, mailbox DAT bị vô hiệu hóa và UART gửi EMG lại mỗi 100 ms. Heartbeat/video không gia hạn watchdog.

Control không tự mã hóa/xác thực ở tầng ứng dụng. Sử dụng Tailscale với quyền tailnet/ACL chỉ cho hai thiết bị được tin cậy. Không đưa hai port UDP này trực tiếp ra Internet công cộng.

Tần số 50 Hz và mốc watchdog là mục tiêu lập lịch trên Windows, không phải bảo đảm thời gian thực cứng. **Không thể cam kết <10 ms qua Internet/VPN**. Tailscale dùng kết nối direct khi có thể; relay có thể tăng RTT. Kiểm tra `tailscale ping <IP>` / `tailscale status` để xem đường đi. Tham khảo [Tailscale connection types](https://tailscale.com/docs/reference/connection-types).

## 5. Video UDP

Camera Slave: OpenCV `VideoCapture`, backend DirectShow trên Windows. JPEG mặc định 65%, 640 px, 20 FPS; tùy chỉnh trước khi Start Camera. Slave có preview cục bộ, Master hiển thị video nhận.

Header mỗi chunk: `!4sB16sIHHII` (**37 byte**): magic `R6VF`, version, session của Slave, frame ID, chunk index, chunk count, tổng số byte JPEG, CRC32. Payload chunk tối đa **1100 byte**, tổng datagram tối đa **1137 byte**, JPEG tối đa 256.000 byte. Port video riêng biệt tránh ảnh chiếm socket control.

Receiver lắp tối đa ba frame, bỏ frame thiếu chunk sau 200 ms, xác minh CRC32, bỏ frame cũ khi đã giải mã frame mới. Mất gói có thể làm mất một frame; không retransmit và không tích hàng đợi video. GUI chỉ lấy ảnh mới nhất; nếu không có frame mới trong một giây thì hiển thị mất video. FPS GUI là số frame được hiển thị, có thể thấp hơn FPS capture.

Nếu video giật, giảm chiều rộng xuống 320, JPEG xuống 50 và FPS xuống 10. Camera index 0–9 là lựa chọn thiết bị OpenCV; thử 1 hoặc 2 nếu index 0 không mở được. Đóng app khác đang dùng webcam và kiểm tra quyền Camera cho desktop apps trong Windows Settings.

## 6. Kiến trúc và bảo trì

| Thành phần trong `main.py` | Trách nhiệm |
|---|---|
| `encode_uart`, `decode_uart`, `UartFramer` | Checksum, parser UART có bộ đệm giới hạn |
| `Packet`, `encode_control`, `decode_control` | Giao thức control nhị phân |
| `video_chunks`, `VideoAssembler` | Phân mảnh, lắp ảnh, TTL, CRC32 |
| `SharedState`, `FrameMailbox` | Lock và mailbox dữ liệu mới nhất |
| `PortScanner` | Quét COM trong QThread |
| `SimulatedUart` | Adapter MCU giả lập cho test local, dùng lại UART codec |
| `SerialThread` | Chủ sở hữu UART, đọc/ghi, watchdog tại đầu ra |
| `NetworkThread` | Chủ sở hữu socket control, 50 Hz, challenge, RTT |
| `CameraThread` | Chủ sở hữu camera và socket phát video |
| `VideoReceiveThread` | Nhận/lắp/giải mã ảnh trong QThread |
| `MainWindow` | GUI, timer 33 ms, cài đặt, vòng đời worker |

Workers không sửa widget. Signal chỉ gửi trạng thái, log và metrics; góc/ảnh được lấy từ mailbox để GUI không có hàng đợi lịch sử. Cấu hình giữ bằng QSettings theo người dùng Windows. Thoát app yêu cầu các worker dừng rồi chờ bất đồng bộ; không `QThread.terminate()`. Một driver camera lỗi có thể chặn `cap.read()`; GUI hiển thị đang chờ driver đóng và không phá hủy thread đang chạy.

Log xoay vòng tại `%LOCALAPPDATA%\Robot6DOF\controller.log` (1 MB × tối đa 4 file). Có log cho bản `.exe --noconsole`. Không ghi thông tin xác thực GitHub vào dự án.

## 7. Kiểm thử

```powershell
.\.venv\Scripts\python.exe -m unittest discover -s tests -v
.\.venv\Scripts\python.exe main.py --smoke-test
```

Suite kiểm tra UART/checksum/parser, dữ liệu không hữu hạn, control, gói đảo thứ tự/challenge cũ, video reorder/CRC/TTL, giới hạn khớp, manual rearm, hai socket UDP thật qua loopback và UART giả. Test hai GUI local dùng cổng mặc định thật để bắt lỗi cổng bị chiếm. Một test cố tình giữ cổng: GUI phải báo lỗi và smoke test phải trả exit code 1. Một test watchdog chạy SerialThread độc lập với GUI và không nhận EMG qua mạng.

`--smoke-test` ở mode thường kiểm tra GUI. Khi kết hợp `--local-test master/slave`, còn kiểm tra UART giả lập, UDP đã bind và worker video/ảnh test hoạt động; lỗi socket không được báo PASS chỉ vì cửa sổ mở được.

Các test chưa thay thế kiểm thử với **hai laptop Tailscale, webcam và hai MCU thật**. Chạy thử với cơ cấu chấp hành được vô hiệu hóa trước, đối chiếu DAT/EMG và giới hạn chuyển động trên firmware.

## 8. Build `.exe` độc lập trên Windows

Lệnh chính xác, chạy trong `.venv` đã cài `requirements.txt`:

```powershell
.\.venv\Scripts\python.exe -m PyInstaller --noconfirm --clean --onefile --noconsole --noupx --name Robot6DOF --collect-all cv2 --hidden-import serial.tools.list_ports_windows --hidden-import serial.urlhandler.protocol_loop main.py
```

Hoặc dùng script có chạy test và kiểm tra `.exe` trước khi trả kết quả:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

Kết quả: **`E:\App_robot_6dof\dist\Robot6DOF.exe`**. Chỉ cần copy file này sang laptop Windows x64 khác; máy đích không cần Python, nhưng vẫn cần Tailscale, driver COM của MCU và driver webcam. Không copy `.venv`, `build/` hoặc file `.spec` để chạy ứng dụng.

PyInstaller có hook cho PyQt5/PyQtWebEngine, numpy và OpenCV; hook WebEngine thu thập QtWebEngineProcess/resources/locales. `--collect-all cv2` thu thập DLL/config phụ của OpenCV; hidden import đưa backend COM Windows và serial loopback smoke vào EXE. Không cài thêm Qt binding khác trong môi trường build; dùng môi trường sạch. Không cần custom hook cho bộ phiên bản hiện tại. EXE mới lớn hơn bản cũ vì có Chromium/WebEngine và mô hình HTML. [Tài liệu PyInstaller về các cờ build và collection](https://pyinstaller.org/en/stable/usage.html).

Nếu cần chẩn đoán bản đóng gói, build tạm bản có console:

```powershell
.\.venv\Scripts\python.exe -m PyInstaller --noconfirm --clean --onefile --console --noupx --name Robot6DOF-debug --collect-all cv2 --hidden-import serial.tools.list_ports_windows --hidden-import serial.urlhandler.protocol_loop main.py
```

## Slave CAN với S-curve

**Scale kẹp28/11/2026:** app laptop UART có ô **Biên độ encoder kẹp** và nút **Áp dụng scale**, phạm vi×0,1…×10. Dùng ở chế độ **Theo7 encoder**. Ví dụ×3 biến góc bóp master10° thành lệnh kẹp khoảng30° trước giới hạn. App hiển thị hệ số ESP32 đã xác nhận. Nạp [master UART mới](firmware/can101/code_master_uart_101/README.md) rồi chạy `dist/Robot6DOF.exe` mới. Hệ số trở về×1 sau reset master và cần áp dụng lại. Firmware cũ vẫn xem được dữ liệu, cần nâng cấp để bật tính năng scale.

**28/11/2026:** Uno sửa thời điểm chụp telemetry hai servo vai để tránh khung `Sai 8 góc slave/J2` do cập nhật PWM từng kênh. Master UART giữ lại log nguyên nhân đổi session khi TX đang nghẽn và gửi sau. Nạp lại Uno/master để có thay đổi, xem hướng dẫn firmware bên dưới.

**27/11/2026:** sửa nguy cơ mất CAN lúc chuyển HOME sang bám encoder bằng cách phục hồi I²C400 kHz sau `pwm.begin()` và đọc CAN giữa từng lần ghi PWM. Uno bổ sung log nguyên nhân khóa đầu tiên, master UART có log mãreason khi session đổi. Nạp lại Uno để có bản sửa và master để có chẩn đoán chi tiết trong app.

Firmware Uno `firmware/can101/code_slave_101` dùng nội suy S-curve bậc5 từ27/11/2026. Chỉnh `SPEED_SCALE` trong `slave_config.h` rồi nạp lại Uno, mặc định `1.5f`. Tay tăng tốc và hãm theo đường cong, kẹp chạy sau tay. Một đoạn đang chạy hoàn thành trước khi lấy đích mới nhất, vì vậy bám encoder liên tục có thêm độ trễ theo chiều dài đoạn. STOP và watchdog500 ms vẫn được xử lý trong lúc nội suy. Xem công thức thời gian, cách nhận đích và kết quả kiểm thử trong [hướng dẫn slave](firmware/can101/code_slave_101/README.md).

## 9. GitHub

Repo: **private** [hieu08012005/robot-6dof-controller](https://github.com/hieu08012005/robot-6dof-controller). Mã nguồn, requirements, tài liệu, script build và test được commit; `.venv`, `dist`, `build`, file log và thông tin xác thực được ignore. File `.exe` được tạo tại máy này, không commit binary lớn vào Git.

Sau mỗi thay đổi hoàn chỉnh:

```powershell
git add main.py requirements.txt README.md build.ps1 tests
git commit -m "Describe the completed change"
git push origin main
```
