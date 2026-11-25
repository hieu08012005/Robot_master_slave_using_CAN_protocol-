# Chạy robot CAN101 — bản 25/11/2026

## Thay đổi

- Giữ HOME servo cũ: **83, 100, 100, 83, 82, 82, 82, 84**; robotAngle HOME là 0, J2=J1. Giữ giới hạn, chiều servo, frame MOVE/CAN 125 kbit/s, MCP2515 8 MHz.
- Code cũ đã chia 1° mỗi bước. Master encoder trước gửi 10 ms/bước (100°/s lệnh), master test 20 ms/bước (50°/s). Nay cả hai gửi **40 ms/bước**, slave giới hạn tối thiểu 40 ms: tối đa khoảng **25°/s theo lệnh**, không phải tốc độ đo của servo. Đổi mục tiêu không làm nhảy qua các bước; vòng lặp trễ không chạy bù hàng loạt.
- Kẹp J7 cũng đi từng 1°, sau khi tay tới mục tiêu, thay vì nhảy trực tiếp. Không dùng `delay()` để di chuyển nên CAN/STOP/watchdog vẫn được xử lý.
- **Tự bắt đầu một lần sau mỗi lần bật/reset master**, khi đủ điều kiện liên tục 3 giây. STOP/lỗi hủy lần tự bắt đầu; hồi phục kết nối không tự chạy lại. Không cần START cho lần boot bình thường.
- Master encoder tự gửi HOME trước, giữ lệnh HOME 3 giây sau khi slave báo armed, rồi mới bám góc encoder. Master test đã có HOME đầu chu kỳ 3 giây.

## Chuẩn bị chung

1. Khi tắt nguồn servo, bố trí robot gần HOME cơ khí của code cũ, vùng chuyển động trống. Cấp servo bằng nguồn riêng phù hợp; chung GND. Có cách ngắt nguồn servo tại chỗ.
2. Giữ dây CAN/SPI đang test thành công. Uno: CS10, MOSI11, MISO12, SCK13. ESP32-S3: CS10, MOSI11, MISO13, SCK12. CANH-H, CANL-L, GND chung; hai đầu bus có termination phù hợp.
3. Nạp **code_slave_101/code_slave_101.ino** cho Uno. PCA9685 A4/A5, OE=D5, pull-up OE 10 kΩ; kiểm tra `[CAN] init=OK`. PWM phải tốt (`PWM=1` trên master test).
4. Chọn **một** trong hai firmware ESP32 bên dưới. Arduino IDE: ESP32S3 Dev Module, flash/PSRAM đúng board, USB CDC On Boot Disabled, cáp cổng UART/COM, Serial Monitor 115200; Newline khi gửi lệnh.
5. Bật Uno trước master. Nếu master đã gặp lỗi CAN do slave chưa có nguồn, khắc phục rồi gửi START hoặc reset master để bắt đầu một lượt boot mới. Reset master sẽ cho phép tự khởi động lại sau điều kiện chờ; không dùng reset thay cho STOP.

## A. Test tự động, không cần encoder

1. Nạp **Master_CAN_Angle_Test/Master_CAN_Angle_Test.ino** cho ESP32.
2. Cấp nguồn hai bên; Serial ESP32 phải có `[BOOT] MASTER_CAN_ANGLE_TEST`, `init=OK profile=VALID`, `[SLAVE] ... PWM=1 err=0x00` và status cập nhật mới.
3. Không gõ START: chờ slave tốt liên tục 3 giây. Log `[AUTO] Starting once...`, rồi `mode=RUNNING`; Uno báo `[RUN] Valid CAN pose accepted; PWM enabled`.
4. Robot giữ HOME 3 giây, sau đó thử từng khớp ±10°, kẹp ±5°, HOME xen kẽ. Mỗi tư thế 3 giây, chu kỳ 28 tư thế/84 giây tự lặp; tốc độ 1°/40 ms.
5. Dừng: gửi `STOP` + Enter hoặc `!` trên Serial của **ESP32**. Sau dừng cần `START` + Enter để chạy lại. Bản test này không phát Wi-Fi/web; nút web thuộc bản B.

## B. Robot master đọc 7 encoder, có web STOP

