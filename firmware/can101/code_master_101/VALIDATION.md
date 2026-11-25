# Kiểm chứng CAN 101 — 15/11/2026

## 25/11/2026 — chuyển động chậm và tự bắt đầu boot

- So sánh ArmRobot.ino gốc: tay đã chia 1°/bước, delay mặc định 20 ms; kẹp đặt trực tiếp. Giữ HOME/giới hạn/chiều và định dạng frame, không sửa file gốc.
- Nay slave giới hạn 1°/40 ms, chia bước kẹp sau tay; cả hai master gửi delay=40. Không chạy bù khi vòng lặp trễ, không reset timer mỗi khi nhận mục tiêu mới.
- Hai master có startup_gate: chờ sẵn sàng liên tục 3 giây và chỉ tự thử một lần/boot. STOP hoặc lỗi hủy auto; không tự rearm khi kết nối phục hồi. Master encoder gửi HOME/giữ 3 giây sau armed, rồi theo encoder. Timeout chưa armed 1 giây, packet dở >100 ms đều khóa.
- run_tests.py PASS: giao thức, 7 encoder, calibration, STOP/watchdog, sàn tốc độ, kẹp, đổi mục tiêu liên tục, tràn millis, auto một lần và hủy trước khi ready.
- run_angle_master_tests.py PASS: ghép master với slave thật, chu kỳ 28 tư thế, auto boot không START, HOME đầu chu kỳ, STOP không tự chạy lại, CRC/session/timeout.
- web_smoke.cjs PASS: desktop/mobile, trạng thái chờ auto/HOME, STOP/PREPARE, cảm biến lỗi, stale, không lỗi JS. Đã xem ảnh mobile/desktop. Không thay GUI Windows hoặc EXE nên không cần build/frozen smoke của ứng dụng Windows.
- Arduino CLI: Uno 13462 byte flash / 709 RAM; master test 281945 / 19080; master encoder 766273 / 47064.
- Chưa nạp phần cứng hoặc xác nhận tốc độ/chuyển động cơ khí. HOME là setpoint; không thể đảm bảo đi êm từ tư thế thật chưa biết khi vừa bật PWM.


## Chẩn đoán init FAILED theo từng bước — 24/11/2026

- Wrapper ghi nhận bước RESET/BITRATE/NORMAL/ONE_SHOT/OK và mã lỗi. API diagnostic đọc CANCTRL/CANSTAT/CNF1/2/3/EFLG/TEC/REC, không đổi mode, bitrate hoặc phát frame. Các bản can_io.h của master/slave/master test đồng bộ.
- Uno in bước lỗi và thanh ghi khi init thất bại, lặp lại mỗi 2 giây; không tự khởi tạo lại hoặc ARM. Khi init tốt chỉ in stage=OK, không dump dài trong lúc chạy. Không gọi clearOverflow liên tục khi chip chưa khởi tạo được.
- Regression liên kết mcp2515.cpp thật: PASS cho init tốt, normal-mode từ chối, OSM không ghi được, SPI trả FF/00, đọc EFLG0x15/TEC128 và không làm mất STOP TXREQ. Host master góc → slave AUTO-CAN: PASS.
- Build bằng Arduino IDE config/CLI, autowp1.3.1, AVR1.8.6/esp32 2.0.17: **Uno 13434 byte flash / 709 RAM; master test 281581 / 19072; master encoder/web 764981 / 47024**: PASS. Biên độ ±10°/kẹp±5°, HOME và wire protocol không đổi.
- Đây là công cụ thu thêm bằng chứng; log FAILED cũ chưa đủ xác định phần cứng hỏng. Chưa đo SPI/nguồn/clock/ACK thật, cần log CAN DIAG/MCP/HINT từ Uno sau upload. Không thay GUI hoặc web nên không cần GUI/frozen EXE smoke.

## Sửa đảo RX/TX UART0 — 23/11/2026

