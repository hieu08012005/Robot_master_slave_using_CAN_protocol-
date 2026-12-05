# ESP32-S3 UART101 — không Wi-Fi

## Nút vật lý

[Sơ đồ chân và trình tự thao tác](../../../HUONG_DAN_APP_UART_CAN.md#nút-vật-lý-trên-master-và-slave). GPIO4 đọc START NO, GPIO5 đọc STOP NC, GPIO6 đọc dừng khẩn NC. START báo sự kiện để app chạy chế độ đang chọn. STOP và dừng khẩn khóa trên ESP32 và hủy lệnh đang chờ.

UART101 status v1 thêm object `buttons` gồm `masterStartCount`, `masterStopCount` (`uint32`), `masterStop`, `masterEstop`, `slaveEstop`, `slavePermit`, `slaveButtonsFresh` (0/1). App dùng bản tin đầu làm mốc bộ đếm; đọc nhấn START mới một lần. Master nhận nút Uno từ CAN `0x305` DLC4, `[version, tokenLow, tokenHigh, flags]`, bit0 là E-stop, bit1 là quyền chạy. Chỉ dùng trạng thái cùng token và mới dưới 500 ms. Master từ chối START chuyển động khi thiếu quyền. START SOURCE/ghi giữ yên dùng cho nguồn góc khi slave không cần chuyển động.

CAN `0x080` vẫn dùng `E5 7A` để giữ trạng thái dừng định kỳ. Khung ba byte `E5 7A 01` thu hồi cả quyền CHO PHÉP chưa dùng. Khung này được ưu tiên khi STOP hoặc mất phiên đang chạy. Uno mới nhận cả hai dạng.

## Lấy lại mốc master qua app — 05/12/2026

Nút **Lấy lại mốc master** trên app gửi `@C boot epoch seq ZERO_MASTER*XX\n` qua UART 115200/8N1. `XX` là XOR các byte giữa `@` và `*`. Phải đúng phiên, seq mới, master đang khóa, slave chưa armed và dữ liệu 7 encoder tốt, mới. Trong lúc lấy mốc, master khóa START và giữ luồng dừng CAN hiện có. Chỉ ESP32 và app cần cập nhật. Chế độ Internet – Master cũng gửi trực tiếp lệnh này trên UART cục bộ của ESP32.

ESP32 lấy 50 mẫu yên tại nhịp 20 ms, dùng cùng cách lấy trung bình quanh điểm cuộn 4095→0 như khi boot. Chiều, gain và scale kẹp đã đặt được giữ. STOP hủy lấy mốc đang chạy. Nếu chưa đủ mẫu ổn định sau 10 giây, firmware báo hết hạn và yêu cầu thử lại. Mốc mới lưu trong RAM.

Khung trạng thái v1 thêm `masterZero` (`0` chờ lệnh, `1` đang lấy mẫu, `2` xong, `3` hết hạn, `4` đã hủy), và `masterZeroRevision` (`uint32`, tăng khi chấp nhận yêu cầu). Dùng `zero` hiện có để hiện tiến độ 0…50. App kiểm tra phiên và chờ revision đổi để xác nhận có nhận yêu cầu. Firmware cũ vẫn hiển thị trên app, nút lấy mốc chỉ bật khi khung trạng thái có trường hỗ trợ.

## Chẩn đoán slave RX và sửa đọc CAN — 28/11/2026

Nạp lại cả master và Uno từ repo này để có bản sửa RX rollover; xem [phân tích/log slave](../code_slave_101/README.md). Khi RXB1 còn mảnh cũ và RXB0 nhận thêm mảnh mới, wrapper cũ ưu tiên RXB0 có thể đảo thứ tự. Wrapper mới giữ ưu tiên cho mảnh RXB1 đang chờ. Đã tái hiện và kiểm tra với driver MCP2515 thật + mô hình SPI, chưa kiểm chứng trên robot thật.

Uno mới gửi snapshot lỗi ID `0x304`, DLC8 `[v,tokenLow,tokenHigh,fault,seq,got,need,EFLG]`. Master log `[SLAVE RX] token=... fault=ORDER/CRC/POSE/... seq=... got=... need=... CAN=0xNN`. Đây chỉ là chẩn đoán, không gia hạn heartbeat hoặc tác động rearm/lease. Một snapshot chờ khi UART nghẽn, lọc frame lặp cùng token trong1 giây. Giữ log session hiện có. App đang dùng sẽ hiển thị dòng text này, không cần thay EXE.

## Quỹ đạo — 28/11/2026

Dùng app mới và Uno mới; xem [hướng dẫn thao tác](../../../HUONG_DAN_QUY_DAO.md). Bổ sung `START RECORD_HOLD`, `START RECORD_FOLLOW`, `START PLAYBACK` trong cùng khung `@C boot epoch seq ...*XX`. HOLD giữ slave locked, phát STOP CAN như khi khóa và chỉ lấy mẫu encoder; không về HOME. FOLLOW về/giữ HOME trước khi ghi. PLAYBACK về HOME rồi tới điểm đầu bằng MOVE cũ; khi đã tới điểm đầu mới đặt `playbackReady=1` và phát TRACK. `TRACK J0 J1 J2 J3 J4 J5 J6 J7 40` có cùng kiểm tra giới hạn/J2 như MOVE, chỉ được nhận trong PLAYBACK. TRACK mới cần tới trong 500 ms sau HOME; HB vẫn riêng 100 ms, timeout 500 ms.

Mẫu gửi lên PC: `@R boot epoch sequence millis J0 J1 J3 J4 J5 J6 J7*XX\n`, XOR phần giữa `@` và `*`, sequence bắt đầu 0 mỗi lần ghi. Chu kỳ 20 ms, chỉ sau HOME trong FOLLOW. Đã áp dụng zero/gain/chiều/scale/giới hạn. Nếu UART không đủ chỗ, bỏ mẫu và tăng sequence/`recordDrops`; app phát hiện, hủy bản thiếu mẫu. Không log từng mẫu. Status khi ghi 5 Hz, còn lại 10 Hz. Lỗi định dạng UART được gom đếm tối đa một dòng/giây, không gia hạn watchdog.

Telemetry thêm `trajectoryVersion=1`, `slaveTrack`, `recording`, `recordDrops`, `playbackReady` và metadata `encoderDirections[7]`, `encoderGains[7]`, `encoderZero[7]`. State thêm `RECORDING` cho HOLD; source thêm ba chế độ trên. Các trường cũ giữ nguyên. Đổi scale bị từ chối trong khi ghi/phát để bản ghi có một cấu hình ánh xạ nhất quán.

CAN bổ sung ID `0x210` TRACK (cùng cấu trúc fragment/CRC16/session của MOVE, delay bắt buộc40) và `0x303` capabilities, DLC4 `[v, tokenLow, tokenHigh, flags]`, bit0 có TRACK. Capability cần cùng token status và mới <1500 ms. Không quảng bá khả năng thì không cho START PLAYBACK. Giao thức MOVE/S-curve của các chế độ cũ giữ nguyên. HOLD giám sát status, CAN, PWM, trạng thái armed, phiên slave, cảm biến và PC heartbeat; lỗi dừng bản ghi.

## Scale encoder kẹp từ app — 28/11/2026

App Robot6DOF mới có nhóm **Biên độ encoder kẹp**, ô hệ số và nút **Áp dụng scale**. Kết nối UART, nhập hệ số rồi bấm áp dụng. Dòng “Master đang áp dụng ×…” lấy từ telemetry xác nhận của ESP32. Chọn chế độ **Theo7 encoder** để dùng hệ số này cho kẹp.

Khoảng chỉnh0,10…10,00, mặc định1,00 sau reset master. Ví dụ×3 đổi góc bóp khoảng10° thành góc lệnh khoảng30°. Công thức E7 là góc tương đối zero × chiều encoder × `ENCODER_GAINS[6]` × scale giao diện, sau đó chặn góc J7 trong[-76,87] theo cấu hình hiện tại. Scale điều chỉnh biên độ ánh xạ, `SPEED_SCALE` ở Uno điều chỉnh thời gian chuyển động. Hệ số chỉ nằm trong RAM, cần áp dụng lại sau reset. Đổi scale khi đang theo encoder sẽ tạo đích kẹp mới ở lần lấy mẫu tiếp theo. S-curve slave xử lý đích theo lịch đang dùng. Hệ số không thay đổi zero hoặc bật lại chuyển động đã khóa.

Nạp `code_master_uart_101.ino` mới cho ESP32-S3 và dùng EXE Robot6DOF đã build lại. Bản app mới vẫn đọc được telemetry master cũ nhưng tắt nút áp dụng nếu thiếu trường hỗ trợ. Khi nạp lại, kiểm tra các tùy chỉnh `ENCODER_DIRECTIONS` bạn đã dùng cho robot.

**28/11/2026:** dòng `[SLAVE SESSION]` được giữ lại trong bộ nhớ khi UART chưa đủ chỗ rồi gửi sau, thay vì bỏ mất. Nguyên nhânreason được lưu ngay tại lần đổi phiên, các status STOP sau đó không ghi đè bản ghi này. Uno mới sửa snapshot CH1/CH2 để tránh gửi telemetry J2 khác J1 trong khoảng cập nhật PWM lệch nhau một vòng lặp. Nạp cả hai firmware để có bản telemetry và log mới. App tiếp tục kiểm tra J2=J1 và XOR.

**27/11/2026:** master bổ sung log `[SLAVE SESSION] old -> new reason=N CAN=0xNN PWM=N` khi mã phiên slave đổi trong lúc START/chạy, nếu đủ chỗ TX UART. reason1 khởi động,2 STOP,3 watchdog,4 CAN/gói MOVE,6 PWM. Cần nạp lại master để có log này. Uno S-curve mới sửa tốc độ I²C bị thư viện reset, chia giao dịch PWM để phục vụ CAN giữa các lần ghi và log nguyên nhân khóa đầu tiên. Xem [bản sửa slave](../code_slave_101/README.md). Các ghi chú bước1° dưới đây là lịch sử trước S-curve.

Firmware cho app laptop `Robot6DOF.exe` bản 26/11/2026. Cắm USB-UART; 115200/8N1, RX44/TX43, USB CDC On Boot Disabled. Thư viện autowp-mcp2515; ESP32 Arduino 2.0.17 đã compile. Dùng Uno `code_slave_101` bản sàn bước 20 ms, CAN125k/8MHz. Giữ HOME servo cũ. Không flash sketch master lên Uno.

**Cập nhật phản hồi encoder:** nạp lại cả master và Uno. Encoder vẫn lấy mẫu 20 ms, gửi pose CAN mỗi 50 ms, giãn fragment 1 ms; khi theo encoder yêu cầu bước 1°/20 ms như mặc định Uno gốc. HOME/MANUAL/AUTO vẫn yêu cầu 40 ms. Chỉ nạp master sẽ còn bị Uno bản cũ ép 40 ms. Boot in `[TIMING] encoderStep=20 ms CANpose=50 ms; HOME/test step=40 ms`. UART0 cấu hình TX ring buffer 2048 byte trước begin; snapshot trạng thái chỉ ghi khi đủ chỗ (kèm dự phòng overhead), bỏ snapshot lúc nghẽn, không chờ truyền cả dòng trong vòng điều khiển. Không tăng baud/đổi protocol. App EXE hiện tại dùng được; watchdog 500 ms không đổi.

Không tự chạy khi boot/kết nối: app phải gửi START có checksum, boot/session đúng. Sau START, về HOME, chờ telemetry góc lệnh 0 và giữ 3 giây; quá 15 giây thì khóa. Chế độ ENCODER lấy mốc sau boot 3 giây + 50 mẫu yên; MANUAL/AUTO không cần encoder tốt. AUTO từng khớp ±10°, kẹp ±5°. STOP hoặc lỗi giữ khóa tới START mới.

Chân: MCP2515 CS10/MOSI11/SCK12/MISO13; AS5600 SDA20/21/47/48/45/0/35, SCL19. GPIO35 cần phù hợp loại bộ nhớ module. Giữ phần nguồn/chuyển mức từ hệ CAN đang hoạt động. Không đưa logic 5 V vào ESP32.

## Giao thức UART v1

ASCII, LF kết thúc, CR trước LF được bỏ qua. `@payload*XX\n`, XX là XOR của từng byte payload, 2 ký tự hex. Ví dụ dưới đây là mẫu cú pháp; phải tính checksum thật, không gửi chữ XX.

```
@C boot epoch seq START ENCODER*XX\n
@C boot epoch seq START MANUAL*XX\n
@C boot epoch seq START AUTO*XX\n
@C boot epoch seq HB*XX\n
@C boot epoch seq MOVE J0 J1 J2 J3 J4 J5 J6 J7 40*XX\n
@C boot epoch seq GRIP_SCALE 3.00*XX\n
!
```

- Lấy boot/epoch hiện tại từ telemetry. Tất cả là uint32; seq tăng, so sánh vòng nửa miền. Boot sinh ngẫu nhiên khi khởi động; epoch đổi khi khóa hoặc STOP. Khung phiên cũ/seq trùng/lùi bị bỏ qua.
- GRIP_SCALE nhận số hữu hạn0,1…10, giữ độ phân giải0,01. Áp dụng khi đang khóa hoặc chạy, dùng cùng checksum/boot/epoch/seq. Lệnh cấu hình không tạo phiên chạy và không thay heartbeat. Telemetry có thêm trường số tùy chọn `gripperScale` là hệ số đang áp dụng. App dùng một mailbox đích mới nhất cho cấu hình, hủy lệnh chưa gửi khi STOP/ngắt kết nối/đổi phiên/dữ liệu cũ. Kết nối lại không tự phát lại scale.
- START chỉ nhận khi slave locked, status mới <300 ms, PWM/CAN tốt. ENCODER cần zero=50 và cảm biến tốt; các test không phụ thuộc encoder.
- Byte **!** là STOP vô điều kiện, không cần checksum, có hiệu lực kể cả giữa khung. App phát `!\n`. Trong trạng thái LOCKED master tiếp tục phát STOP CAN mỗi 50 ms.
- App gửi HB mỗi 100 ms khi đã yêu cầu START. Master khóa khi quá 500 ms không có HB hợp lệ. Chế độ MANUAL yêu cầu MOVE mới trong 500 ms sau HOME; chỉ giữ giá trị mới nhất, không hàng đợi chuyển động. MOVE không thay HB.
- MOVE có 8 trường nguyên, J2=J1; giới hạn giống slave. Không gửi raw MOVE, NMEA DAT/HB/EMG hoặc START trần vào firmware này.
- Dòng nhận tối đa 150 ký tự, checksum/số/giới hạn đều được kiểm tra. Khung hỏng không gia hạn watchdog.

## Telemetry 10 Hz

`@{JSON}*XX\n`, cùng XOR. Các log `[BOOT]`, `[START]`, `[HOME]`, `[UART]` là dòng text ngoài khung, không dùng làm tín hiệu cho phép chạy.

| Trường | Ý nghĩa |
|---|---|
| v, kind | 1, "state" |
| boot, epoch, t | Phiên boot, phiên điều khiển, millis uint32 |
| ack, reply | seq lệnh hợp lệ cú pháp gần nhất; OK/REJECTED/STOPPED/IDLE. ack không xác nhận motor đã tới đích. |
| state, source | LOCKED/STARTING/RUNNING; ENCODER/MANUAL/AUTO |
| why | Nguyên nhân khóa đầu tiên; NONE sau START thành công |
| can, err | Init MCP thành công; EFLG MCP2515 |
| slave, pwm, armed, slaveReason | Status slave mới <500 ms; PWM OK; đang cho phép bước; lý do slave khóa |
| zero, home | Số mẫu zero /50; đang về hoặc giữ HOME |
| valid[7], raw[7] | AS5600 0=OK,1=I2C_ERR,2=NO_MAG,3=MAG_WEAK,4=MAG_STRONG; raw 0…4095 |
| target[8] | Góc đích robotAngle, J2=J1 |
| angles[8], anglesFresh | Góc lệnh PWM hiện tại Uno báo về, J2=J1; cặp telemetry mới <500 ms |

Các góc slave không phải phản hồi cảm biến vị trí thực. STOP giữ lệnh PWM cuối, không cắt nguồn. HOME lần bật PWM đầu không biết tư thế cơ khí thực; đặt slave gần HOME trước START.

CAN giữ nguyên ID/protocol slave: STOP080, HB100, MOVE200 phân mảnh+CRC16, status300, angles301/302. `can_io.h` dùng one-shot TX, bỏ lệnh chờ khi STOP; không tự phát lại chuyển động sau lỗi.

Module: `pc_protocol.c/h` parser UART; `test_master.c/h` session/CAN và profile; `master_control.c/h` zero/map encoder; `as5600.c/h`, `soft_i2c_parallel.c/h`, `platform_esp32.c/h` đọc 7 cảm biến; `.ino` điều phối. Chỉnh hướng/tỉ lệ encoder ở `app_config.h`. `test_config.h` chứa timing/profile; `network_config.h` chỉ còn chân SPI, tên giữ để tương thích wrapper, không có Wi-Fi.
