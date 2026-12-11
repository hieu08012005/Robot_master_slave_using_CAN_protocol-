# Master test góc CAN — ESP32-S3 → Uno code_slave_101

**25/11/2026:** mặc định tự bắt đầu một lần sau slave tốt liên tục 3 giây, không cần gõ START lần đầu. HOME 3 giây rồi thử từng khớp; 1°/40 ms, kẹp cũng chia bước. STOP/lỗi hủy tự chạy. Xem [hướng dẫn đầy đủ](../../../docs/archive/can101-operation.md).

Mở **Master_CAN_Angle_Test.ino** trong Arduino IDE và nạp cho ESP32-S3. Slave Uno dùng **code_slave_101/code_slave_101.ino**, không dùng Receiver_Test của bài tutorial. Bản này không cần encoder, Wi-Fi, WebSocket hoặc máy tính phát góc; ESP32 tự tạo chuỗi tư thế sau điều kiện chờ tự bắt đầu ở lần boot; sau STOP/lỗi cần cho phép lại.

**Sửa mất Serial ngày 23/11/2026:** bản trước truyền ngược chân vào `Serial.begin()`. Thứ tự đúng là `Serial.begin(115200, SERIAL_8N1, TEST_UART_RX, TEST_UART_TX)` (**RX44 trước TX43**). Lỗi cũ có thể khiến chỉ thấy ROM nhưng không thấy log ứng dụng và không gửi START được qua cổng USB–UART. Đã sửa trong sketch này; cần upload lại bản mới. Không đổi cổng USB/board/CDC chỉ vì lỗi code này. Khi chỉ thấy ROM lúc RESET, chưa đủ kết luận board bị reset lặp.

Sau nạp, mở đúng COM USB–UART, 115200, nhấn RESET: phải thấy `[BOOT] MASTER_CAN_ANGLE_TEST` và `[STATE]` mỗi giây. Chờ slave tốt 3 giây sẽ có `[AUTO]`; START + Newline dùng khi cần cho phép lại sẽ có `[READY]`. Nếu vẫn chưa có log, có thể nạp [Serial_Boot_Test](../Serial_Boot_Test/README.md) để kiểm tra riêng `[ALIVE]` và `[RX] START` trước khi trở lại master test.

## Chân và tốc độ

| Tín hiệu MCP2515 | ESP32-S3 master | Uno slave (giữ code_slave_101) |
|---|---:|---:|
| CS | GPIO10 | D10 |
| SI/MOSI | GPIO11 | D11 |
| SO/MISO | GPIO13 | D12 |
| SCK | GPIO12 | D13 |
| INT | Không nối | Không nối |
| VCC | 5 V cho module TJA1050 5 V | 5 V |
| GND | GND chung | GND chung |

**CAN 125000 bit/s, MCP2515 thạch anh 8 MHz, SPI 1 MHz.** Logic analyzer chọn **125000**, không phải 500000 của tutorial. Dùng thư viện **autowp-mcp2515 1.3.1**. `can_io.h` đã có bản sửa xác nhận normal/one-shot, giống hệt slave; không sửa thư viện cài chung.

ESP32 dùng chuyển mức **phù hợp SPI push-pull** giữa 3.3 V và module 5 V, đặc biệt MISO phải hạ về 3.3 V; không nối MISO 5 V trực tiếp vào ESP32. Kiểm tra schematic nếu module đã tích hợp chuyển mức. Hai module nối CANH↔CANH, CANL↔CANL, GND chung; 120 Ω giữa H/L ở mỗi đầu (tổng thường ~60 Ω khi tắt nguồn). Servo dùng nguồn riêng phù hợp, chung GND.

Slave giữ các dây đã hướng dẫn: PCA9685 SDA=A4/SCL=A5, OE=D5 với pull-up ngoài 10 kΩ; không cần nút ARM D4 hoặc STOP D3 mặc định. `slave_config.h` có `USE_PHYSICAL_STOP=0`; để D3/D4 trống được. Nếu bật STOP D3, cần nối tiếp điểm NC D3–GND.

## Nạp và chạy