- Đối chiếu `HardwareSerial.h` của core esp32 2.0.17 thực tế và API Espressif: `begin(baud, config, rxPin, txPin, ...)`. Các sketch CAN trước truyền TX43 trước RX44, đảo đường UART ứng dụng. ROM vẫn có thể in trên TX mặc định trong khi chương trình không hiện log và không nhận START. Người dùng xác nhận cắm UART/COM và ROM chỉ xuất hiện lúc bật nguồn/RESET, không lặp tự phát.
- Sửa sáu sketch ESP32-S3 liên quan: Master_CAN_Angle_Test, code_master_101, CAN_Test_101, WiFi_Test_101, tutorial Sender/Receiver. AS5600_UART, Single_Test và RobotMaster7 đã dùng RX/TX đúng nên không đổi. Không đổi chân SPI, CAN, góc test hoặc firmware Uno trong bản sửa UART.
- Thêm Serial_Boot_Test chỉ in boot/ALIVE và echo dòng nhận để kiểm tra cả hai chiều mà không khởi tạo CAN/Wi-Fi/encoder/servo. Cả 7 build ESP32-S3 PASS (flash/RAM byte): **Serial boot 260205/18408; master test 281537/19072; master encoder/web 764937/47016; CAN test 280265/18912; Wi-Fi test 707297/44552; tutorial TX 278709/18888; tutorial RX 278349/18888**.
- Host integration master góc → slave AUTO-CAN chạy lại PASS. Rà soát các lệnh Serial.begin theo hợp đồng RX44/TX43; không thêm unit test chỉ kiểm tra nguyên văn một dòng cấu hình. Chưa đo UART thật; cần xác nhận `[BOOT]`/`[STATE]` và phản hồi START sau upload. Build trước đây không phát hiện đảo chân vì cả hai đối số đều cùng kiểu int8_t.
- Không đổi GUI Windows hoặc web nhúng ở bản sửa UART nên không cần GUI/frozen EXE smoke.

## Tự chạy từ CAN, bỏ nút và tăng biên độ — 23/11/2026

- Theo yêu cầu mới: slave không cần nút ARM; STOP D3 mặc định không bắt buộc (`USE_PHYSICAL_STOP=0`), có thể bật tùy chọn NC. Cần MOVE ghép đủ/CRC/token/sequence/giới hạn đúng, heartbeat mới và CAN/PWM tốt để tự bật PWM. Heartbeat đơn lẻ không mở khóa. HOME và giới hạn servo gốc không đổi.
- Cập nhật cả master test và master encoder/web: gửi MOVE ngay trong giai đoạn bắt đầu, không chờ armed=1 để tránh chờ nhau. Sau STOP/lỗi, master vẫn khóa tới START/PREPARE mới. Web kiểm tra thêm PWM/CAN slave sẵn sàng và slave đã khóa trước khi cho phép lại.
- Profile test nâng từ tay ±5°/kẹp ±3° lên **tay ±10°/kẹp ±5°**, HOME xen kẽ, giữ 3 giây/tư thế, 10 Hz, stepDelay20, J2=J1. Tất cả giá trị đối chiếu giới hạn robotAngle và servo/PWM gốc.
- `run_tests.py`, `run_angle_master_tests.py`: PASS. Bao gồm không chạy với HB đơn lẻ/MOVE thiếu/HB cũ/giới hạn sai/hardware lỗi; valid MOVE tự chạy; STOP và session cũ bị loại; watchdog, hai chu kỳ profile, sequence/millis wrap.
- `web_smoke.cjs`: PASS desktop/mobile, không tràn ngang/lỗi JS, PREPARE bị chặn khi slave PWM/CAN chưa sẵn sàng hoặc còn armed, STOP request/confirmation và stale. Đã xem ảnh desktop/mobile; cần đặt TEMP/TMP vào `.build/tmp` khi Chrome không khởi chạy bằng thư mục tạm mặc định.
- Build Arduino CLI bằng cấu hình IDE thực tế, esp32 2.0.17 / AVR 1.8.6 / autowp1.3.1: **Uno 12434 byte flash / 703 byte RAM; master test 281537 / 19072; master encoder/web 764937 / 47016**: PASS.
- Chưa nạp/đo CAN vật lý hoặc chạy servo thật trong phiên này. Không thay PyQt5/EXE Windows nên không cần frozen EXE smoke. Các mô tả ARM ở các mục ngày cũ bên dưới ghi nhận lịch sử trước yêu cầu thay đổi, không phải hướng dẫn vận hành bản mới.

