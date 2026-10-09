# Robot 6-DOF — ứng dụng Desktop Master / Slave

Ứng dụng Windows dùng **PyQt5**, UART **115200 / 8N1**, điều khiển **UDP 50 Hz** và video **JPEG qua UDP**. Cả hai laptop chạy cùng một `Robot6DOF.exe`, chọn chế độ Master hoặc Slave. Kết nối hai máy bằng IPv4 Tailscale; cũng hỗ trợ IPv4 LAN.

Mã ứng dụng nằm trong **một file `main.py`**, chia thành các phần có trách nhiệm rõ ràng. Thư mục `tests/` chỉ chứa kiểm thử, không cần đưa lên máy chạy `.exe`.

**Tài liệu bàn giao:** xem [HANDOVER.md](HANDOVER.md) để nắm trạng thái dự án, bản đồ mã nguồn, hợp đồng firmware, thao tác test/vận hành, lỗi đã xử lý, bản EXE, kế hoạch nghiệm thu phần cứng và quy trình tiếp tục bảo trì. Kết quả kiểm chứng đã ghi nhận nằm trong [VALIDATION.md](VALIDATION.md).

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
.\.venv\Scripts\python.exe -m PyInstaller --noconfirm --clean --onefile --noconsole --noupx --name Robot6DOF --collect-all cv2 --hidden-import serial.tools.list_ports_windows main.py
```

Hoặc dùng script có chạy test và kiểm tra `.exe` trước khi trả kết quả:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

Kết quả: **`E:\App_robot_6dof\dist\Robot6DOF.exe`**. Chỉ cần copy file này sang laptop Windows x64 khác; máy đích không cần Python, nhưng vẫn cần Tailscale, driver COM của MCU và driver webcam. Không copy `.venv`, `build/` hoặc file `.spec` để chạy ứng dụng.

PyInstaller có hook sẵn cho PyQt5, numpy và OpenCV. `--collect-all cv2` giúp thu thập các DLL/config phụ của OpenCV; `--hidden-import serial.tools.list_ports_windows` đảm bảo backend quét COM được đưa vào. Không cài thêm Qt binding khác trong môi trường build; dùng môi trường sạch. Không cần custom hook cho phiên bản thư viện đã khóa trong dự án. [Tài liệu PyInstaller về các cờ build và collection](https://pyinstaller.org/en/stable/usage.html).

Nếu cần chẩn đoán bản đóng gói, build tạm bản có console:

```powershell
.\.venv\Scripts\python.exe -m PyInstaller --noconfirm --clean --onefile --console --noupx --name Robot6DOF-debug --collect-all cv2 --hidden-import serial.tools.list_ports_windows main.py
```

## 9. GitHub

Repo: **private** [hieu08012005/robot-6dof-controller](https://github.com/hieu08012005/robot-6dof-controller). Mã nguồn, requirements, tài liệu, script build và test được commit; `.venv`, `dist`, `build`, file log và thông tin xác thực được ignore. File `.exe` được tạo tại máy này, không commit binary lớn vào Git.

Sau mỗi thay đổi hoàn chỉnh:

```powershell
git add main.py requirements.txt README.md build.ps1 tests
git commit -m "Describe the completed change"
git push origin main
```
