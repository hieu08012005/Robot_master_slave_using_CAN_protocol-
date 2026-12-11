# Kiểm thử bản CAN 101

**RX rollover 28/11/2026:** `run_can_io_test.py` liên kết driver MCP2515 cài thật và `protocol.c`. Mô hình SPI tái hiện RXB0/RXB1 nạp mảnh0,1 rồi mảnh2 khi đọc mảnh0: reader cũ trả0,2,1, lệnh MOVE hợp lệ lỗi ORDER với EFLG00; wrapper mới cùng byte ghép thành công. `run_tests.py` kiểm tra ORDER/CRC/DLC, sketch slave gửi snapshot lỗi đúng, bỏ gói lỗi và giữ lệnh PWM cuối. Watchdog khóa nếu thiếu lệnh hợp lệ quá hạn; `run_pc_uart_tests.py` kiểm tra master giữ/chuyển `[SLAVE RX]` và lọc frame log lặp. Đây là mô phỏng driver/thanh ghi, không phải thử trên module/bus vật lý.

**Quỹ đạo 28/11/2026:** `run_pc_uart_tests.py` kiểm tra START RECORD_HOLD/FOLLOW/PLAYBACK và TRACK, HOLD không phát frame chuyển động, FOLLOW chỉ ghi sau HOME, tay/kẹp phát cùng nhau, hủy khi lỗi PWM/đổi phiên. UART thiếu chỗ tăng bộ đếm mất mẫu mà không chặn; log kết thúc được giữ tới khi có chỗ; burst khung sai không làm log quá một dòng/giây. Test 1,2 giây ghi tạo ít nhất50 mẫu và tổng dữ liệu <12000 byte (<10 kB/s ở115200). `run_tests.py` bổ sung TRACK, đích lặp không khởi động lại nội suy và STOP, trên bốn mức SPEED_SCALE, đồng thời giữ regression S-curve cũ. Kiểm thử app/JSON/timestamp/STOP nằm tại `tests/test_trajectories.py`. `scripts/build.ps1` chạy GUI ghi → lưu → phát → xóa ở source và frozen.

Chạy các lệnh từ thư mục gốc của repo.

```powershell
python firmware/tests/run_tests.py
```

Cần Python và GCC trong PATH. Không cần phần cứng; test liên kết trực tiếp các module C thật. Mã kiểm thử không được Arduino build vì nằm ngoài hai thư mục sketch.

Master test góc tự tạo profile, dùng đúng slave CAN101:

```powershell
python firmware/tests/run_angle_master_tests.py
```

Liên kết `Master_CAN_Angle_Test/test_master.c` với `protocol.c` và `slave_state.c` thật: kiểm tra toàn chu kỳ 28 tư thế, giới hạn servo gốc/J2=J1, nội suy, CRC/session, STOP giữ góc/START mới, slave tự chạy từ MOVE hợp lệ, mất status/MOVE, đổi session, lỗi PWM/CAN, packet kẹt quá hạn và tràn sequence/millis. Không giả lập vị trí vật lý của servo hoặc đo ACK/nguồn/bus thật.

Regression khởi tạo CAN với source thư viện **autowp-mcp2515 1.3.1 thật** (cần g++):

```powershell
python firmware/tests/run_can_io_test.py --library 'C:\path\to\Arduino\libraries\autowp-mcp2515'
```

Đổi đường dẫn theo nơi cài thư viện. Test mô hình SPI/thanh ghi liên kết `mcp2515.cpp` thật: tái hiện `setNormalOneShotMode()` trả FAIL; wrapper mới khởi tạo thành công và xác nhận OSM/normal/125 kbit/s, gửi STOP đúng buffer, không ghi đè buffer bận, abort chỉ hủy MOVE, từ chối chip vắng hoặc OSM không ghi được. Test này chưa xác nhận transceiver/bus/ACK vật lý. Nếu đổi phiên bản thư viện, cần đối chiếu lại test tái hiện lỗi 1.3.1.

Bổ sung 24/11/2026: kiểm tra chẩn đoán stage OK/RESET/NORMAL/ONE_SHOT, dữ liệu SPI toàn FF/00, CNF và lỗi truyền 0x15/TEC128. Đọc diagnostic không làm mất TXREQ của frame STOP đang chờ.

Web smoke dùng Node.js, Chrome cài tại đường dẫn mặc định và Playwright:

```powershell
npm.cmd install --prefix firmware/.build/webtest playwright@1.56.1
node firmware/tests/web_smoke.cjs
```

WebSocket được giả lập ở đầu trình duyệt để xác nhận DOM/trạng thái/nút thao tác; không kiểm tra stack Wi-Fi/WebSocket trên ESP32 hay bus vật lý. Ảnh desktop/mobile được xuất `firmware/.build/webtest/` để xem bố cục. Không đưa `.build` vào Git.

Bản 23/11/2026 bỏ nút ARM: test auto-start kiểm tra heartbeat đơn lẻ không bật PWM; cần MOVE đầy đủ/đúng CRC/giới hạn, đúng phiên, heartbeat mới và hardware_ok. Profile mới thử khớp ±10°, kẹp ±5°.

## Bổ sung 25/11/2026

run_tests.py kiểm tra sàn 20 ms (cập nhật 26/11), vẫn tôn trọng yêu cầu 40 ms, kẹp từng 1°, không chạy bù, newest-target, startup_gate một lần/boot và STOP hủy auto. run_angle_master_tests.py thêm tích hợp tự bắt đầu sau 3 giây, HOME 3 giây và STOP không tự mở lại. web_smoke.cjs kiểm tra thêm nhãn chờ tự khởi động và giữ HOME.

`python firmware/tests/run_pc_uart_tests.py`: parser UART + actual UART `.ino` với mock Arduino/SPI/cảm biến, bộ ghép CAN và slave state thật. Kiểm tra START/HOME/STOP/epoch, mất heartbeat/status, lỗi encoder, 20 ms cho encoder so với 40 ms cho AUTO, và TX đầy thì bỏ snapshot. Bài đổi encoder +30° ở hai pha thời gian đo lần bước PWM đầu và thời điểm tới đích; giới hạn regression 120/750 ms. Thời gian này là mô phỏng, không tính driver/điện/CAN bus thật/đáp ứng motor.