## Sửa khởi tạo CAN one-shot — 18/11/2026

- Tái hiện lỗi **autowp-mcp2515 1.3.1**: `setNormalOneShotMode()` so sánh CANSTAT.OPMOD đã mask 0xE0 với OSM=0x08, trả FAIL dù chip đã vào normal/OSM. Bản cũ vì vậy gán canOK=false, bỏ qua gửi và polling sau setup. Các host test trước chưa liên kết driver MCP2515 nên chưa phát hiện lỗi này.
- Sửa `can_io.h` đồng bộ master/slave: normal mode, ghi riêng CANCTRL.OSM, đọc lại CANCTRL và CANSTAT để xác nhận. Không sửa thư viện dùng chung; vẫn one-shot để tránh phát lại MOVE cũ. Uno bổ sung log `[CAN] init=OK/FAILED`.
- `python tests_can101/run_can_io_test.py --library 'G:\arduino ide\thu_vien_ide\libraries\autowp-mcp2515'`: PASS. Biên dịch **mcp2515.cpp thật** cùng wrapper dự án và mô hình SPI/thanh ghi; tái hiện lỗi cũ, xác nhận normal/OSM/8 MHz–125 kbit/s, STOP TXB2, buffer bận, MOVE TXB0 và abort không hủy STOP; từ chối module vắng hoặc OSM không ghi được.
- `python tests_can101/run_tests.py`: PASS (giao thức, stop/rearm/watchdog/calibration, bus encoder 7 kênh).
- Arduino CLI dùng cấu hình Arduino IDE thực tế: ESP32-S3 **764733 byte flash / 47016 byte RAM**, Uno **12488 byte flash / 709 byte RAM**: PASS. Không thay GUI/web, không cần GUI/frozen EXE smoke cho bản sửa driver này.
- Chưa nạp board hoặc xác nhận xung CAN/SPI thực tế. Log TinyUF2 người dùng gửi trước đó chưa xác nhận master đang chạy; cần nạp đúng firmware theo board thực tế và đọc log `[BOOT] MASTER101`, `[CAN] init=OK` trước khi đo. Hướng dẫn CS/SCK/MISO, decoder SPI/CAN và kiểm tra điện áp/ACK trong README.

## Bổ sung chẩn đoán AP — 17/11/2026

- Master bắt đầu task Wi-Fi trước khi khởi tạo CAN/GPIO encoder; log ngay đầu setup, log reset reason/SDK, kiểm tra kết quả mode/APConfig/softAP, retry 3 giây. AP cấu hình explicit IP 192.168.4.1, kênh 1, không ẩn SSID. Log trạng thái vòng điều khiển mỗi 5 giây. Giữ khóa chuyển động và không thay HOME/protocol.
- Build lại bằng cấu hình/thư viện Arduino IDE thực tế: master **764521 byte flash / 47016 byte RAM**, WiFi_Test_101 **707297 byte flash / 44552 byte RAM**, esp32 2.0.17, FQBN ESP32S3 như dưới: PASS.
- Host tests CAN/encoder và web smoke desktop/mobile chạy lại PASS. Hai bản wifi_start.h có SHA256 giống nhau. Không thêm test giả lập kết quả radio vì chưa kiểm chứng được AP vật lý bằng host test.
- Log phần cứng người dùng mới tới ESP-IDF v4.4.3/scheduler, chưa có log ứng dụng; chưa xác định nguyên nhân không thấy Wi-Fi. Chưa nạp bản mới, chưa xác nhận điện thoại nhìn thấy SSID. Cần lấy log sau RESET và thử bản Wi-Fi độc lập để phân biệt lỗi board/nguồn/firmware với ngoại vi.

## Build phần cứng: PASS

Arduino CLI 1.2.0; esp32 2.0.17; Arduino AVR Boards 1.8.6. Các thư viện: autowp-mcp2515 1.3.1, WebSockets 2.7.2, Adafruit PWM Servo Driver Library 3.0.3, Adafruit BusIO 1.17.4.