1. Đặt robot ở HOME cơ khí tương ứng code cũ trước khi bật. Các góc servo HOME vẫn **83,100,100,83,82,82,82,84**. Slave boot nạp HOME vào PWM nhưng giữ OE HIGH tới khi nhận lệnh góc CAN hợp lệ và heartbeat mới.
2. Nạp **code_slave_101** cho Uno; Serial 115200 phải có `[CAN] init=OK`. Nếu Uno đang chạy Receiver_Test 500 kbit/s thì phải nạp lại slave này.
3. Nạp Master_CAN_Angle_Test cho board ESP32-S3 thực tế của bạn. Với DevKit đang dùng: **ESP32S3 Dev Module**, đúng flash/PSRAM, **USB CDC On Boot Disabled**, cổng **USB–UART** (UART0 TX43/RX44). Serial Monitor **115200**, chọn kết thúc dòng **Newline** hoặc **Both NL & CR**.
4. Sau RESET, xem `[BOOT] MASTER_CAN_ANGLE_TEST`, `[CAN] init=OK profile=VALID` và `[SLAVE] ... PWM=1 err=0x00`. Chưa có status 0x300 thì master chưa cho phép chạy. Nếu chỉ thấy `Project name: tinyuf2`, chưa thấy sketch này đang chạy.
5. Chờ slave sẵn sàng liên tục **3 giây**, không cần gõ START. Master tự báo `[AUTO]` và **STARTING**, gửi heartbeat + HOME khi có status slave tốt. Slave tự bật PWM sau lệnh hợp lệ, master nhận `armed=1` rồi chuyển **RUNNING**. Không cần nút ở Uno. Phải nạp lại cả hai bản mới; master cũ chỉ gửi MOVE sau ARM sẽ chờ mãi.
6. Đầu tiên giữ HOME 3 giây, sau đó lần lượt thử từng khớp theo bảng dưới; chuỗi tự lặp. Không cần gõ thêm lệnh để đổi tư thế.
7. Gõ **STOP** rồi Enter, hoặc gửi ký tự **!** (không cần Enter) để master khóa, hủy gói chuyển động đang chờ và yêu cầu STOP qua CAN. STOP D3 chỉ hoạt động khi bật tùy chọn trong slave_config.h. Sau khi xử lý lỗi/dừng, cần **START mới**; slave nhận lệnh CAN hợp lệ mới để chạy. Heartbeat đơn lẻ không mở khóa.

`?` rồi Enter in hướng dẫn. START khi đang chạy bị từ chối, không làm khớp đột ngột bắt đầu chu kỳ lại. Serial parser không chờ kết thúc dòng để tiếp tục phục vụ CAN; lệnh dài quá 15 ký tự bị bỏ qua.

## Các góc gửi

Đây là **robotAngle tương đối**, HOME=0; không phải góc servo tuyệt đối. Mỗi lần chỉ thử **một khớp logic**, riêng vai có hai servo luôn `J2=J1`. Xen giữa các tư thế lệch luôn có HOME. Mỗi tư thế giữ **3 giây**, mục tiêu lặp **10 Hz**, `stepDelay=40 ms` (servo chính nội suy 1°/bước).

| Khớp thử | Độ lệch thử | Giới hạn robotAngle của slave |
|---|---:|---:|
| J0 | +10°, -10° | -80…97° |
| J1 và J2 cùng nhau | +10°, -10° | -30…30° |
| J3 | +10°, -10° | -43…67° |
| J4 | +10°, -10° | -73…91° |
| J5 | +10°, -10° | -77…78° |
| J6 | +10°, -10° | -74…89° |
| J7 kẹp | +5°, -5° | -76…87° |

Ví dụ đầu chu kỳ:

```text
MOVE 0 0 0 0 0 0 0 0 40
MOVE 10 0 0 0 0 0 0 0 40
MOVE 0 0 0 0 0 0 0 0 40
MOVE -10 0 0 0 0 0 0 0 40
MOVE 0 0 0 0 0 0 0 0 40
MOVE 0 10 10 0 0 0 0 0 40
...
```

Chu kỳ có 28 tư thế, dài khoảng **84 giây**, quay về HOME giữa hai khớp/hai chiều. Có kiểm tra `pose_valid()` cho cả bảng và mỗi gói tạo ra. `test_config.h` giữ biên độ test chính 1…10°, kẹp 1…5° để tránh vô tình tăng quá xa. Giới hạn phần mềm đã được đối chiếu với bảng servo của code Uno; vẫn cần xác nhận lắp cơ khí/chiều servo/HOME đúng vì code không kiểm tra được va chạm. Kẹp J7 nay nội suy 1° mỗi 40 ms sau khi tay đến mục tiêu; code gốc đặt kẹp trực tiếp.

## Frame và kiểm tra slave nhận được