1. Nạp **code_master_101/code_master_101.ino**. Đặt master thẳng theo HOME và giữ nguyên đến hết pha HOME; slave cũng ở HOME cơ khí tương ứng.
2. Sau 3 giây ổn định khởi động, chương trình lấy 50 mẫu (~1 giây). Cả **7** encoder phải `OK`, ổn định trong ±8 raw tick (~0,7°) quanh mẫu đầu; nếu thiếu/lỗi một encoder, `zero` không hoàn tất.
3. Kết nối Wi-Fi **Robot6DOF-101**, mật khẩu **robot101can**, mở **http://192.168.4.1**. Xem E1–E7, `zero=50/50`, `CAN slave: đang liên lạc`.
4. Khi zero/sensor/CAN/PWM tốt và AP sẵn sàng liên tục 3 giây, master tự gửi heartbeat + HOME. Web hiện **GIỮ HOME 3 GIÂY**, sau đó **ĐANG THEO GÓC**. Không cần bấm PREPARE lần đầu. Bộ đếm giữ HOME bắt đầu khi slave đã báo armed, không phải lúc gửi gói đầu.
5. Thử nhẹ từng trục master. E1…E7 ánh xạ J0, J1/J2, J3, J4, J5, J6, J7. Nếu chiều bị ngược, dừng rồi sửa `ENCODER_DIRECTIONS` trong `app_config.h`; tỉ số truyền sửa `ENCODER_GAINS`, sau đó nạp/lấy HOME lại.
6. Dừng: nút **DỪNG KHẨN CẤP** trên web, hoặc `STOP` + Enter / `!` trên Serial ESP32. Sau khắc phục, bấm **Cho phép master gửi lại** hoặc gửi `START` + Enter. Việc tiếp tục không lấy lại zero và không ép về HOME.

## Điều kiện dừng và HOME thực tế

- STOP hủy mục tiêu, giữ setpoint PWM cuối; không cắt nguồn servo và không chứng minh tải đã đứng yên. Nút web phụ thuộc Wi-Fi/CAN. Watchdog 500 ms kiểm tra heartbeat và MOVE đầy đủ; không bỏ các kiểm tra CRC/session/giới hạn.
- D3/D4 Uno mặc định không cần nút. Có thể dùng tiếp điểm STOP NC D3-GND bằng `USE_PHYSICAL_STOP=1`, nhưng đây vẫn là dừng bằng firmware.
- **HOME hiện tại là đặt góc lệnh cố định, không phải homing có công tắc hành trình hay phản hồi vị trí slave.** Lúc vừa bật servo, code không biết góc cơ khí thực; không thể đảm bảo di chuyển chậm từ tư thế bất kỳ về HOME. Đặt robot gần HOME trước khi bật; khoảng giữ 3 giây không xác nhận cơ khí đã về đúng.
- Mốc master chỉ lưu RAM và là tư thế khi khởi động. Muốn homing từ vị trí bất kỳ hoặc xác nhận góc thật của slave cần bổ sung cảm biến/feedback trên slave; telemetry hiện tại là góc lệnh.

## Chỉnh cấu hình

| File | Tham số | Mặc định |
|---|---|---|
| code_slave_101/slave_config.h | SLAVE_MIN_STEP_MS | 40 ms, thời gian tối thiểu mỗi bước |
| code_master_101/app_config.h | STEP_DELAY_MS / AUTO_START_ON_BOOT | 40 / 1 |
| Master_CAN_Angle_Test/test_config.h | TEST_STEP_DELAY_MS / TEST_AUTO_START_ON_BOOT | 40 / 1 |

Đặt AUTO_START_ON_BOOT hoặc TEST_AUTO_START_ON_BOOT về **0** để quay lại thao tác cho phép bằng tay. Để đổi tốc độ, phải xét cả delay phía master và sàn phía slave. Frame vẫn cho phép delay 5…40, slave sẽ nâng delay nhỏ hơn sàn lên sàn. Không tăng biên độ trước khi kiểm tra chiều/HOME và không gian chuyển động.

Chỉ dùng một master phát điều khiển trên bus. Nếu AUTO chưa chạy: xem `zero`, trạng thái 7 encoder, status slave mới, `PWM=1`, `CANerr=0x00`. Sau lỗi boot, auto bị hủy có chủ đích; khắc phục rồi dùng START/PREPARE. Không cần nạp lại chỉ để bỏ khóa sau STOP.
