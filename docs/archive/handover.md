# Tài liệu bàn giao các phiên bản trước

Các ví dụ đường dẫn, phiên bản và kết quả bên dưới ghi lại cấu hình của từng mốc. Dùng [README hiện tại](../../README.md) để cài đặt bản đang bảo trì.

**Ghi/phát quỹ đạo 28/11/2026:** app mặc định có tab Quỹ đạo, lưu chương trình trên PC, mặc định ghi master khi slave giữ yên, tùy chọn slave chạy theo sau HOME. Phát lại cần master UART và Uno mới có TRACK; HOME → điểm đầu → phát theo thời gian → STOP. Xem [HUONG_DAN_QUY_DAO.md](../trajectories.md). Mã vẫn trong `main.py`, thư viện file chạy QThread; mẫu riêng UART 50 Hz, status khi ghi 5 Hz và log chỉ theo sự kiện. Bộ kiểm thử mới `tests/test_trajectories.py`, smoke GUI source/frozen bao gồm ghi/lưu/phát/xóa. Repo origin hiện tại theo yêu cầu người dùng: [APp-code-robot-6-dof](https://github.com/hieu08012005/APp-code-robot-6-dof), repo cũ lưu ở remote previous-origin. Các số liệu và thông tin bàn giao bên dưới là lịch sử.

**Sửa độ trễ bám encoder 26/11:** master UART dùng step 20 ms khi theo encoder và pose CAN 50 ms; Uno giảm sàn từ 40 xuống 20 ms. HOME/test vẫn 40 ms. Telemetry master thêm TX buffer và bỏ snapshot khi thiếu chỗ. Nạp lại cả hai firmware; app EXE không đổi. Test latency mô phỏng và compile ghi đầu VALIDATION.

**Hiện tại 26/11/2026:** màn hình mặc định đã đổi sang UART/CAN một laptop, camera USB cục bộ, mô hình slave từ STEP và START thủ công. Đọc [HUONG_DAN_APP_UART_CAN.md](../operation.md) và [firmware UART101](../../firmware/master_esp32/README.md) trước; các phần bên dưới là lịch sử hệ hai laptop/MOVE. Không dùng firmware Wi-Fi/test tự khởi động cũ cho app mặc định mới. `main.py` bổ sung các phần CAN protocol/shared state, QThreads, GUI và slave viewer; asset STEP nén ở cuối file. Giữ `--network-control`, `--uart-move` và các hợp đồng cũ. Trục 3D/kẹp cần hiệu chuẩn với robot; telemetry hiện là góc lệnh PWM, không phải cảm biến slave.

**Cập nhật 27/10/2026:** đã bổ sung màn hình **3D + UART MOVE**, dùng HTML V4.1 người dùng cung cấp, thêm kẹp J7, bảy góc điều khiển và lệnh tám servo J0–J7 với J2=J1. Xem **mục 19** để tiếp nhận phần mới; các mốc 08–09/10 bên dưới là lịch sử bàn giao Master/Slave. Kết quả build/kiểm thử mới nhất xem đầu [VALIDATION.md](../validation.md).

- **Ngày lập tài liệu:** 09/10/2026.
- **Chủ dự án:** `hieu08012005`.
- **Thư mục làm việc:** `E:\App_robot_6dof`.
- **GitHub:** [hieu08012005/robot-6dof-controller](https://github.com/hieu08012005/robot-6dof-controller), repo **private**, nhánh `main`.
- **Mốc mã nguồn ứng dụng khi bàn giao:** `95288f8b96aa0d7b3b9a38c15da13e960cc02c34`.
- **Lần kiểm chứng phần mềm và build EXE được ghi nhận:** 08/10/2026, xem [VALIDATION.md](../validation.md).

Tài liệu này phục vụ người tiếp nhận vận hành, tích hợp MCU và bảo trì mã nguồn. Lần cập nhật ngày 09/10 chỉ bổ sung tài liệu bàn giao; không thay đổi ứng dụng và không phải một lần nghiệm thu mới với phần cứng. Các kết quả đã đo, phần đã triển khai và phần chưa kiểm chứng được ghi riêng bên dưới.

## 1. Trạng thái bàn giao và phạm vi đã hoàn thành

Ứng dụng Desktop dùng **PyQt5**, chạy cùng một mã nguồn hoặc cùng một EXE cho hai vai trò:

- **Master:** đọc sáu góc từ MCU qua UART, kiểm tra checksum, hiển thị góc, truyền giá trị mới nhất qua UDP 50 Hz và nhận video từ Slave.
- **Slave:** nhận góc qua UDP, kiểm tra độ tươi/giới hạn, chỉ gửi DAT xuống MCU khi đã được người vận hành cho phép chạy; mở webcam và truyền JPEG về Master.
- **An toàn phần mềm:** watchdog DAT 500 ms, E-stop, chốt dừng, manual rearm tại Slave, không phát lại hàng đợi lệnh chuyển động cũ.
- **Kiểm tra trên một laptop:** hai cửa sổ có UART giả lập, ảnh test, UDP thật và nút ngắt đường control để thử watchdog mà không cần MCU/Tailscale.
- **Đóng gói:** có script build EXE một file, không hiện console, cùng kiểm thử bản đã đóng gói.
- **Bảo trì:** mã ứng dụng trong một `main.py`, có kiểm thử, tài liệu tiếng Việt, requirements khóa phiên bản và repo private đã có lịch sử commit.

| Hạng mục | Trạng thái tại thời điểm bàn giao |
|---|---|
| UART codec, parser, checksum, sáu góc hữu hạn | Đã triển khai và kiểm thử bằng dữ liệu/adapter giả |
| UDP control, sequence/session/challenge, RTT | Đã triển khai; kiểm thử socket loopback thật |
| JPEG chia chunk, CRC32, timeout lắp frame | Đã triển khai; kiểm thử JPEG và UDP video thật bằng ảnh test |
| Hai GUI Master/Slave cùng laptop | Đã kiểm chứng, gồm watchdog và manual rearm |
| Lỗi UDP 5050 trên máy người dùng | Đã xác định CDPSvc giữ cổng; đã sửa mặc định và launcher |
| Build `Robot6DOF.exe` và frozen smoke tests | Đã đạt trên máy Windows build hiện tại |
| Firmware MCU Master/Slave | **Chưa có trong repo**; cần phát triển/tích hợp theo hợp đồng UART |
| MCU, webcam thật và robot vật lý | **Chưa kiểm chứng** |
| Hai laptop ở hai nơi qua Tailscale | **Chưa kiểm chứng thực địa** |
| EXE trên một máy Windows sạch khác | **Chưa kiểm chứng** |
| Installer, ký số, tự cập nhật, CI/CD, GitHub Release | Chưa triển khai; EXE hiện nằm tại máy build |

## 2. Danh mục file và nơi lưu sản phẩm

```text
E:\App_robot_6dof\
├── main.py                   Toàn bộ ứng dụng và CLI
├── requirements.txt          Dependency khóa phiên bản
├── README.md                 Hướng dẫn sử dụng, giao thức, build
├── HANDOVER.md               Tài liệu bàn giao này
├── VALIDATION.md             Bằng chứng/kết quả kiểm chứng đã ghi nhận
├── AGENTS.md                 Quy tắc bảo trì dự án
├── build.ps1                 Test → build → frozen smoke tests → hash
├── test_local.cmd            Mở hai mode local bằng cách bấm đúp
├── test_local.ps1            Kiểm tra/chọn port và mở Master + Slave
├── tests\
│   ├── test_controller.py    11 bài kiểm thử protocol/state/worker
│   └── test_local_gui.py     2 bài kiểm thử GUI tích hợp/UDP bind
├── .gitignore                Loại môi trường, binary, log, thông tin bí mật
└── .gitattributes            Quy tắc file trong Git

Các thư mục có tại máy phát triển nhưng không đưa vào Git:
├── .venv\                    Python và thư viện đã cài
├── dist\Robot6DOF.exe         File chạy độc lập đã build
├── build\                    File trung gian PyInstaller
├── .tmp\                     File kiểm tra tạm tại máy phát triển
└── .tools\                   Công cụ cục bộ, không phải sản phẩm phân phối
```

Người nhận source cần quyền truy cập repo private. Clone repo không tự mang theo `.venv` hoặc EXE; phải tạo môi trường/build lại. Người chỉ vận hành EXE không cần thư mục `tests`, mã nguồn hay Python. Không đưa token, `.env`, khóa, log, `.venv`, `dist`, `build` hoặc `*.spec` vào commit.

## 3. Môi trường phát triển đã kiểm chứng

| Thành phần | Phiên bản |
|---|---|
| Hệ điều hành kiểm chứng | Windows x64, build 26200 |
| Python thực tế dùng để test/build | **3.10.6 x64** |
| PyQt5 | 5.15.11 |
| Qt runtime đi kèm tại máy build | 5.15.2 |
| opencv-python | 4.13.0.92; `cv2` báo 4.13.0 |
| pyserial | 3.5 |
| numpy | 2.2.6 |
| PyInstaller | 6.20.0 |
| pyinstaller-hooks-contrib tại lần build | 2026.8 |

`requirements.txt` khóa năm dependency trực tiếp trên, bao gồm PyInstaller. Phiên bản `hooks-contrib` là thông tin môi trường đã dùng, chưa được khóa riêng trong requirements; khi cần tái dựng cùng môi trường, đối chiếu cả dependency gián tiếp. Kích thước/hash EXE có thể thay đổi khi build lại dù source giống nhau.

Đường dẫn Python đã dùng tại máy hiện tại:

```text
C:\Users\ADMIN\AppData\Local\Programs\Python\Python310\python.exe
```

Một Python 3.14.4 có sẵn tại máy từng không tạo được môi trường venv/ensurepip; dự án đã chuyển sang Python 3.10.6 hoạt động. Chưa kiểm chứng các Python khác trong bàn giao này. Khi tiếp nhận, dùng đúng Python x64 đã biết hoạt động trước khi đổi phiên bản.

### Tạo môi trường từ đầu

```powershell
cd E:\App_robot_6dof
py -3.10 -m venv .venv
.\.venv\Scripts\python.exe -m pip install --upgrade pip
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe -m pip check
.\.venv\Scripts\python.exe main.py
```

Nếu `py -3.10` không được đăng ký, dùng đường dẫn đầy đủ đến Python 3.10 x64. Không cần Activate venv khi gọi trực tiếp `.venv\Scripts\python.exe`. Không cài PySide6 hoặc Qt binding khác vào môi trường build này.

## 4. Bản đồ mã nguồn và nguyên tắc đa luồng

Thứ tự các phần trong `main.py`: **wire protocols → shared state/mailboxes → I/O workers → GUI → entry point**. Khi sửa, tìm theo tên class/function thay vì phụ thuộc số dòng, vì số dòng thay đổi theo các commit.

| Thành phần | Trách nhiệm và nơi cần sửa khi mở rộng |
|---|---|
| Hằng số đầu file | Baudrate, default port, control Hz, watchdog, giới hạn khung |
| `validate_angles`, `xor_checksum`, `encode_uart`, `decode_uart` | Kiểm tra góc và codec UART thuần, không I/O |
| `UartFramer` | Gom byte UART chia đoạn, giới hạn bộ đệm, đồng bộ lại tại `$` |
| `Packet`, `CONTROL`, `encode_control`, `decode_control` | Hợp đồng control UDP và parse nhị phân |
| `video_chunks`, `VideoAssembler` | Chunk JPEG, session, TTL, CRC, bỏ frame cũ |
| `SharedState` | Nguồn góc mới nhất, độ tươi, revision, giới hạn, arm/E-stop dưới `RLock` |
| `FrameMailbox` | Một ảnh mới nhất dưới lock; GUI lấy rồi giải phóng ô chứa |
| `IoThread` | QThread cơ sở, cờ dừng `threading.Event`, signal thông báo |
| `PortScanner` | Quét `serial.tools.list_ports` trong QThread |
| `SimulatedUart` | Adapter local; tạo/đọc khung đúng codec, đếm DAT/EMG, không mở COM thật |
| `SerialThread` | Chủ sở hữu UART; đọc/ghi và watchdog tại đầu ra Slave |
| `NetworkThread` | Chủ sở hữu socket control; cadence 50 Hz, challenge, sequence, RTT |
| `CameraThread` | Chủ sở hữu camera/socket gửi video; capture, JPEG, ảnh preview |
| `VideoReceiveThread` | Socket nhận video; lắp JPEG, decode và tạo QImage trong worker |
| `MainWindow` | Widget, cấu hình, timer refresh 33 ms, start/stop worker, shutdown bất đồng bộ |
| `configure_logging`, `main` | Log, CLI, QApplication, exception hook, smoke test |

Luồng dữ liệu chính:

```text
MCU Master
  → SerialThread Master: UART parse/checksum
  → SharedState Master: góc mới nhất + thời điểm DAT hợp lệ
  → NetworkThread Master: DAT UDP mỗi 20 ms
  → NetworkThread Slave: kiểm tra nguồn/session/sequence/challenge/giới hạn
  → SharedState Slave: góc mới nhất + permission chạy
  → SerialThread Slave: kiểm tra watchdog/permission ngay trước DAT
  → MCU Slave

Webcam Slave → CameraThread: capture/JPEG/chunks
  → UDP Port+1 → VideoReceiveThread Master: assemble/CRC/decode
  → FrameMailbox → GUI lấy ảnh mới nhất
```

**Quy tắc bắt buộc khi bảo trì:**

1. Mọi serial, socket, COM discovery, capture và xử lý JPEG chạy trong QThread dành riêng. GUI không gọi trực tiếp các I/O đó.
2. QThread object được tạo tại GUI, nhưng I/O nằm trong `run()`. Thêm một slot vào QThread object không tự bảo đảm slot đó chạy trong worker.
3. Worker không sửa widget. GUI đọc snapshot/mailbox; signal phục vụ trạng thái/log/metrics/vòng đời.
4. Không thay mailbox bằng hàng đợi không giới hạn. Khi DAT đến nhanh hơn UART, chỉ dùng giá trị mới nhất; không phát lại lịch sử chuyển động.
5. Giữ lock quanh thay đổi trạng thái an toàn; kiểm tra lại quyền chạy ngay trước khi ghi DAT.
6. Không chờ `wait()` dài trong GUI, không `QThread.terminate()`. Yêu cầu dừng qua Event rồi kiểm tra worker bằng QTimer.

Khi đóng app, GUI chốt dừng, yêu cầu các worker dừng và kiểm tra hoàn tất mỗi 50 ms. Nếu driver chưa trả về sau ba giây, hiện thông báo đang chờ. Driver camera lỗi có thể chặn `cap.read()` lâu; cửa sổ vẫn xử lý timer nhưng quá trình thoát có thể phải chờ driver. Chưa có cơ chế cô lập camera bằng process để xử lý tình huống driver treo cứng.

## 5. Hợp đồng UART với firmware MCU

### Thông số cố định và khung truyền

- **115200 baud / 8 data bits / no parity / 1 stop bit**, không có ô đổi baudrate.
- ASCII, sáu góc **đơn vị độ** theo thứ tự J1…J6.
- Khung kết thúc LF; parser chấp nhận CRLF.
- DAT gửi từ laptop Slave làm tròn hai chữ số thập phân; MCU Master có thể gửi số float hợp lệ với độ chính xác khác.

```text
$TYPE,J1,J2,J3,J4,J5,J6*CS\n

$DAT,0.00,45.50,-30.20,90.00,0.00,15.00*74\n
$HB,0,0,0,0,0,0*0A\n
$EMG,0,0,0,0,0,0*4F\n
```

Trong code block, `\n` diễn tả một byte LF `0x0A` thực trên đường truyền. Không gửi hai ký tự dấu gạch chéo và chữ `n`.

Checksum là XOR 8-bit của **tất cả byte ASCII giữa `$` và `*`**, bao gồm dấu phẩy và TYPE; không gồm `$`, `*`, hai ký tự checksum hoặc CR/LF. CS viết đúng hai ký tự hex. **Ví dụ DAT ban đầu trong yêu cầu dùng `4A` là sai; checksum đúng là `74`.** Khi đổi cách viết số, ví dụ `0` thành `0.00`, phải tính lại checksum từ chuỗi mới.

### Ý nghĩa TYPE và quy tắc nhận/gửi

| TYPE | Hành vi tại app/MCU |
|---|---|
| `DAT` từ MCU Master | App nhận sáu góc hợp lệ, áp Min/Max, cập nhật độ tươi của nguồn điều khiển |
| `DAT` xuống MCU Slave | Chỉ gửi khi Slave đã arm, UART/mạng hoạt động, DAT mới dưới 500 ms và chưa E-stop |
| `HB` | Báo sống; không cấp phép chuyển động, không gia hạn watchdog DAT, không xóa E-stop |
| `EMG` | Yêu cầu dừng chuyển động/hủy lệnh chờ; sáu số 0 không phải lệnh về góc 0 |

Master gửi UART HB mỗi khoảng 200 ms. Slave đang được cho phép chạy gửi UART HB mỗi khoảng 200 ms; khi bị khóa dừng, gửi EMG lặp mỗi khoảng 100 ms. MCU Slave có thể gửi DAT/HB về laptop nhưng chúng không được dùng làm góc điều khiển; EMG từ MCU ở cả hai mode đều chốt dừng tương ứng.

Parser bỏ khung sai checksum, sai TYPE/số trường, không ASCII, thiếu LF, quá 256 byte, NaN/Inf hoặc góc ngoài ±360°. `UartFramer` xử lý byte chia đoạn/nhiễu, đồng bộ tại `$` mới và không tăng bộ đệm vô hạn. Giới hạn ±360° là kiểm tra protocol; giới hạn vận hành từng khớp là Min/Max cấu hình, mặc định ±180°. DAT qua kiểm tra protocol nhưng vượt Min/Max kích hoạt dừng.

### Phần firmware người tiếp nhận phải triển khai/thống nhất

1. MCU Master đo và gửi sáu góc đúng thứ tự/chiều dấu/mốc zero; khuyến nghị DAT ít nhất 50 Hz. Không dùng HB thay DAT khi không còn phép đo mới.
2. MCU Slave xác minh checksum, đủ sáu trường hữu hạn và giới hạn vật lý trước khi dùng DAT.
3. EMG phải dừng theo thiết kế cơ khí/driver, hủy lệnh chờ. Không chạy servo về zero từ các số 0 của EMG.
4. MCU cần watchdog riêng trên **DAT hợp lệ** tối đa 500 ms; laptop không gửi được EMG khi mất điện, cáp bị rút hoặc process bị kill.
5. Thống nhất cơ chế chạy lại sau EMG: app không có TYPE `ARM`. Sau manual rearm, app gửi DAT mới; firmware có thể chấp nhận DAT để chạy lại hoặc yêu cầu reset phần cứng riêng. Hành vi này phải được thiết kế và thử với MCU thực tế.
6. Xử lý E-stop vật lý, giới hạn hành trình, tốc độ/gia tốc và đồng bộ tư thế tại firmware/hệ thống robot. App chưa có nội suy quỹ đạo hoặc giới hạn tốc độ.

**Chưa có ACK cho DAT/EMG, phản hồi encoder Slave hoặc xác nhận cơ cấu chấp hành đã dừng.** Nhãn góc Slave là góc nhận/lệnh phần mềm; đèn xanh không chứng minh góc thực tế hay tình trạng motor. Nếu cần ACK/telemetry, bổ sung hợp đồng và test, không gán nhầm DAT telemetry hiện có thành xác nhận chuyển động.

## 6. Giao thức control UDP

### Endpoint và tần số

Mode thường bind IPv4 `0.0.0.0`; Target IP là **IPv4 của máy đối tác**, thường dùng IP Tailscale. Hai bên cấu hình cùng control port, mặc định **15050**; video dùng **15051 = Port+1**. Port CLI/GUI hợp lệ 1024…65534. App chưa hỗ trợ IPv6, hostname MagicDNS hoặc tự tìm đối tác.

Master dùng góc UART mới nhất gửi DAT mỗi 20 ms, mục tiêu 50 Hz. Nếu chưa có DAT nguồn, nguồn quá 500 ms, đang E-stop hoặc challenge đối tác đã cũ thì không gửi DAT; gửi HB và EMG định kỳ. Không tạo góc 0 giả làm nguồn hợp lệ lúc khởi động, không gửi bù burst các lệnh cũ sau khi OS lập lịch chậm. Slave gửi HB mạng theo cadence control; HB mạng và HB UART có lịch riêng.

### Cấu trúc nhị phân

`struct.Struct("!4sBB16sQdQ6f")`: **70 byte**, network byte order/big-endian, không padding. Offset tính từ byte 0.

| Offset | Trường | Kiểu / byte | Giá trị/ý nghĩa |
|---|---|---|---|
| 0 | Magic | 4s / 4 | `R6CT` |
| 4 | Version | uint8 / 1 | `1` |
| 5 | Kind | uint8 / 1 | `1=DAT`, `2=HB`, `3=EMG`, `4=PING`, `5=PONG` |
| 6 | Session | 16s / 16 | UUID mới mỗi lần Start Network |
| 22 | Sequence | uint64 / 8 | Tăng cho tất cả gói gửi trong session |
| 30 | Timestamp | float64 / 8 | Unix time, đơn vị giây; hữu hạn và >0 |
| 38 | Nonce | uint64 / 8 | Challenge/echo challenge |
| 46 | J1…J6 | 6 × float32 / 24 | Góc độ; sáu góc hữu hạn trong ±360° |

Gói cần đúng 70 byte, magic/version/kind hợp lệ và đến từ **đúng cả IP lẫn source port** đã cấu hình. Cùng IP nhưng source port khác vẫn bị bỏ. Sequence trùng/cũ bị bỏ. Đối tác đổi session sau lần đã kết nối khiến app giữ dừng: Master có thể cần Reset E-stop, Slave cần manual rearm.

### Challenge, độ tươi và RTT

Hai bên gửi PING mỗi khoảng 100 ms, nhận PING thì trả PONG ngay. Slave lưu nonce mình đã phát và thời điểm phát theo `time.monotonic()`. Master echo nonce gần nhất của Slave trong DAT. Slave chỉ dùng DAT nếu nonce thuộc challenge nó còn giữ và tuổi challenge dưới 500 ms. Cơ chế này giới hạn chấp nhận lệnh cũ trong đường truyền mà không cần đồng bộ giờ hai laptop.

Watchdog nguồn DAT và tuổi challenge là hai kiểm tra riêng. HB, PING/PONG hoặc video còn đến không được dùng để giữ DAT sống. Nonce/sequence là cơ chế kiểm soát độ tươi, không phải xác thực mật mã ở tầng ứng dụng.

GUI hiển thị **RTT** từ vòng PING/PONG theo đồng hồ máy gửi, không phải độ trễ một chiều và không phải thời gian motor đáp ứng. Timestamp Unix trong gói là metadata; không trừ đồng hồ hai laptop để suy ra latency. DAT Hz Master là số DAT thực gửi trong cửa sổ gần một giây; Slave là số DAT được chấp nhận. “Bỏ gói” là số gói bị loại do nguồn/format/sequence/challenge, không phải thống kê đầy đủ mọi mất gói mạng.

Windows dùng `timeBeginPeriod(1)` trong NetworkThread và hoàn trả `timeEndPeriod(1)` khi thoát. Đây là hỗ trợ lập lịch 20 ms, không phải hệ thời gian thực cứng. Số đo khoảng 49,9 Hz hoặc RTT loopback không bảo đảm <10 ms qua Internet. Tailscale direct/relay và chất lượng đường truyền ảnh hưởng kết quả; xem [Tailscale connection types](https://tailscale.com/docs/reference/connection-types).

App không tự mã hóa hay xác thực control. Dùng tailnet và ACL/grants giới hạn hai thiết bị được tin cậy; không mở các port này trực tiếp ra Internet công cộng. Không cần port forwarding router khi vận hành qua Tailscale.

## 7. Giao thức video và độ trễ

Camera ở **Slave**, mặc định index 0, OpenCV backend DirectShow trên Windows. Mặc định JPEG **65%**, **20 FPS**, chiều rộng **640 px**. GUI cho chọn camera index 0…9, JPEG 30…90%, FPS 5…30 và chiều rộng 320/640/960. Driver có thể không tuân thủ FPS/kích thước/buffer được yêu cầu; app resize khi frame thực lớn hơn chiều rộng chọn.

Ảnh được JPEG encode rồi chia UDP chunk trên port riêng. Header `!4sB16sIHHII`: **37 byte**, big-endian.

| Offset | Trường | Kiểu / byte | Ý nghĩa |
|---|---|---|---|
| 0 | Magic | 4s / 4 | `R6VF` |
| 4 | Version | uint8 / 1 | `1` |
| 5 | Session | 16s / 16 | UUID phiên control của Slave |
| 21 | Frame ID | uint32 / 4 | Số thứ tự frame |
| 25 | Chunk index | uint16 / 2 | Bắt đầu từ 0 |
| 27 | Chunk count | uint16 / 2 | Tổng số chunk của JPEG |
| 29 | Frame size | uint32 / 4 | Tổng byte JPEG |
| 33 | CRC32 | uint32 / 4 | CRC32 toàn JPEG |

- Payload chunk tối đa **1100 byte**; datagram tối đa **1137 byte**.
- JPEG tối đa **256.000 byte**, tương ứng tối đa 233 chunk.
- Receiver chỉ giữ tối đa ba frame đang lắp; TTL mỗi frame **200 ms**.
- Kiểm tra nguồn IP/port, session, metadata/độ dài chunk và CRC32 trước decode.
- Khi nhận frame mới hoàn chỉnh, bỏ frame cũ; không retransmit hoặc xếp hàng ảnh để phát lại.
- GUI lấy một QImage mới nhất, đếm FPS thực hiển thị. Ảnh cũ quá một giây hiện “Mất video / camera đã dừng”.
- Frame ID tiếp tục tăng khi Stop/Start camera trong cùng session; tránh receiver bỏ ảnh restart vì ID quay về đầu.

Video nhận/gửi phụ thuộc kết nối control với đối tác còn mới. Master chỉ bắt đầu VideoReceiveThread sau khi bind control thành công. Mất video riêng không có nghĩa DAT đã mất; cơ chế dừng phụ thuộc control DAT. Nếu cần “mất hình phải dừng robot”, đó là yêu cầu bổ sung chưa triển khai.

Local test dùng camera ID nội bộ **-1**, nhãn **Ảnh test**, có hình chuyển động và thời gian. Camera index 8 là một webcam index, không phải nguồn ảnh test. Ảnh test xác minh codec/UDP/GUI; không kiểm chứng driver hay chất lượng webcam thật.

## 8. Watchdog, trạng thái dừng và thao tác chạy lại

Slave khởi động ở trạng thái **chưa arm**. Nó có thể nhận/hiển thị DAT và video trong lúc vẫn gửi EMG xuống UART. Đây là hành vi thiết kế, không phải lỗi kết nối. Bộ đếm EMG local tăng trước khi bấm cho phép chạy là bình thường.

Điều kiện `SharedState.arm()` thành công: UART online, mạng đang chạy, DAT hợp lệ cuối và tín hiệu đối tác đều mới dưới 500 ms. Bấm cho phép sẽ xóa cờ E-stop tại app; `armed=True` chỉ dành cho Slave. Master dùng cùng kiểm tra để Reset E-stop, không có chế độ phát chuyển động trực tiếp từ slider.

| Sự kiện | Hành vi | Cách phục hồi |
|---|---|---|
| Slave chưa được cho phép chạy | Nhận góc nhưng không gửi DAT; UART EMG lặp | Có UART/mạng/DAT mới → bấm Cho phép chạy lại |
| Slave không nhận DAT hợp lệ ≥500 ms | NetworkThread/SerialThread chốt dừng, UART EMG lặp | Phục hồi DAT → bấm Cho phép chạy lại; không tự chạy |
| Master mất DAT UART nguồn | Dừng DAT mạng, gửi HB/EMG | Phục hồi nguồn; kiểm tra khóa Master nếu có, rồi manual rearm Slave |
| Nhấn E-stop ở Master | Master chốt E-stop, không phát DAT, gửi EMG mạng | Reset E-stop Master khi nguồn/peer mới → cho phép Slave |
| Nhấn E-stop ở Slave | Slave ngừng DAT xuống MCU, gửi EMG UART | Cho phép Slave khi kết nối/dữ liệu đã phục hồi |
| MCU phát EMG | Khóa app phía nhận | Xử lý nguyên nhân MCU trước; reset/rearm phù hợp mode |
| Góc hợp lệ nhưng vượt Min/Max | Không chấp nhận góc đó, chốt dừng | Đưa nguồn về giới hạn; reset/rearm; không nới giới hạn để né lỗi |
| Đối tác restart/session thay đổi | Giữ dừng, không tự resume | Xác nhận cả hai bên sẵn sàng, reset Master nếu khóa, rearm Slave |
| UART disconnect/lỗi ghi hoặc mạng dừng | Không còn quyền phát DAT | Kết nối lại và rearm; việc EMG tới MCU còn phụ thuộc UART thực |

Khi dừng, góc đã hiển thị có thể vẫn là giá trị cuối; quyền gửi DAT bị khóa. Không biến các slider về zero để biểu diễn E-stop. Lệnh chưa gửi không được phát lại thành hàng đợi sau rearm; app sử dụng góc Master hiện tại. Vì chưa có slew-rate/interpolation, phải bảo đảm tư thế/đường chuyển động được firmware xử lý phù hợp trước khi cho phép chạy lại.

Mốc 500 ms tính từ **DAT hợp lệ cuối bằng đồng hồ monotonic**. Các lần đo đã ghi nhận EMG tại 500–516 ms với SerialThread độc lập; có sai số lập lịch Windows/I/O. Nếu UART không hoạt động, app chỉ có thể chốt dừng phần mềm, không bảo đảm EMG đến phần cứng. Watchdog MCU và E-stop vật lý là phần việc tích hợp còn bắt buộc.

## 9. Chạy thử hai mode trên cùng laptop

### Cách mở được khuyến nghị

1. Đóng các cửa sổ Robot6DOF cũ đang giữ cổng.
2. Bấm đúp **`E:\App_robot_6dof\test_local.cmd`**.
3. Launcher thử bind đồng thời bốn endpoint: `127.0.0.1:Port`, `127.0.0.1:Port+1`, `127.0.0.2:Port`, `127.0.0.2:Port+1`.
4. Ưu tiên 15050/15051; nếu bận thì thử 16050, 17050, 18050, 23000, 30000 và chọn cùng port cho hai app.
5. Nếu có `dist\Robot6DOF.exe`, launcher ưu tiên EXE đó; nếu chưa có EXE, dùng `.venv\Scripts\pythonw.exe`. **Sau khi sửa source, cần build lại nếu muốn launcher chạy code mới bằng EXE.**

Preflight chỉ kiểm tra cổng tại thời điểm mở launcher; một tiến trình khác vẫn có thể chiếm cổng trong khoảng sau khi probe đóng và trước khi app bind. Lỗi bind thực vẫn được GUI/log báo rõ.

| Cấu hình | Master local | Slave local |
|---|---|---|
| Bind | 127.0.0.1 | 127.0.0.2 |
| Target | 127.0.0.2 | 127.0.0.1 |
| Control/video | Cùng cặp port launcher chọn | Cùng cặp port Master |
| UART | Giả lập sáu góc hình sin khoảng ±30° | Giả lập nhận DAT/EMG và kiểm tra khung |
| Camera | Nhận ảnh qua UDP | Tự tạo và truyền Ảnh test |

Không cần COM ảo, MCU hoặc Tailscale cho test này. Không chạy hai bản mode thường cùng port rồi chỉ đổi Target IP: chúng cùng bind `0.0.0.0` nên sẽ tranh cổng.

### Kịch bản kiểm tra và kết quả mong đợi

1. Quan sát J1…J6 thay đổi ở cả hai cửa sổ; Master có ảnh chuyển động, RTT và DAT khoảng 50 Hz sau khi hai bên bắt tay.
2. Tại Slave bấm **Cho phép chạy lại (Slave)**: đèn xanh và bộ đếm DAT gửi xuống MCU giả lập tăng. Nhãn khung cuối cho thấy `$DAT,...*CS`.
3. Tại Master bấm **Ngắt UDP để test watchdog**: ngắt tất cả control đi/đến, kể cả EMG/HB/PING; nguồn UART giả vẫn hoạt động.
4. Sau khoảng 500 ms không DAT, Slave chuyển đỏ và bộ đếm UART EMG tăng. Đây là watchdog tại Slave, không dựa vào EMG được gửi trước từ Master.
5. Bấm **Khôi phục UDP**: góc quay lại nhưng Slave vẫn giữ dừng; chỉ chạy sau khi bấm cho phép lại.
6. Thử E-stop Master, Reset E-stop Master rồi rearm Slave; thử E-stop Slave và rearm riêng Slave.
7. Stop/Start Camera ở Slave trong cùng session: video Master trở lại ngay khi có frame mới, không phải chờ frame ID bắt kịp.
8. Đóng cả hai app và xác nhận không còn tiến trình đang giữ cổng.

Nếu muốn thử webcam laptop, tại Slave Stop Camera → chọn camera 0 → Start Camera. Chỉ Slave mở webcam. Đây là bước người nhận cần tự kiểm chứng với thiết bị thật; chưa có kết quả webcam thật trong bản bàn giao.

Lệnh mở riêng bằng source, dùng hai terminal:

```powershell
.\.venv\Scripts\python.exe main.py --local-test master --port 15050
.\.venv\Scripts\python.exe main.py --local-test slave --port 15050
```

Chọn port launcher khác:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\test_local.ps1 -Port 23000
```

Hai mode local có group settings/log riêng, mode/IP được cố định; mỗi lần mở đặt lại nguồn Ảnh test và default port, hoặc port từ `--port`. Min/Max vẫn đọc cài đặt local đã lưu; nếu góc sin bị vượt giới hạn local, kiểm tra lại Min/Max. Chế độ này không mô phỏng động lực học robot, driver UART, mạng Internet hoặc phản hồi vị trí thật.

## 10. Vận hành hai laptop với MCU/Tailscale

Đây là quy trình tiếp nhận để thực hiện, **chưa phải kết quả đã đạt với phần cứng**.

1. Cài Tailscale và đăng nhập hai laptop vào tailnet có quyền giao tiếp; lấy IPv4 mỗi bên bằng `tailscale ip -4`.
2. Mỗi laptop chạy một app cho cặp port đã chọn. Chọn mode trước khi Connect UART/Start Network.
3. Nhập Target là IP máy bên kia; chọn cùng Port 15050, hoặc một port khác còn trống trên cả hai máy. Video luôn Port+1.
4. Cho phép app nhận UDP ở Windows Firewall và kiểm tra ACL/grants tailnet cho cả hai port; không thay đổi dịch vụ Windows để né lỗi cổng.
5. Khi chưa kích hoạt cơ cấu chấp hành, kiểm tra driver COM, thứ tự khớp, checksum, chiều dấu, zero và giới hạn vật lý.
6. Master: Quét COM → chọn MCU Master → Connect → Start Network; xác nhận DAT nguồn cập nhật liên tục.
7. Slave: Quét COM → chọn MCU Slave → Connect → Start Network; xác nhận nhận đúng góc; Start Camera nếu cần.
8. Chỉ sau khi firmware/robot đã sẵn sàng, đặt tư thế phù hợp và bấm Cho phép chạy lại ở Slave. Quan sát cả lệnh phần mềm và phản hồi/cơ cấu thật.
9. Thử ngắt mạng/UART và E-stop có kiểm soát theo kế hoạch nghiệm thu; xác nhận firmware dừng và không tự chạy khi kết nối trở lại.

Mode và giới hạn khớp bị khóa khi UART/mạng đang hoạt động; Target/Port bị khóa khi mạng đang hoạt động. Muốn sửa thì dừng kết nối tương ứng trước. Slider chỉ hiển thị góc, không hỗ trợ kéo để điều khiển trực tiếp. Mode thường mở mặc định Master; người vận hành phải chọn Slave trên laptop Slave.

## 11. Lỗi đã gặp, nguyên nhân và thay đổi đã thực hiện

### WinError 10013 ở ảnh lỗi người dùng

Ảnh cho thấy UART giả lập Master vẫn tạo góc, nhưng cả hai mode không có control/video và báo `WinError 10013`. Kiểm tra đã xác định thao tác lỗi là **bind UDP**, cổng `0.0.0.0:5050` bị `svchost.exe` PID **11724** giữ, dịch vụ **CDPSvc** tại thời điểm kiểm tra. PID có thể thay đổi ở lần chạy khác. Danh sách excluded UDP range khi kiểm tra không chứa 5050; không kết luận đây là lỗi Tailscale hoặc thiếu quyền COM.

Các thay đổi tại commit `95288f8`:

- Đổi mặc định control/video thành **15050/15051**, chuyển settings cũ port 5050 sang mặc định mới.
- Launcher kiểm tra cả bốn endpoint trước khi mở hai app và dùng chung cặp port còn trống.
- GUI/log ghi rõ kênh, thao tác, IP/port và lỗi; giữ nguyên lý do bind thất bại thay vì ghi đè thành “Mạng đã dừng”.
- Chỉ khởi động video sau khi control bind thành công.
- Test GUI dùng đúng cổng mặc định thay vì chỉ cổng ngẫu nhiên, để bắt xung đột thực tế.
- Smoke local kiểm tra UART giả/UDP/video worker; thêm kiểm tra cố tình chiếm cổng và yêu cầu EXE trả exit code 1.

Không tắt CDPSvc, không sửa firewall/dịch vụ để xử lý lỗi này. Cặp 15050/15051 và 23000/23001 đã bind thành công đồng thời trên hai IP loopback ở máy kiểm tra. [Microsoft mô tả WSAEACCES 10013 và trường hợp socket bị giữ độc quyền](https://learn.microsoft.com/en-us/windows/win32/winsock/windows-sockets-error-codes-2).

### Bài học kiểm thử và các mốc commit

| Commit | Nội dung |
|---|---|
| `5d5d5ad` | Ứng dụng PyQt5, UART, control/video UDP, watchdog, tests/build/docs ban đầu |
| `f0c3a99` | Test hai mode cùng laptop, UART giả lập, ảnh test, ngắt control; duy trì frame ID khi restart camera |
| `95288f8` | Sửa xung đột CDPSvc/cổng UDP, launcher preflight và test phát hiện socket startup lỗi |

Smoke test ban đầu chỉ mở/đóng GUI nên có thể báo PASS dù bind UDP thất bại. Test dùng cổng ephemeral cũng không bắt lỗi default 5050. Khi bảo trì, phải kiểm tra đúng chức năng worker và có trường hợp lỗi mong đợi; không dùng “cửa sổ đã mở” làm bằng chứng control hoạt động.

## 12. Cấu hình lưu, log và CLI

### Settings

`QSettings("Robot6DOF", "Controller")` lưu theo user Windows; với backend native Windows thường ở `HKEY_CURRENT_USER\Software\Robot6DOF\Controller`. Local dùng group `LocalTest/Master` và `LocalTest/Slave`.

Keys được lưu: `target`, `port`, `camera`, `quality`, `fps`, `width` và `j0/min`, `j0/max` … `j5/min`, `j5/max`. App không lưu trạng thái arm/E-stop để tự phục hồi lúc mở lại, không lưu mode thường hoặc COM đã chọn. Settings ghi khi đóng app; không có file cấu hình JSON trong repo. Port cũ 5050 được chuyển 15050 khi đọc.

### Log

```text
%LOCALAPPDATA%\Robot6DOF\controller.log
%LOCALAPPDATA%\Robot6DOF\local-master.log
%LOCALAPPDATA%\Robot6DOF\local-slave.log
```

Mỗi log xoay vòng ở 1.000.000 byte với ba bản backup, tối đa bốn file cho mỗi tên. Log có trạng thái dừng, lỗi I/O/exception và kết quả smoke test. Không phải packet capture đầy đủ từng DAT, không có xác nhận từ MCU. Hai cặp local cùng role có thể dùng cùng tên log; khi chẩn đoán nên chỉ chạy một cặp local mỗi lần.

Đọc log local:

```powershell
Get-Content -LiteralPath "$env:LOCALAPPDATA\Robot6DOF\local-master.log" -Tail 80
Get-Content -LiteralPath "$env:LOCALAPPDATA\Robot6DOF\local-slave.log" -Tail 80
```

### CLI và smoke semantics

| Tham số | Chức năng |
|---|---|
| Không có tham số | GUI điều khiển MCU thật, mode chọn tại cửa sổ |
| `--local-test master` / `slave` | Giả lập UART, loopback riêng và chế độ test |
| `--port N` | Control port 1024…65534; video N+1 |
| `--smoke-test` | GUI offscreen, kiểm tra sau khoảng 600 ms và thoát sạch |

Smoke mode thường kiểm tra vòng đời GUI. Smoke local Master kiểm tra UART giả online, control bind và worker video receiver đang chạy; local Slave kiểm tra UART giả, control bind và ảnh test được tạo. Smoke một role **không yêu cầu peer đang chạy**, nên không chứng minh trao đổi hai instance end-to-end. Test GUI tích hợp mới kiểm tra cả hai mode cùng nhau. Exit code 0 = đạt, 1 = smoke thất bại; đối chiếu dòng `SMOKE_TEST PASS/FAIL` trong log.

## 13. Kiểm thử và bằng chứng đã ghi nhận

Mốc kết quả dưới đây là **08/10/2026**, xem [VALIDATION.md](../validation.md) để đối chiếu. Không diễn giải thành nghiệm thu robot thật.

### Danh sách 13 bài kiểm thử

| File | Test | Mục tiêu chính |
|---|---|---|
| `test_controller.py` | `test_uart_roundtrip_and_real_checksum` | Codec UART và checksum đúng |
| | `test_uart_rejects_bad_checksum_nonfinite_wrong_fields` | Loại checksum/số trường/NaN/Inf sai |
| | `test_uart_partial_lines_noise_and_resync` | UART chia đoạn, nhiễu, đồng bộ lại |
| | `test_control_binary_strict_validation` | Kích thước và nội dung control binary |
| | `test_video_reordered_duplicate_corrupt_expired` | Chunk đảo/trùng, CRC sai, TTL |
| | `test_real_jpeg_roundtrip_to_qimage` | JPEG thật → chunk → decode → QImage |
| | `test_limits_latch_and_manual_rearm` | Giới hạn góc, chốt dừng, điều kiện rearm |
| | `test_network_rejects_replay_old_challenge_foreign_sender` | Replay/challenge cũ/nguồn sai |
| | `test_master_reads_uart_validates_checksum_and_latches_emg` | Serial worker Master và EMG từ MCU |
| | `test_50hz_uart_failsafe_no_auto_resume_and_peer_shutdown` | Control UDP thật, UART giả, tần số/dừng/không auto resume |
| | `test_watchdog_without_gui_and_without_emg_packet` | Watchdog SerialThread độc lập GUI/EMG mạng |
| `test_local_gui.py` | `test_two_modes_video_link_loss_manual_rearm_and_camera_restart` | Hai GUI, port mặc định, ảnh UDP, mất link/rearm/restart camera, không mở COM thật |
| | `test_udp_bind_failure_is_visible_and_smoke_test_fails` | Chiếm cổng → GUI rõ lỗi, không chạy receiver, source smoke code 1 |

Kết quả: **13/13 đạt**; `pip check` không phát hiện xung đột. Control UDP loopback khoảng **49,9 Hz**. Watchdog SerialThread độc lập phát EMG sau **500–516 ms** từ DAT cuối trong các lần đo; ngắt control qua hai GUI local khoảng **500,0 ms**. JPEG, GUI Windows tiếng Việt, shutdown UDP/video và camera restart đã kiểm chứng bằng phần mềm/ảnh test.

Smoke source, frozen EXE mode thường và frozen local Master/Slave đều code 0. Trường hợp cố tình giữ control port có kết quả code 1, đúng mong đợi. Các số đo này phụ thuộc máy/lần chạy, không phải SLA hoặc chứng nhận an toàn.

### Chạy lại test

Đóng app đang giữ port mặc định trước khi chạy suite. Test có dùng UDP loopback thật; môi trường sandbox hạn chế mạng phải được phép mở socket.

```powershell
.\.venv\Scripts\python.exe -m unittest discover -s tests -v
.\.venv\Scripts\python.exe main.py --smoke-test
.\.venv\Scripts\python.exe main.py --local-test master --smoke-test
.\.venv\Scripts\python.exe main.py --local-test slave --smoke-test
```

Chạy tuần tự khi các smoke local dùng cùng port. Với sửa protocol/state/worker, chạy test liên quan và suite tích hợp. Với sửa GUI/packaging, chạy thêm GUI, build/frozen smoke tests và xem hai cửa sổ thực. Với thay đổi chỉ tài liệu như bàn giao này, kiểm tra nội dung, link, diff; không coi đó là lần chạy lại test phần mềm.

## 14. Build, bản EXE bàn giao và kiểm tra hash

### Lệnh build chính xác

```powershell
cd E:\App_robot_6dof
.\.venv\Scripts\python.exe -m PyInstaller --noconfirm --clean --onefile --noconsole --noupx --name Robot6DOF --collect-all cv2 --hidden-import serial.tools.list_ports_windows main.py
```

Ưu tiên dùng script thực hiện cả chuỗi kiểm chứng:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

Script lần lượt: suite unittest → source GUI smoke → PyInstaller → frozen GUI smoke → frozen local Master và Slave → cố tình chiếm một UDP port, yêu cầu frozen local smoke code 1 → in dung lượng và SHA256. Khi một bước không đạt, script dừng báo lỗi. Các process smoke chạy ẩn; timeout từng frozen smoke là 30 giây.

`--onefile` tạo một EXE; `--noconsole` bỏ cửa sổ console; `--noupx` không dùng UPX. PyInstaller hook xử lý PyQt5/numpy/OpenCV; `--collect-all cv2` thu DLL/config phụ, hidden import đảm bảo backend quét COM Windows. Bộ phiên bản đã dùng không cần custom hook. Khi nâng dependency, kiểm chứng lại DLL/Qt plugin và frozen tests. Tham khảo [PyInstaller usage](https://pyinstaller.org/en/stable/usage.html).

### Binary hiện có

| Thuộc tính | Giá trị |
|---|---|
| File | `E:\App_robot_6dof\dist\Robot6DOF.exe` |
| Build được kiểm chứng | 08/10/2026, ứng dụng tại mốc `95288f8` |
| Dung lượng | **88.306.467 byte**, khoảng 84,2 MiB |
| SHA256 | `B58B8453744C0C0F68BBA90AC045DB8F57F27D77CD21987BA07CBE98A4E0C445` |
| Git | Được ignore; chưa phát hành bằng GitHub Release |

```powershell
Get-FileHash -LiteralPath .\dist\Robot6DOF.exe -Algorithm SHA256
```

Phân phối file này cho máy Windows x64 không cần Python. Máy đích vẫn cần Tailscale, driver COM/USB của MCU và webcam nếu sử dụng. Chưa test trên máy Windows sạch; bước tiếp nhận phải kiểm tra tải Qt/OpenCV, quét COM, webcam, firewall và tailnet tại máy đó. Binary chưa ký số; chưa có installer hoặc tự cập nhật.

Khi cần xem lỗi đóng gói trực tiếp, build bản debug có console:

```powershell
.\.venv\Scripts\python.exe -m PyInstaller --noconfirm --clean --onefile --console --noupx --name Robot6DOF-debug --collect-all cv2 --hidden-import serial.tools.list_ports_windows main.py
```

Không dùng hash của binary cũ làm điều kiện bắt buộc cho mọi lần build mới. Sau build, ghi commit source, môi trường, kết quả tests, dung lượng/hash mới và cập nhật VALIDATION nếu bàn giao bản mới.

## 15. Chẩn đoán lỗi thường gặp

| Hiện tượng | Kiểm tra / xử lý |
|---|---|
| `WinError 10013` khi bind | Đọc IP/port/kênh trong log; kiểm tra cổng bị giữ độc quyền hoặc excluded range; đổi cùng port hai bên. Không mặc định coi chạy Administrator là cách sửa |
| `WinError 10048` | Cổng đã dùng, instance cũ chưa thoát hoặc hai mode thường tranh `0.0.0.0`; đóng app cũ, dùng launcher local hoặc đổi port |
| UART Master tăng nhưng Slave DAT 0 Hz | Control chưa bind/kết nối, Target/Port sai, firewall/ACL, Master E-stop, checksum nguồn sai hoặc challenge chưa mới |
| Slave thấy góc nhưng vẫn đỏ | Kiểm tra UART online và DAT còn mới; bấm Cho phép chạy lại. Có góc không đồng nghĩa đã arm |
| Slave UART EMG tăng trước khi arm | Bình thường; app chủ động giữ dừng lúc khởi động |
| Master Reset E-stop bị từ chối | Cần UART, mạng, DAT nguồn và peer mới; khôi phục các điều kiện rồi reset |
| Không có COM | Kiểm tra MCU/cáp/driver, Quét COM; local chỉ có UART giả lập theo thiết kế |
| Không mở/ghi được COM | Có app khác dùng cổng, cáp bị rút hoặc driver lỗi; đóng Serial Monitor khác và kiểm tra kết nối |
| UART lỗi tăng | Đối chiếu checksum, TYPE, đủ sáu trường, LF, ASCII, góc hữu hạn/giới hạn; ví dụ DAT checksum phải là 74 |
| Slave nhận góc ngoài giới hạn | Kiểm tra chiều dấu/zero/thứ tự khớp và giới hạn vật lý; không bỏ kiểm tra an toàn để ép chạy |
| Local Master không có ảnh | Kiểm tra control và video Port+1; Slave đang chọn Ảnh test và camera đã chạy; camera index 8 không phải ảnh test |
| Webcam 0 không mở | Thử đúng index 1/2, đóng app đang dùng camera, kiểm tra quyền camera cho desktop apps và driver |
| Video giật hoặc FPS thấp | Kiểm tra RTT/đường Tailscale, giảm width/FPS/JPEG; số FPS GUI là ảnh được hiển thị, không phải cam đạt tuyệt đối |
| Sau restore mạng vẫn không chạy | Đúng thiết kế manual rearm; reset Master nếu khóa rồi cho phép Slave |
| Source sửa rồi launcher vẫn chạy bản cũ | Launcher ưu tiên `dist\Robot6DOF.exe`; build lại hoặc chạy source trực tiếp |
| Đóng app hiện chờ driver | Đợi worker trả về; xem log/camera driver. Không phá hủy QThread còn chạy bằng terminate |
| EXE không hiện console khi lỗi | Xem log `%LOCALAPPDATA%\Robot6DOF`, hoặc build debug console |

Lệnh chẩn đoán **chỉ đọc** trên Windows, thay port theo thông báo thực tế:

```powershell
Get-NetUDPEndpoint -LocalPort 15050,15051 | Select-Object LocalAddress,LocalPort,OwningProcess
Get-NetUDPEndpoint -LocalPort 5050 | Select-Object LocalAddress,LocalPort,OwningProcess
netsh interface ipv4 show excludedportrange protocol=udp
tailscale ip -4
tailscale status
```

Lấy PID từ `OwningProcess`, ví dụ kiểm tra service của PID đã ghi nhận trước đây:

```powershell
tasklist /svc /fi "PID eq 11724"
```

PID 11724 là dữ liệu lịch sử, không dùng để kết luận tiến trình hiện tại. Khi đổi Port, video tự sang Port+1 và rule firewall/ACL phải cho phép cặp mới trên cả hai bên. Không cần tắt CDPSvc hoặc reset toàn bộ firewall để chạy test local.

## 16. Công việc còn lại và kế hoạch nghiệm thu phần cứng

### Thông tin cần người tích hợp xác nhận

- Board/firmware MCU hai bên, hệ motor/driver, định nghĩa J1…J6, đơn vị góc, chiều dấu, zero và giới hạn vật lý.
- Chính sách dừng motor khi EMG/mất DAT, watchdog MCU và E-stop vật lý.
- Cách firmware xử lý DAT sau EMG/manual rearm khi protocol chưa có ARM/ACK.
- Phản hồi vị trí Slave, tốc độ/gia tốc cho phép và yêu cầu chuyển tư thế khi rearm.
- Camera thực tế, hai Windows laptop, tailnet/ACL, control/video ports được cho phép.

### Checklist nghiệm thu trước khi coi là hệ điều khiển robot hoàn chỉnh

- [ ] Kiểm tra UART MCU Master bằng các khung hợp lệ/sai checksum/chia đoạn/NaN/Inf; chỉ DAT hợp lệ cập nhật nguồn.
- [ ] Kiểm tra MCU Slave thực nhận đúng DAT và EMG; đo thời điểm dừng thật, không chỉ nhìn log app.
- [ ] Xác nhận checksum EMG `4F`, HB `0A`; EMG không di chuyển robot về zero.
- [ ] Xác nhận watchdog MCU khi laptop tắt/mất điện, process bị kill và UART bị rút.
- [ ] Xác nhận HB còn gửi nhưng DAT mất vẫn dừng trên laptop và MCU.
- [ ] Kiểm tra từng joint limit, chiều dấu, zero, thứ tự khớp và tốc độ/gia tốc tại firmware.
- [ ] Kiểm tra startup/rearm với tư thế Master/Slave khác nhau, đảm bảo không gây chuyển động đột ngột ngoài thiết kế.
- [ ] Thử hai laptop Tailscale ở hai mạng, ghi direct/relay, RTT/Hz/video và watchdog thực khi mất mạng.
- [ ] Thử webcam thật, Stop/Start và lỗi driver; đóng app khi camera/UART đang hoạt động.
- [ ] Thử EXE trên máy Windows sạch, không Python; xác nhận dependency, COM/camera và log.
- [ ] Lưu kết quả, cấu hình/hardware/firmware version, commit ứng dụng, hash EXE và người nghiệm thu trong VALIDATION mới.

### Hướng phát triển sau bàn giao

Ưu tiên tích hợp firmware/watchdog/giới hạn cơ khí và nghiệm thu hai laptop thật. Sau đó cân nhắc telemetry/ACK, hiển thị góc thực Slave, giới hạn tốc độ/interpolation có kiểm chứng, thêm test mô phỏng delay/loss, phát hành EXE có version/hash và ký số. Nếu mở rộng xác thực control hoặc wire protocol, cần version mới và kiểm thử tương thích hai phía. Những mục này là công việc tương lai, chưa nằm trong chức năng đã bàn giao.

## 17. Quy trình tiếp nhận, bảo trì và GitHub

Đọc lần lượt **README → HANDOVER → VALIDATION → AGENTS**. Dùng README để vận hành nhanh; HANDOVER để nắm quyết định kỹ thuật, giới hạn và trách nhiệm tích hợp; VALIDATION để phân biệt kết quả đo thực và kế hoạch chưa chạy.

Remote dự án:

```text
origin → https://hieu08012005@github.com/hieu08012005/robot-6dof-controller.git
```

Tên người dùng trong URL không phải token. Máy hiện tại dùng Git Credential Manager; người nhận trên máy khác đăng nhập tài khoản có quyền repo private. Không chép thông tin xác thực vào source/tài liệu. Repo đã được tạo, không cần tạo thêm repo trùng tên.

Quy trình cho mỗi thay đổi:

1. Kiểm tra `git status`; giữ nguyên thay đổi đang có của người khác/người dùng.
2. Sửa đúng phần trong `main.py`, giữ protocol/watchdog/latched stop/mailbox/QThread theo AGENTS.
3. Cập nhật README nếu đổi wire protocol hoặc luồng thao tác. Cập nhật HANDOVER/VALIDATION khi trạng thái bàn giao thay đổi.
4. Chạy kiểm thử phù hợp; GUI/packaging cần frozen smoke. Không ghi kết quả hardware PASS khi chỉ thử adapter giả.
5. Review diff và danh sách file stage; không stage binary, log, môi trường hoặc bí mật.
6. **Commit rồi push `origin` ngay khi hoàn tất** theo yêu cầu chủ dự án; kiểm tra push thành công, không để commit hoàn chỉnh chỉ ở local.

Ví dụ commit một thay đổi ứng dụng trên nhánh `main` hiện tại; thay danh sách file bằng những file thực sự đã sửa:

```powershell
git status --short
git diff --check
git diff
git add main.py README.md HANDOVER.md VALIDATION.md tests
git diff --cached --check
git diff --cached --stat
git commit -m "Describe the completed change"
git push origin main
git status --short
git rev-parse HEAD
git ls-remote origin refs/heads/main
```

Đối chiếu SHA HEAD với remote sau push. Nếu GitHub từ chối vì có commit mới trên remote, đọc/đồng bộ lịch sử và giải quyết xung đột, không force-push để ghi đè công việc người khác. Khi tạo nhánh công việc mới, dùng tiền tố `codex/` theo quy ước môi trường phát triển; push đúng nhánh và ghi rõ nhánh bàn giao.

## 18. Thông tin để tiếp tục công việc nhanh

Người tiếp nhận có thể dùng đoạn này làm ngữ cảnh ban đầu:

> Dự án Robot6DOF ở E:\App_robot_6dof, PyQt5, toàn bộ ứng dụng trong main.py. Repo private hieu08012005/robot-6dof-controller, ứng dụng bàn giao tại commit 95288f8. UART 115200/8N1 NMEA-like XOR; DAT mẫu đúng checksum 74, EMG 4F. Control UDP 15050, video 15051; watchdog DAT 500 ms, chốt dừng và manual Slave rearm. Test local mở bằng test_local.cmd, Master 127.0.0.1, Slave 127.0.0.2, UART/ảnh giả nhưng socket/JPEG thật. Đã đạt 13 tests và frozen smoke trên Windows/Python 3.10.6; chưa thử MCU, webcam, robot thật hoặc hai laptop Tailscale. Lỗi 10013 trước đây do CDPSvc giữ UDP5050; đã đổi default, thêm preflight và negative smoke. Giữ tất cả I/O trong QThreads, latest-value mailboxes, không tự resume hoặc bỏ watchdog; mỗi thay đổi hoàn chỉnh phải commit và push origin. Đọc README.md, VALIDATION.md, HANDOVER.md và AGENTS.md trước khi sửa.

Khi người nhận cần xác minh nhanh bản phần mềm hiện tại: kiểm tra Git HEAD → đối chiếu hash EXE → chạy `test_local.cmd` → thử watchdog/rearm → đọc VALIDATION → lập kế hoạch tích hợp hardware. Chỉ đánh dấu nghiệm thu những phần đã có phép đo và kết quả thực tế.

## 19. Bàn giao bổ sung — 3D + UART MOVE, ngày 27/10/2026

### 19.1. Yêu cầu và đường mở ứng dụng

Người dùng yêu cầu chuyển mô phỏng HTML thành app có UART điều khiển trực tiếp, thêm kẹp vì mô hình gốc mới có sáu khớp. Đường nguồn đã được người dùng chỉ định:

```text
E:\3D_robot_6_dof\V4_1\viewer\MASTER_V4_1_XEM_CHUYEN_DONG.html
SHA256: d9ca15ad460434f9576b8f29ee8da62b1ae14ea5f5e9ccf27ec9cf2921fc6c93
```

Mã ứng dụng vẫn trong **một `main.py`**. Mở màn hình mới bằng `uart_move.cmd`, `Robot6DOF.exe --uart-move` hoặc nút **3D + UART MOVE** trên màn hình Master/Slave. Nút này mở tiến trình riêng; không tự dùng COM hoặc trạng thái của cửa sổ Master/Slave. Không được mở hai cửa sổ cùng chiếm một COM. Khởi chạy EXE không tham số và `test_local.cmd` tiếp tục theo luồng cũ.

```powershell
.\.venv\Scripts\python.exe main.py --uart-move
.\dist\Robot6DOF.exe --uart-move
```

`uart_move.cmd` ưu tiên EXE tại `dist`; chưa có thì dùng Python trong `.venv`. Khi source thay đổi, cần build lại để launcher chạy bản EXE mới.

### 19.2. Phần giao diện và mô hình đã triển khai

- Quét cổng tự động mỗi hai giây lúc chưa kết nối; nút Quét COM, combobox, Kết nối/Ngắt kết nối và trạng thái màu.
- Bảy slider và spinbox đồng bộ: J0 Base, J1 Shoulder, J3 Elbow, J4 Wrist 1, J5 Wrist 2, J6 Rotate, J7 Gripper. Mặc định mọi góc 0; không có điều khiển J2 độc lập.
- Giới hạn cố định theo yêu cầu: J0 -80…97, J1 -30…40, J3 -43…67, J4 -73…91, J5 -77…78, J6 -74…89, J7 -76…87 độ. Góc nguyên `robotAngle`, không tự chuyển thành góc servo tuyệt đối.
- stepDelay 5…40 ms, mặc định 20; slider/ô số đồng bộ.
- Nút MIN/HOME/MAX từng khớp; mở kẹp +87, đóng kẹp -76; RESET ALL HOME; gửi thủ công hoặc Realtime debounce 100 ms.
- Terminal TX/RX chữ thuần, tối đa 500 block; bộ đếm TX ghi đủ khung; log xoay vòng riêng.
- Mô hình 3D giữ nguyên 165 mesh HTML nguồn, ánh xạ sáu joint cũ lần lượt sang J0, J1/J2, J3, J4, J5, J6. Thêm ba mesh cho đế kẹp và hai ngón, tổng **168 mesh**.
- J7 dịch hai ngón theo hướng đối nhau: -76 đóng, +87 mở. Khoảng mở hiển thị 4…64 đơn vị mô hình là minh họa, chưa phải thông số cơ khí đã hiệu chuẩn. Không có CAD kẹp Slave thật trong file nguồn.
- Giữ thao tác xoay/zoom/pan, góc nhìn front/side/iso, fit và cảnh báo mặt bàn của mô hình gốc. Kẹp tham gia kiểm tra mặt bàn trong preview; đây không phải kiểm tra va chạm hoàn chỉnh hoặc chặn lệnh UART theo va chạm.

### 19.3. Hợp đồng MOVE — khác với NMEA Master/Slave

```text
MOVE J0 J1 J2 J3 J4 J5 J6 J7 stepDelay\n
MOVE 10 15 15 -20 5 0 30 87 20\n
RESET ALL HOME → MOVE 0 0 0 0 0 0 0 0 20\n
```

Truyền ASCII, dấu cách đơn, LF cuối; không checksum, không `$`, không TYPE DAT/HB/EMG. Baudrate **115200**, bytesize 8, parity N, stopbits 1, không flow control. `encode_move()` nhận bảy góc độc lập, kiểm tra góc nguyên/giới hạn, tạo tám trường servo với **J2 tự sao chép J1**. Giá trị min/max là góc tương đối do người dùng đưa; firmware chịu trách nhiệm offset, chiều dấu, chuyển đổi và điều khiển cơ cấu thực.

Hai giao thức được tách theo màn hình/worker. Không sửa codec, session, watchdog 500 ms hoặc manual rearm của Master/Slave cũ. Không gửi NMEA EMG/HB vào MCU đang dùng firmware MOVE. Yêu cầu MOVE mới chưa định nghĩa STOP, E-stop, heartbeat, ACK hoặc watchdog; **ngắt COM chỉ hủy lệnh chờ và dừng gửi**, không bảo đảm motor dừng lệnh đã nhận. HOME là chuyển động, không phải dừng khẩn cấp. Đây là điểm phải thống nhất với firmware trước tích hợp robot thật.

### 19.4. Hành vi thao tác chính xác

| Thao tác | Hành vi |
|---|---|
| Mở app/Connect/Reconnect | Không gửi HOME hay pose tự động; phải thao tác gửi sau khi kết nối |
| Slider/spin khi Realtime tắt | Đổi preview và lệnh dự kiến, không gửi UART |
| Bật checkbox Realtime | Không gửi ngay; chỉ các thay đổi tiếp theo tạo yêu cầu |
| Realtime đang bật, thay góc hoặc delay | Gửi pose cuối sau 100 ms không thay đổi; kéo liên tục thì chờ dừng kéo |
| Bấm Gửi lệnh | Hủy timer debounce, đặt pose hiện tại vào mailbox cho worker |
| MIN/HOME/MAX/kẹp | Đặt giá trị rồi gửi một pose đầy đủ ngay nếu online; độc lập checkbox |
| RESET ALL HOME | Cập nhật bảy góc/delay bằng cách chặn signal trung gian, rồi gửi đúng một khung HOME với delay 20 |
| Preset/Reset khi offline | Chỉ đổi preview và log, không lưu lệnh để tự gửi khi kết nối |
| Mất/rút COM hoặc bấm Ngắt | Tắt Realtime, hủy debounce, xóa mailbox, đóng cổng trong worker; không tự reconnect/resend |
| TX trên terminal | Chỉ ghi sau khi `uart.write()` trả đủ byte; không phải MCU ACK hay xác nhận motor |
| RX không có LF | Hiện theo đoạn có giới hạn; không để bộ đệm tăng vô hạn |

Worker giữ tối đa một lệnh pending, thay bằng pose mới nhất khi có yêu cầu mới; không phát lại chuỗi pose cũ. Serial read timeout 20 ms, write timeout 200 ms. Ghi thiếu khung phát lỗi và đóng cổng; không tự nối lại phần còn thiếu hoặc báo TX thành công. Một lệnh đã bắt đầu ghi/đã tới MCU không thể bị thu hồi bằng việc xóa mailbox.

### 19.5. Bản đồ mã nguồn bổ sung

| Thành phần | Vai trò |
|---|---|
| `MOVE_JOINTS`, `MOVE_HOME`, `MOVE_DEBOUNCE_MS` | Mapping, giới hạn, default và debounce |
| `encode_move` | Encode/validate thuần, J2=J1 bất biến |
| `MoveMailbox` | Một khung pending; offline xóa pending, không replay |
| `MoveSerialThread` | QThread duy nhất sở hữu COM MOVE, read/write/close, RX có giới hạn |
| `MOVE_VIEWER_EXTENSION` | JavaScript dễ đọc thêm kẹp, mapping nhãn, API preview/getState |
| `build_move_viewer_html` | Giải nén HTML nguyên bản và áp CSS/JS/giới hạn preview |
| `ViewerAssetThread` | Giải nén/chuẩn bị HTML trong QThread |
| `MoveViewerHandler` | Cấp HTML từ QBuffer theo scheme nội bộ `robotview://viewer/index.html` |
| `MoveViewerPage` | Trang WebEngine, giới hạn navigation và log JS |
| `MoveWindow` | Widget, COM discovery timer, debounce, vòng đời worker và đồng bộ preview |
| `_VIEWER_GZIP_B85`, `VIEWER_SOURCE_SHA256` | Dữ liệu HTML gốc nén nằm cuối `main.py` cùng hash nguồn |
| `THREE_LICENSE`, `THIRD_PARTY_NOTICES.md` | Giấy phép Three.js nhúng/tài liệu nguồn |
| `tests/test_move_controller.py` | 11 test mới cho protocol/mailbox/UART/GUI |

PyQtWebEngine **5.15.7**, QtWebEngine-Qt5 **5.15.2** được bổ sung vào môi trường; requirement trực tiếp khóa PyQtWebEngine 5.15.7. Cần cài lại requirements khi lấy source mới. Qt share GL context và custom URL scheme phải đăng ký trước QApplication.

HTML gốc khoảng 6,27 MB, chứa toàn bộ Three.js/data mesh; được gzip + Base85 để cùng một file Python vẫn chạy offline. Vì `setHtml()` giới hạn kích thước URL khoảng 2 MB, app dùng scheme handler cấp HTML qua QBuffer. Không tạo HTTP server, không tải CDN, không đọc mô hình ở đường dẫn nguồn khi chạy. Giải nén ở worker, GUI chỉ nhận asset đã chuẩn bị. Có metadata nhị phân nhúng dài ở cuối file: không chỉnh tay nội dung Base85.

Native controls là nguồn pose điều khiển duy nhất. Python gửi JSON pose qua `runJavaScript()` vào `window.moveViewer.setPose`; HTML không có bridge cho phép gọi UART. Preview được cập nhật tối đa theo timer khoảng 33 ms với một yêu cầu đang thực hiện; không xếp hàng JS cho từng sự kiện kéo. Lỗi WebGL và trạng thái COM được hiển thị riêng.

Nếu thay mô hình nguồn về sau: kiểm tra marker `window.masterViewer`, axes, jointZ, scope các biến và API trước; thay blob nén từ file mới, cập nhật hash nguồn và test. Không dùng HTML khác rồi chỉ đổi tên file vì extension phụ thuộc cấu trúc viewer V4.1. Giữ nguyên dữ liệu gốc để có thể đối chiếu hash/165 mesh; thêm tính năng trong extension dễ đọc. Test embedded provenance và smoke xác nhận 168 mesh đang gắn với model hiện tại, cần cập nhật nếu model thực sự thay đổi.

### 19.6. Kiểm thử, đóng gói và phần chưa xác nhận

Đã chạy **24/24 tests**: 13 bài Master/Slave cũ và 11 bài mới, gồm thứ tự/tám trường MOVE, shoulder duplicate, từng giới hạn, input không hợp lệ, latest-only/no replay, provenance asset, cấu hình 8N1, không tự phát lệnh lúc kết nối, RX không LF, short write, slider/spin, manual/realtime debounce, preset/reset nguyên tử, unplug/reconnect và quét COM trong worker.

Kiểm tra native WebGL trên Windows xác nhận **168 mesh**, pose đồng bộ, J2=J1 và J7 mở/đóng thay đổi khoảng 64→4 mà giữ nguyên sáu góc tay. Ảnh QA tạm nằm trong `.tmp`, không đưa vào Git. Smoke source/frozen MOVE dùng loopback `loop://`, không mở COM vật lý; kiểm tra TX/RX và mô hình, khác với smoke GUI chỉ mở cửa sổ. Xem kết quả bản build mới nhất tại VALIDATION.

Lệnh build thêm hidden import loopback; hook PyQtWebEngine thu QtWebEngineProcess, resources và locales:

```powershell
.\.venv\Scripts\python.exe -m PyInstaller --noconfirm --clean --onefile --noconsole --noupx --name Robot6DOF --collect-all cv2 --hidden-import serial.tools.list_ports_windows --hidden-import serial.urlhandler.protocol_loop main.py
```

`build.ps1` chạy suite, smoke GUI cũ, smoke MOVE source, đóng gói, smoke GUI/3D-MOVE/local Master/local Slave frozen và negative occupied-port. EXE mới lớn hơn bản 08/10 do WebEngine. Log MOVE tại `%LOCALAPPDATA%\Robot6DOF\uart-move.log`. Khi đọc VALIDATION, dùng hash mới, không nhầm hash 88 MB của bản cũ.

**Còn cần kiểm tra:** firmware MOVE thật, driver COM/USB, chiều dấu/offset/tốc độ cơ khí, kẹp vật lý và stop behavior khi mất UART; chưa có phép đo với motor/robot thật hoặc máy Windows sạch. Mô hình bàn/giới hạn là preview; không có chống tự va chạm, motion planning, encoder feedback hoặc hardware ACK.
