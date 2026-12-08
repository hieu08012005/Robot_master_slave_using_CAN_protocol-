# Slave 101 — Uno nhận góc CAN

**Bản bảng nút Nano.** Chuyển CHO PHÉP, dừng khẩn và còi sang Nano A (A3, A4, A5). Uno B nhận `STOP` CAN và áp dụng watchdog nếu mất lệnh. D3 mặc định tắt, D4 bỏ trống. Nếu Uno B đang chạy bản trước có hai nút D3/D4 thì nạp lại. [Sơ đồ và trình tự thao tác](../../../HUONG_DAN_APP_UART_CAN.md#nút-vật-lý-trên-master-và-slave)

## Bỏ gói góc CAN lỗi

Khi gói MOVE hoặc TRACK thiếu mảnh, sai thứ tự, sai CRC hoặc sai giới hạn, Uno bỏ gói đang ghép và giữ lệnh PWM đã phát. Gói đầy đủ tiếp theo phải bắt đầu ở mảnh `0`, có sequence mới, đúng token, CRC và giới hạn góc. Uno mới tiếp tục từ góc PWM đang giữ và chỉ gia hạn watchdog khi chấp nhận lệnh hợp lệ. Mất lệnh hợp lệ hoặc heartbeat quá 500 ms vẫn khóa, đổi token và cần cho phép chạy lại. STOP, cờ lỗi MCP2515 và lỗi PWM vẫn khóa ngay.

Serial Uno báo `[RX] fault=2 seq=73 got=4 need=3 dropped=1`. `dropped` là số lần firmware phát hiện và bỏ gói lỗi kể từ lúc bật Uno. Chẩn đoán gói lỗi được giới hạn mỗi giây và vẫn dùng CAN `0x304` để app hiện `CAN RX`. Chỉ cần nạp lại Uno B bằng sketch trong thư mục này.

## Khóa reason4, EFLG00 và thứ tự RX — 28/11/2026

Trước khi bổ sung cơ chế bỏ gói góc lỗi, `reason4` gộp cả lỗi bộ điều khiển CAN và lỗi ghép mảnh/CRC/nội dung MOVE. Vì vậy log cũ có thể hiện `[LOCK] reason=4 ... CAN=0x00 PWM=1` khi gói MOVE bị bỏ. `SLAVE_SESSION_CHANGED` trên master báo slave đã khóa và tăng token.

Đã tái hiện lỗi đọc với **autowp-mcp2515 1.3.1 thật** liên kết mô hình SPI/thanh ghi: mảnh0 ở RXB0, mảnh1 ở RXB1, mảnh2 vào RXB0 sau khi mảnh0 được đọc. `readMessage(frame*)` ưu tiên RXB0, trả0,2,1; parser trả ORDER dù dữ liệu phát đúng và EFLG vẫn00. `can_io.h` mới ghi nhớ mảnh rollover RXB1 đang chờ, đọc nó trước RXB0 vừa được nạp lại, và kiểm tra rollover phát sinh trong lúc SPI đọc. Không sửa thư viện cài ngoài repo, không nới kiểm tra gói và không bỏ khóa. Test trước sửa thất bại, sau sửa cùng packet ghép thành công. Điều này chứng minh một lỗi phần mềm phù hợp với log, chưa chứng minh là nguyên nhân duy nhất trên robot thật.

Nạp lại `E:\App_robot_6dof\firmware\can101\code_slave_101\code_slave_101.ino` và master `E:\App_robot_6dof\firmware\can101\code_master_uart_101\code_master_uart_101.ino`. Không cần build/nạp lại app. Nếu còn khóa, gửi hai dòng ngay tại lỗi:

```text
[LOCK] reason=4 token=52675 CAN=0x00 PWM=1
[RX] fault=2 seq=7 got=2 need=1
```

Ví dụ chỉ minh họa. Mã fault:1 DLC sai,2 ORDER sai thứ tự,3 SIZE quá bộ đệm,4 SHORT thiếu CRC,5 CRC sai,6 POSE sai cú pháp/giới hạn/J2,7 PART mảnh chưa cuối thiếu byte,8 BUS cờ MCP2515. `seq` là số gói, `got/need` hữu ích nhất khi ORDER. Master UART mới chuyển snapshot này lên log app dưới dạng `[SLAVE RX] token=... fault=ORDER seq=... got=... need=... CAN=...`. Chỉ một snapshot chờ, không in từng frame, không chờ UART; snapshot được giữ qua STOP tới sau và gửi khi đủ chỗ. Frame chẩn đoán CAN tùy chọn `0x304`, DLC8 `[v,tokenLow,tokenHigh,fault,seq,got,need,EFLG]`, chỉ phục vụ log, không cho phép/chạy lại chuyển động. Các ID đang có không đổi.

`[RUN]` là nhận lệnh hợp lệ và bật PWM; `reason2` là nhận STOP (từ người vận hành hoặc master khi xử lý lỗi). Các dòng init/SLAVE101/STOP INPUT xuất hiện lại giữa chừng nghĩa là phần setup Uno đã chạy lại. Bản mới thêm `[BOOT] token=... MCUSR=0x...`; cờ reset00 có thể do bootloader đã xóa, không dùng để loại trừ lỗi nguồn/reset/watchdog. Không thể xác định nguyên nhân reset từ đoạn log cũ. Watchdog500 ms, watchdog MCU1 s, giới hạn góc và STOP giữ nguyên.

## Phát quỹ đạo từ PC — 28/11/2026

Uno mới quảng bá capabilities ID `0x303`, DLC4 `[version, tokenLow, tokenHigh, flags]` mỗi500 ms; bit0 báo hỗ trợ TRACK. ID `0x210` nhận các fragment cùng định dạng MOVE/CRC16/session, giới hạn góc và J2=J1 như trước, `stepDelay` bắt buộc40. Master UART/app mới chỉ sử dụng TRACK sau HOME và tới điểm đầu. Các ID cũ và thao tác khóa/heartbeat/watchdog500 ms giữ nguyên; capability không cho phép chạy, không thay heartbeat hay rearm.

TRACK nội suy tuyến tính tất cả8 kênh, gồm kẹp, từ vị trí lệnh hiện tại tới đích mới trong40 ms, cập nhật15 ms. Đích mới thay đích đang theo; lặp đúng đích chỉ gia hạn watchdog, không khởi động lại nội suy. Không có hàng đợi phát lại. STOP/lỗi hủy TRACK và đích, giữ lệnh PWM cuối. MOVE thường rời chế độ TRACK và dùng S-curve cũ (tay trước, kẹp sau). `SPEED_SCALE` chỉ điều chỉnh S-curve, không đổi thời gian quỹ đạo PC. Chu kỳ15 ms và truyền CAN/Windows có sai số; đây là bám góc lệnh theo thời gian, không có phản hồi servo thực. Xem [hướng dẫn quỹ đạo](../../../HUONG_DAN_QUY_DAO.md).

## Telemetry hai servo vai — 28/11/2026

Bản ghi PWM từng kênh27/11 có thể chụp `outputPosition` giữa hai lần ghi CH1/CH2. Khi hai giá trị làm tròn nằm hai phía của mốc1°, snapshot gửi lên app có J2 khác J1 và bị app từ chối với thông báo `Sai 8 góc slave/J2`. Bản mới chỉ bắt đầu snapshot khi hai góc lệnh đã xuất của vai nhất quán, rồi giữ cả tám góc cho hai mảnh CAN. Nếu chưa nhất quán, bỏ lượt telemetry góc đó, vẫn phục vụ status, STOP và watchdog. Đây là cách chọn thời điểm chụp, không sao chép góc một servo vào góc servo còn lại. Nếu sau khi dừng hai góc thực sự khác nhau, không phát snapshot góc mới cho tới khi có cặp nhất quán, master sẽ hết hạn cờ `anglesFresh` theo thời gian hiện có.

Nạp lại Uno để có bản sửa này. Master UART28/11 giữ log `[SLAVE SESSION]` trong một bản ghi chờ nhỏ khi TX nghẽn, rồi gửi khi đủ chỗ. Mãreason được chụp tại lúc đổi phiên để status STOP sau đó không ghi đè nguyên nhân ban đầu. Cần nạp lại master để có log bền hơn. Lỗi checksum UART vẫn bị từ chối như trước, nguyên nhân vật lý cần log/đo riêng. Các cảnh báo telemetry không đủ chứng minh nguyên nhân khóa do đổi phiên.

Kiểm thử sketch Uno thật với ngoại vi giả lập xác nhận không phát snapshot khi CH1/CH2 lệch tạm thời, gửi lại khi nhất quán và giữ snapshot qua hai mảnh. Đã thử chuyển động/đảo chiều vai trong3000 vòng kiểm tra với lịch PWM và telemetry thực của sketch. Test master kiểm tra log đổi phiên vẫn giữ reasonCAN khi UART nghẽn và status STOP tới sau. Build Uno dùng15444 byte flash,854 byte RAM tĩnh. Chưa nạp hoặc kiểm chứng trên robot thật.

## Sửa dừng khi hết HOME — 27/11/2026

Đã xác định lỗi cấu hình I²C trong source: `pwm.begin()` gọi `Adafruit_I2CDevice::begin()` rồi `Wire.begin()`, đưa Uno AVR trở về100 kHz sau lệnh400 kHz trước đó. Bản sửa đặt400 kHz sau `pwm.begin()`. Slave ghi tối đa một kênh PWM mỗi vòng lặp theo lượt, đọc CAN và kiểm tra STOP/watchdog giữa các giao dịch. Giá trị PWM trùng được bỏ qua. Các góc lệnh S-curve vẫn cập nhật mỗi15 ms. Telemetry lấy góc của kênh đã được xuất PWM. Khi khóa, hủy mask chờ và giữ góc lệnh cuối của từng kênh đã xuất.

Lịch ghi nhiều kênh liên tiếp ở bản trước có nguy cơ làm tràn hai bộ đệm RX của MCP2515 khi master gửi các mảnh MOVE cách1 ms. Đây là lỗi phần mềm đã sửa, phù hợp với lỗi xuất hiện lúc bắt đầu chuyển động nhiều trục. Log `SLAVE_SESSION_CHANGED` đơn lẻ chưa chứng minh nguyên nhân xảy ra trên board người dùng.

Nạp lại Uno bằng sketch ở thư mục này. Có thể nạp thêm master `code_master_uart_101` mới để nhận dòng chẩn đoán ngay trong log app khi đổi phiên. Ví dụ sau chỉ minh họa cấu trúc:

```text
[SLAVE SESSION] 20 -> 21 reason=4 CAN=0x00 PWM=1
```

Uno có log nguyên nhân khóa đầu tiên `[LOCK] reason=4 token=21 CAN=0x40 PWM=1`. Mãreason1 là khởi động,2 STOP,3 watchdog,4 CAN/ghép gói MOVE,5 cảm biến,6 PWM. `CAN=0x40` trên Uno chỉ cờ tràn RX0 ở thời điểm khóa. Status sau đó có thể đã xóa cờ này nên master thấy `CAN=0x00`. Uno phát log khi đủ chỗ UART, master cũng tránh chặn UART nếu đang nghẽn. Sau lỗi vẫn cần START thủ công đúng phiên.

Đã build Uno dùng15408 byte flash và854 byte RAM tĩnh. Test sketch Uno thật với phần cứng giả lập kiểm tra thư viện PWM đặt lại bus100 kHz, cấu hình được phục hồi400 kHz, tối đa một giao dịch mỗi vòng, STOP tới giữa hai lần ghi, hủy phần chờ khi CAN/PWM lỗi và log nguyên nhân đầu. Chưa đo tín hiệu CAN/I²C hoặc nguồn trên robot thật.

## S-curve bậc 5 — 27/11/2026

Nạp lại `code_slave_101.ino` cho Uno để dùng nội suy mới. Chỉnh `SPEED_SCALE` trong `slave_config.h`, mặc định `1.5f`. Ví dụ `1.0f` cho thời gian danh nghĩa gốc, `0.5f` chậm hơn và `2.0f` nhanh hơn. Khoảng hợp lệ là 0,05…10, cấu hình ngoài khoảng này dùng 1,0. Mỗi lần chỉnh cần biên dịch và nạp lại Uno.

Tay CH0…CH6 chuyển động đồng bộ theo `10t³−15t⁴+6t⁵`. Thời gian một đoạn là `max(150 ms, ceil(maxDelta × max(stepDelay,20) / SPEED_SCALE))`. Cập nhật góc số thực mỗi 15 ms rồi đổi sang PWM có làm tròn. Hai đầu đường cong có vận tốc và gia tốc lệnh bằng0, giữa đoạn nhanh hơn. Hệ số tốc độ điều chỉnh thời gian danh nghĩa, không bảo đảm vận tốc cơ khí servo tăng đúng tỉ lệ. Vận tốc đỉnh lý thuyết của đường cong bằng1,875 lần vận tốc trung bình đoạn.

Đang chạy một đoạn thì hoàn thành đoạn đó rồi lấy **đích mới nhất** đã nhận. Các đích trung gian được thay thế trong một mailbox. Lệnh lặp cùng đích duy trì watchdog mà không khởi động lại đường cong. Lựa chọn này theo trình tự đoạn chuyển động của mẫu được cung cấp, nên khi điều khiển liên tục bằng encoder có thể phải chờ hết đoạn hiện tại trước khi đổi hướng. Thay đổi `stepDelay` cũng có hiệu lực ở đoạn kế tiếp.

Kẹp CH7 dùng cùng S-curve sau khi CH0…CH6 tới đích mới nhất. Nếu có đích tay mới trong khi kẹp đang chạy, kẹp giữ góc lệnh hiện tại, tay được chạy trước. STOP hoặc watchdog500 ms hủy ngay đoạn đang nội suy và đích chờ, giữ góc lệnh PWM cuối. Heartbeat không tự chạy lại. Vòng lặp phục vụ CAN/STOP/watchdog trong quá trình nội suy, không có `while` hoặc `delay` chờ hết chuyển động. Sau một vòng lặp bị chậm chỉ tiến một nhịp15 ms để tránh phát bước bù lớn.

Telemetry CAN vẫn là góc nguyên làm tròn từ góc PWM lệnh, không phải phản hồi đo servo. HOME, giới hạn và giao thức CAN tiếp tục theo bảng hiện có. Bản S-curve này thay bộ bước1° của các ghi chú lịch sử dưới đây. Serial Uno tiếp tục chỉ ghi log. Công thức và lịch chuyển động mới được tích hợp vào slave CAN của dự án.

Kiểm tra phần mềm đã đạt trên các mức `SPEED_SCALE`0,75/1/1,5/3, gồm đồng bộ tỉ lệ các trục, tăng/giảm tốc, đích cuối, mailbox đích mới nhất, STOP khi đang ở góc phân số, watchdog, kẹp, tràn millis và vòng lặp bị chậm. Test master UART + CAN + slave cho lệnh30° đạt đích trong419 ms ở trường hợp giả lập chậm nhất trong hai pha đo. Build Uno với AVR Boards1.8.6 dùng14888 byte flash,798 byte RAM tĩnh. Chưa nạp hoặc đo vận tốc/độ êm trên robot thật.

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

Servo chính dùng S-curve theo cấu hình27/11 ở trên; J2=J1. Kẹp J7 chạy S-curve sau tay. Status0x300 và góc lệnh PWM0x301/302 vẫn gửi khi CAN hoạt động. Góc PWM không phải góc đo cơ khí thực. Serial Uno chỉ xem log, không nhận MOVE bằng UART.

STOP giữ setpoint PWM cuối, không cắt nguồn servo hoặc xác nhận tải đã dừng thực. Lỗi PWM đưa OE HIGH và cần khắc phục/khởi động lại. STOP D3 là tùy chọn; mạch dừng nguồn truyền động độc lập phụ thuộc hệ thực tế.

EEPROM **0–1** dành riêng session; watchdog MCU 1 giây cần bootloader Uno Optiboot phù hợp. Xem [master](../code_master_101/README.md), [giao thức](../code_master_101/PROTOCOL.md), [master test](../Master_CAN_Angle_Test/README.md).
