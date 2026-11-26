# Slave 101 — Uno nhận góc CAN, không cần nút ARM

**26/11/2026, bản app UART:** sàn `SLAVE_MIN_STEP_MS=20` thay 40. Master UART mới yêu cầu 20 ms khi theo encoder; HOME/test vẫn yêu cầu 40 ms và slave tôn trọng mức chậm hơn. Cần nạp lại cả Uno/master để sửa bám encoder chậm. Mỗi nhịp vẫn tối đa 1°, không chạy bù nhiều bước, không đổi HOME/giới hạn/STOP/watchdog. Kẹp vẫn chờ tay đạt đích. Các master cũ gửi 40 ms vẫn chạy 40 ms.

**25/11/2026:** giới hạn bước 1°/40 ms cho cả tay và kẹp; master tự bắt đầu một lần sau điều kiện chờ. Xem [trình tự chạy đầy đủ](../HUONG_DAN_CHAY_CAN101.md).

**Bản 23/11/2026:** Uno tự bật PWM khi nhận **MOVE đầy đủ, đúng CRC/session/sequence/giới hạn**, heartbeat mới trong 300 ms và CAN/PWM tốt. Không cần nút ARM D4. Mặc định **không bắt buộc STOP D3** (`USE_PHYSICAL_STOP=0` trong `slave_config.h`), để D3/D4 trống được.

**Nạp lại cả Uno và master:** master cũ đợi slave armed rồi mới gửi MOVE sẽ không khởi động được phiên bản này. Đã cập nhật `Master_CAN_Angle_Test` và `code_master_101` để gửi heartbeat + MOVE khởi đầu. Frame và giới hạn servo giữ nguyên. Receiver_Test 500 kbit/s không điều khiển servo và không thay thế firmware này.

## Khi thấy `[CAN] init=FAILED` — bổ sung 24/11/2026

Đây là Uno chưa hoàn tất reset/cấu hình/chuyển chế độ MCP2515, không phải trạng thái đã kết nối CAN thành công. Dòng cũ chưa đủ xác định hỏng bộ phận nào. Nạp lại sketch Uno này rồi xem Serial 115200; khi lỗi, nó in ngay và lặp chẩn đoán mỗi 2 giây:

```text
[CAN DIAG] stage=RESET libError=1
[MCP] CTRL=0xFF STAT=0xFF CNF1/2/3=FF/FF/FF
[MCP] EFLG=0xFF TEC=255 REC=255
[HINT] ...
```

Đây chỉ là ví dụ mất phản hồi SPI, không phải kết quả đã đo trên mạch của bạn. Gửi đủ các dòng CAN DIAG/MCP/HINT để xác định tiếp. Chẩn đoán chỉ đọc thanh ghi, không tự thử lại khởi tạo hoặc mở PWM. Khi init thành công chỉ in `stage=OK`; không in dump dài trong quá trình đang chạy.

| Log | Cách khoanh vùng |
|---|---|
| Thanh ghi cấu hình đọc đồng loạt FF hoặc 00 | Kiểm tra nguồn/GND, CS-D10, SI-D11, SO-D12, SCK-D13, module và chân RESET. Chưa đủ kết luận IC hỏng chỉ từ giá trị này. |
| stage=RESET | Driver chưa hoàn tất reset/cấu hình bộ lọc ban đầu. Đọc kèm CTRL/STAT để phân biệt SPI không phản hồi với lỗi chuyển mode. |
| stage=BITRATE | Không hoàn tất thiết lập bitrate/config mode; kiểm tra lỗi SPI/chế độ. Driver không đo được tần số thạch anh thực tế. |
| stage=NORMAL, CTRL/STAT đọc có ý nghĩa | Không xác nhận được normal mode; cần kiểm tra oscillator, RXCAN/trạng thái bus và phản hồi SPI. |
| stage=ONE_SHOT | Không đọc lại đúng bit one-shot/normal; không bỏ kiểm tra này để ép chạy. |
| init=OK nhưng master không nhận status | Chuyển sang kiểm tra CANH/CANL/GND, 125 kbit/s/8 MHz cả hai bên, nguồn transceiver và termination. |