| Sketch | Board | Flash | RAM tĩnh |
|---|---|---:|---:|
| code_master_101 | esp32:esp32:esp32s3, CDCOnBoot=default, USBMode=hwcdc, UploadMode=default | 762325 byte | 47008 byte |
| code_slave_101 | arduino:avr:uno | 12274 byte | 710 byte |

Uno còn 1338 byte SRAM ngoài các biến tĩnh để dùng stack/heap. Sketch Uno không dùng String/malloc trong vòng lặp. Số RAM không thay thế thử tải phần cứng.

## Kiểm thử C: PASS

`python tests_can101/run_tests.py` biên dịch các file C thật bằng GCC C11 với `-Wall -Wextra -Werror -pedantic`:

- Chuỗi MOVE đúng, parser từ chối thiếu/thừa trường, sai J2, quá giới hạn, quá dài, thiếu LF.
- CRC CCITT-FALSE vector chuẩn và đổi từng bit của một packet đều không được chấp nhận.
- Ghép gói, mất từng fragment, đảo thứ tự, session sai, duplicate/replay, wrap sequence 255→0, assembly timeout.
- STOP hủy mục tiêu, không bước tiếp; heartbeat không tự ARM; cần heartbeat mới đúng token và thao tác ARM; watchdog cả heartbeat và MOVE (heartbeat một mình không giữ cho phép chuyển động).
- Mục tiêu mới nhất thay mục tiêu cũ, nội suy không chặn, kẹp chạy sau tay, tràn millis.
- Zero khởi động, qua 0°/360°, mapping 7→8 và giới hạn vai; lỗi encoder thứ 7 khóa và chỉ rearm thủ công.
- Mô hình cạnh SDA/SCL 7 kênh: dữ liệu riêng, ACK/NACK, repeated START/STOP, SDA/SCL kẹt và hồi phục.
- Xác nhận protocol.c/.h và can_io.h giống nhau byte-for-byte giữa master/slave.

## Web smoke: PASS

`node tests_can101/web_smoke.cjs`, Playwright 1.56.1 + Chrome headless, desktop 1200×950 và mobile 390×844:

- Không có lỗi JavaScript, không tràn ngang toàn trang trên mobile; đã xem ảnh desktop/mobile.
- Đúng mapping J1/J2 và bảy encoder, phân biệt target/PWM slave.
- STOP gửi lệnh nhưng chỉ báo xác nhận khi slave báo khóa; PREPARE chỉ sẵn sàng khi đủ zero/cảm biến/CAN.
- Lỗi nam châm, mất CAN và dữ liệu quá hạn: cảnh báo/ẩn dữ liệu, chặn thao tác cho phép.

WebSocket phía trình duyệt được giả lập, chưa kiểm tra Wi-Fi/WebSocket trên board thật.

## Đối chiếu source Uno

Đã đọc và kiểm tra parser, baud, bảng HOME/chiều/giới hạn của `E:\code_robot6_dof\code_uno_robot_6_dof\ArmRobot.ino`. SHA256 trước/sau: `440583044e1b0e7e6fb263a7a238614a4fe5b1a09d09fd795cda5b811f23dc61`. Code gốc không sửa. Kiểm tra mọi góc nguyên trong các giới hạn gửi đều nằm trong giới hạn servo/PWM của source đó.

## Chưa xác nhận trên phần cứng

Chưa nạp board, chưa đo CAN vật lý/termination/chuyển mức SPI, thời gian dừng cơ khí, nhiễu nguồn, độ ổn định AP dưới tải, GPIO35 trên biến thể board thực tế, chiều khớp/tỉ số truyền hoặc hiệu chuẩn PWM servo. Cần thử từng khớp nhỏ từ HOME, rút CAN, tắt master, tháo encoder, nhấn STOP web/nút dây, và kiểm tra không tự chạy lại trước khi vận hành robot.

Chỉ bổ sung firmware và web nhúng, không thay đổi PyQt5/EXE Windows; không cần frozen EXE smoke cho thay đổi này. Build output, npm packages, screenshots kiểm thử và log chỉ nằm trong `.build/`, không đưa vào Git.