- 0x100: heartbeat mới mỗi 100 ms khi STARTING/RUNNING.
- 0x200: dòng MOVE + CRC16, phân mảnh session/token/sequence giống hệt slave. Mỗi snapshot khoảng 100 ms, cách fragment tối thiểu 3 ms.
- 0x080: STOP E5 7A mỗi 50 ms khi LOCKED.
- 0x300: slave trả armed/reason/sequence MOVE đã nhận/error/PWM.
- 0x301/0x302: slave trả góc **lệnh PWM**; Serial in `[SLAVE PWM angles]` khi cả hai nửa và status còn mới.

`[TARGET]` cho biết mục tiêu master tạo, không tự chứng minh slave đã nhận. Khi chạy tốt, `[SLAVE] acceptedSeq` thay đổi và `[SLAVE PWM angles]` đi theo mục tiêu. Góc PWM phản hồi là trạng thái lệnh của Uno, **chưa đo góc thực của servo**; cần quan sát cơ cấu để xác nhận servo chạy.

TEST_AUTO_START_ON_BOOT=0 trong test_config.h tắt tự bắt đầu. STOP/! hủy cả lần tự bắt đầu đang chờ; sau lỗi cần START mới.

Master khóa khi mất status quá 500 ms, session slave đổi, slave báo khóa/lỗi, CAN lỗi hoặc packet chờ quá 100 ms. Slave tiếp tục có watchdog **500 ms cả heartbeat và MOVE hoàn chỉnh**. Không gửi lịch sử tư thế; một packet giữ snapshot nhất quán, gói tiếp theo dùng mục tiêu mới nhất. Bộ đệm bị kẹt quá hạn bị hủy thay vì gửi lại khi dây nối lại. Mất CAN khiến STOP từ master cũng có thể không tới slave, nên slave dùng watchdog và nút dừng tại chỗ.

`masterReason`: 0=sẵn sàng/chạy, 1=boot, 2=STOP người dùng, 3=mất status, 4=session đổi, 5=slave khóa, 6=slave CAN/PWM lỗi, 7=CAN/buffer lỗi, 8=profile lỗi. `SLAVE reason`: 0=armed, 1=boot, 2=STOP, 3=watchdog, 4=CAN, 5=sensor (reserved), 6=PWM. Nếu `PWM=0`, kiểm tra PCA9685/nguồn/I²C; không thể khắc phục bằng tăng góc gửi.

STOP của firmware giữ setpoint PWM cuối, không bảo đảm tải đã dừng cơ khí và không cắt nguồn servo. Giữ nút dừng phần cứng theo bố trí của hệ thống khi test.

## Mã nguồn và kiểm thử

- `test_master.c/.h`: profile và trạng thái test, không phụ thuộc Arduino.
- `protocol.c/.h`, `can_io.h`: copy nguyên từ slave để giữ giao thức/driver đồng nhất.
- `.ino`: SPI/Serial và nhận status/telemetry, không có Wi-Fi/encoder.
- Host test: `python firmware/tests/run_angle_master_tests.py` từ thư mục gốc. Liên kết master test với `protocol.c`, `slave_state.c` thật của slave; đi hết chu kỳ, góc servo trong giới hạn gốc, CRC/session, nội suy, STOP/START và tự chạy từ MOVE, mất status/MOVE, slave reset, buffer kẹt, tràn sequence/millis.

Kiểm chứng ngày **25/11/2026**:

- `run_angle_master_tests.py`: PASS, gồm hai chu kỳ đầy đủ qua code slave thật (một lượt đi qua tràn millis), sequence wrap, dừng/rearm và các lỗi kể trên.
- `run_tests.py`: PASS (giao thức CAN, slave/master gốc và bus encoder 7 kênh).
- Arduino CLI / esp32 **2.0.17** / autowp-mcp2515 **1.3.1**, FQBN `esp32:esp32:esp32s3:CDCOnBoot=default,USBMode=hwcdc,UploadMode=default`: build PASS, **281945 byte flash / 19080 byte RAM**.
- Đối chiếu protocol.c/.h và can_io.h giống hệt slave.

Chưa nạp board hoặc xác nhận cơ khí/CAN vật lý trong phiên này. Đã cập nhật slave để tự chạy khi nhận MOVE hợp lệ và bỏ nút, không đổi HOME/giới hạn gốc; không đổi GUI Windows; không cần GUI/frozen EXE smoke cho sketch riêng này. Build output chỉ ở `.build/`, không đưa vào Git.