Trên Uno, đặc biệt **SO/MISO=D12, SCK=D13**; không lấy nguyên thứ tự GPIO12/13 của ESP32. Chỉ thiếu node ACK chưa đủ để kết luận lỗi reset/cấu hình SPI. Việc master báo `err=0x15` và Uno `init=FAILED` phù hợp với tình trạng Uno chưa tham gia CAN; chưa xác định duy nhất do dây hay module.

## Dây và nạp

- MCP2515: **CS=D10, MOSI=D11, MISO=D12, SCK=D13**, VCC=5 V cho module TJA1050, GND chung, INT không nối.
- PCA9685: **SDA=A4, SCL=A5, OE=D5**, pull-up ngoài **10 kΩ từ OE lên 5 V**. Servo CH0…CH7, nguồn servo riêng phù hợp tải, GND chung. OE phải nối đúng để Uno có thể bật/tắt PWM.
- Hai module: CANH↔CANH, CANL↔CANL, GND chung, 120 Ω H–L tại mỗi đầu.
- **CAN125000 bit/s, MCP2515 8 MHz**. IDE chọn **Arduino Uno**; autowp-mcp2515 1.3.1, Adafruit PWM Servo Driver 3.0.3, Adafruit BusIO 1.17.4. Serial **115200**.
- Muốn có STOP nối dây: đặt `USE_PHYSICAL_STOP=1`, rồi nối tiếp điểm **NC từ D3 xuống GND**. Khi bật tùy chọn, D3 hở sẽ khóa. D4 không dùng.

## Chạy

1. Đặt robot ở HOME cơ khí rồi bật Uno. robotAngle HOME=0; zero servo vẫn **83,100,100,83,82,82,82,84**, chiều **+1,-1,+1,+1,+1,+1,+1,+1**. OE giữ HIGH trước lệnh hợp lệ đầu tiên.
2. Serial Uno phải có `[CAN] init=OK`, `SLAVE101 ... AUTO-CAN`, `[STOP INPUT] D3 enabled=0` ở cấu hình mặc định.
3. Với master test: nạp **Master_CAN_Angle_Test** mới, mở Serial ESP32 **115200**, chờ slave tốt 3 giây để tự bắt đầu. Với master encoder/web: lấy zero 50/50, chờ điều kiện tốt 3 giây, tự giữ HOME 3 giây rồi theo góc. START/PREPARE chỉ cần sau STOP/lỗi hoặc khi tắt cấu hình auto. Không nhấn nút ở Uno.
4. Slave nhận heartbeat + góc, chỉ bật PWM khi đủ MOVE hợp lệ. Log `[RUN] Valid CAN pose accepted; PWM enabled` xác nhận bước này.

Heartbeat đơn lẻ, mảnh MOVE chưa đủ, sai CRC/token/sequence, vượt giới hạn hoặc PWM/CAN lỗi không mở khóa. STOP CAN hoặc watchdog 500 ms vẫn hủy mục tiêu; heartbeat không tự chạy lại. Sau dừng/lỗi, master giữ khóa tới **START mới** hoặc **Cho phép master gửi lại**; slave sau đó cần heartbeat đúng phiên và MOVE hợp lệ mới. Không phát lại lịch sử động tác. Token đổi khi slave chuyển từ chạy sang khóa để loại lệnh phiên trước.

Servo chính nội suy 1°/max(stepDelay, SLAVE_MIN_STEP_MS), sàn mặc định 40 ms; J2=J1. Kẹp J7 cũng nội suy 1° mỗi bước sau khi tay tới mục tiêu. Status 0x300 và góc lệnh PWM 0x301/302 vẫn gửi khi CAN hoạt động. Góc PWM không phải góc đo cơ khí thực. Serial Uno chỉ xem log, không nhận MOVE bằng UART.

STOP giữ setpoint PWM cuối, không cắt nguồn servo hoặc xác nhận tải đã dừng thực. Lỗi PWM đưa OE HIGH và cần khắc phục/khởi động lại. STOP D3 là tùy chọn; mạch dừng nguồn truyền động độc lập phụ thuộc hệ thực tế.

EEPROM **0–1** dành riêng session; watchdog MCU 1 giây cần bootloader Uno Optiboot phù hợp. Xem [master](../code_master_101/README.md), [giao thức](../code_master_101/PROTOCOL.md), [master test](../Master_CAN_Angle_Test/README.md).
