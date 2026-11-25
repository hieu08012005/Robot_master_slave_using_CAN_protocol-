# CAN Robot 101 — phiên bản 1

MCP2515 8 MHz, 125 kbit/s, standard CAN 11-bit ID. Reject extended/RTR/error frames. Hai node chỉ dùng giao thức này trên bus. Không hỗ trợ nhiều master hoặc bus không tin cậy; session/sequence/CRC chống lỗi/trễ/lặp ngẫu nhiên, không xác thực chống tấn công.

| ID | Hướng | DLC / nội dung |
|---|---|---|
| 0x080 STOP | Master → Uno | 2: `E5 7A`. Luôn khóa, không cần session. Chu kỳ lặp khi khóa 50 ms |
| 0x100 heartbeat | Master → Uno | 4: version=1, token low, token high, hbSequence |
| 0x200 MOVE fragment | Master → Uno | 5…8: token low, token high, moveSequence, fragmentIndex/end, 1…4 byte payload |
| 0x300 status | Uno → Master | 8: version=1, token low/high, armed(0/1), reason, last accepted moveSequence, MCP error flags, pwmOK(0/1) |
| 0x301 angles A | Uno → Master | 8: telemetrySequence, phase=0, J0/J1/J2/J3 (int8), token low/high |
| 0x302 angles B | Uno → Master | 8: telemetrySequence, phase=1, J4/J5/J6/J7 (int8), token low/high |

STATUS ~100 ms; A/B tối thiểu 20 ms giữa các gói, cùng sequence và snapshot. Master chỉ cập nhật đủ 8 góc khi nhận cặp A/B cùng token/sequence; quá 500 ms thì ẩn góc cũ. `last accepted moveSequence` chỉ xác nhận Uno chấp nhận mục tiêu, không phải robot tới đích.

MOVE payload = nguyên chuỗi ASCII `MOVE ... stepDelay\n` + CRC16 hai byte low/high. CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF, không reflect, xorout=0) tính trên toàn chuỗi kể cả LF. Vector `123456789` → `0x29B1`.

Fragment index ở bit0…6, bắt đầu 0; bit7=1 đánh dấu gói cuối. Gói chưa cuối bắt buộc DLC8 (4 byte payload). Tối đa 63 byte ASCII, buffer 66 byte gồm CRC. Sequence 8 bit tăng mỗi chuỗi; nhận mới khi delta modulo 256 trong 1…127. Gói index0 tiêu thụ sequence ngay cả khi chuỗi sau đó lỗi, tránh phát lại chuỗi lỗi. Một chuỗi phải hoàn tất trong 150 ms; thiếu/đảo gói không thực hiện một phần lệnh. Chuỗi mới thay chuỗi đang ghép; chỉ khi CRC và parser hợp lệ mới chuyển sang mục tiêu servo.

Parser yêu cầu đúng `MOVE`, 9 số nguyên, dấu cách đúng vị trí, LF cuối duy nhất; stepDelay 5…40, đủ giới hạn góc, J2=J1. Không dùng `String`/malloc trên Uno và không dùng `sscanf` không kiểm tra kết quả như code tham chiếu.

Token uint16 do Uno quản lý: tăng và lưu EEPROM địa chỉ **0–1** lúc boot và mỗi chuyển từ armed sang locked. Khi token đổi, heartbeat và MOVE phiên cũ không hợp lệ. Bộ ghép bị xóa khi STOP; tự mở khóa bằng MOVE giữ trạng thái sequence để tránh nhận lại packet cũ. EEPROM chỉ ghi khi chuyển trạng thái/boot, không ghi mỗi vòng. Cần dành riêng 2 byte này; token quay vòng sau 65536 lần, đây không phải số phiên bảo mật.

Heartbeat có sequence riêng, chỉ refresh khi token đúng và sequence mới. Bản 23/11/2026 không cần ARM D4: slave tự bật PWM khi nhận MOVE đầy đủ/đúng CRC/sequence/token/giới hạn, heartbeat mới trong 300 ms và CAN/PWM tốt. Master phải gửi MOVE cả khi armed=0 để bắt đầu; master cũ cần cập nhật. Heartbeat đơn lẻ không mở khóa. STOP D3 mặc định tắt (USE_PHYSICAL_STOP=0), có thể bật tùy chọn NC. Sau STOP/lỗi, master giữ latch tới START/PREPARE mới; slave cần MOVE hợp lệ phiên hiện tại để chạy lại. Watchdog kiểm tra cả heartbeat và MOVE mới trong 500 ms.

Bản 25/11/2026 giữ nguyên byte frame, thêm tự bắt đầu một lần mỗi boot sau điều kiện sẵn sàng 3 giây. STOP/lỗi hủy lần tự bắt đầu; không tự tiếp tục khi reconnect. Hai master gửi delay=40; parser vẫn nhận 5…40, slave áp dụng `max(delay, SLAVE_MIN_STEP_MS)` (mặc định 40 ms) và chia 1°/bước cho cả J7 sau khi tay tới đích. Master encoder hủy packet gửi dở quá 100 ms; lần tự bắt đầu gửi HOME, chờ armed và giữ HOME 3 giây trước khi theo encoder. Xem hướng dẫn vận hành ở thư mục cha.

Reason: 0=armed, 1=boot, 2=STOP, 3=timeout, 4=CAN/protocol error, 5=sensor (dự phòng; master hiện phát STOP chung), 6=PWM fault. STOP không thay đổi chuỗi MOVE; nó là CAN control ID riêng.

MCP2515 dùng one-shot mode; TXB0 cho dữ liệu thường, TXB2 dành STOP. Hủy TXB0 khi khóa. Không giả định API send thành công nghĩa là node kia đã nhận: status/heartbeat/MOVE watchdog là cơ chế kiểm tra đầu cuối. Slave không chờ ACK trước mỗi bước servo và không tự mở khóa sau bus recovery.
