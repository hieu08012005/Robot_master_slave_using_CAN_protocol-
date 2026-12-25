# Kết quả kiểm chứng

## Khôi phục có lựa chọn sau lỗi / mất mạng

- 64 kiểm thử Python đạt. Các kiểm thử mới dùng hai endpoint UDP thật với board mô phỏng: mất mạng một chiều dừng và giữ checkpoint đã ACK; Playback tiếp tục phần còn lại không START từ đầu; ánh xạ sau đổi góc Master giữ tư thế Slave rồi đi theo độ thay đổi mới; MAG_WEAK chặn resume nhưng cho HOME sau rearm. Kết nối lại/heartbeat không tự phát lệnh. Firmware cũ và controller reboot bị chặn resume.
- `run_pc_uart_tests.py` và `run_tests.py` đạt với sketch thật: RESUME PLAYBACK giữ pose 20°/10° không qua HOME; RESUME ENCODER sau Master đổi sang 30° vẫn giữ Slave 20°, Master thêm 5° thì Slave tới 25°; HOME riêng đi về 0, giữ 3 giây rồi khóa kể cả khi Master MAG_WEAK. Không thay giao thức CAN/Uno hoặc watchdog 500 ms.
- GUI smoke đã mô phỏng MAG_WEAK → chọn Chạy tiếp → MAG_WEAK → chọn Dừng + HOME; hộp lựa chọn nằm trên màn hình chính, cần đánh dấu kiểm tra an toàn và đáp ứng điều kiện rearm. Trajectories có vùng cuộn để không cắt nội dung khi hộp mở. Logo được giữ nguyên.
- Log RX của màn hình MOVE chỉ tách phản hồi chưa có LF khi luồng đã im 50 ms, tránh cắt dòng `OK` giữa hai lần đọc; không thay UART TX, debounce hoặc logic chuyển động MOVE.
- Compile bản cuối đạt: Nano Classic **15642 byte flash / 958 byte RAM**; ESP32-S3 **298913 / 19704**. `scripts/build.ps1` đạt source/frozen CAN GUI recovery, network-control, MOVE WebGL/UART loopback, hai local mode và kiểm tra cổng UDP bị chiếm. EXE SHA256 **0162F02932976CFBEFE0A380F43F7022C6DF5F43A99FD478086618393FCFEB44**.
- Không upload board hoặc vận hành servo thật. Telemetry là lệnh PWM, không phải đo tư thế cơ khí. Checkpoint chỉ giữ trong RAM; người vận hành phải kiểm tra robot/vật/vùng chuyển động trước lựa chọn phục hồi.

## 21/12/2026 — chạy chương trình từ Master

- Tab chương trình có nút **▶ Chạy chương trình**, hướng dẫn chọn → chạy, trạng thái HOME/điểm đầu và lý do chặn. Chọn tên không tự phát lệnh. Ghi giữ yên và lưu file trên PC giữ nguyên.
- Internet phân biệt quyền điều khiển tay và quyền START chương trình. Nano báo bit chương trình qua G1; START RECORD_FOLLOW/PLAYBACK mới có thể chạy không bấm app/Nano PERMIT. Fault chốt ở cả app Slave và Nano qua `FAULT`; E-stop, watchdog, thay peer, lỗi CAN/PWM không tự mở lại bằng heartbeat. Kết thúc ghi/phát bình thường cho phép lượt mới khi người dùng chủ động bấm chạy.
- 56 kiểm thử Python đạt, gồm UDP loopback hai endpoint: ghi chạy theo không cấp quyền → phát hai lượt; mất mạng/E-stop khóa; PERMIT mới mới rearm; điều khiển tay vẫn cần quyền. Watchdog đo 500 ms.
- `firmware/tests/run_tests.py` và `run_pc_uart_tests.py` đạt. Harness liên kết sketch Nano thật và state machine Uno kiểm tra không cần nút cho chương trình, HOME/TRACK, STOP bình thường và chốt E-stop/watchdog/FAULT.
- Arduino CLI Nano Classic ATmega328P compile đạt: **15396 byte flash / 928 byte RAM tĩnh**. Chưa nạp hoặc đo trên robot thật. Cần dùng app mới cả hai laptop và nạp Nano mới; bản firmware cũ vẫn yêu cầu nút.
- `scripts/build.ps1` bản cuối đạt toàn bộ: source và frozen CAN GUI ghi → lưu → chọn → bấm nút chạy → xóa; WebGL + MOVE UART loopback; màn hình UDP cũ; hai local mode; kiểm tra cổng UDP bị chiếm. `dist/Robot6DOF.exe` SHA256 **855772AC6C9605DDF9AD6C5469BD8ECD2110FD55A7F5B7B59FB8C109A0AE2426**. Source ZIP Nano và HEX trong dist đã đối chiếu với firmware đã compile, không đưa artifact vào Git.

## 08/12/2026 — chẩn đoán dừng khẩn Nano

- Ảnh máy Slave báo `Nano emergency stop` dù UART, peer, CAN và camera đang có dữ liệu. Code hiện tại đọc A4 của Nano bằng `INPUT_PULLUP`, báo khẩn khi tiếp điểm NC hở. App nhận bit trạng thái đó qua `@G1`.
- Log máy đang làm việc có các cặp STOP trùng ngay sau khi bấm STOP trên giao diện. App nay ghi riêng STOP do người dùng và vòng điều khiển bị gián đoạn, đồng thời ghi thay đổi trạng thái A4 và quyền Nano. Watchdog và frame firmware giữ nguyên.
- Kiểm thử tích hợp qua hai đầu app, UART giả và video UDP/JPEG mô phỏng 1280 × 720 đạt. Camera tiếp tục nhận ảnh khi A4 hở. Một lần STOP trên app gửi một lệnh `!`. Sau khi nhả khẩn, phải cấp quyền mới rồi START. Kiểm thử chưa đo chân A4 trên phần cứng thực.
- `build.ps1 -DistDirectory dist/NanoDiagnostics` hoàn tất với 53 bài kiểm thử, smoke source và EXE, WebGL + MOVE UART loopback và kiểm tra cổng UDP bị chiếm.

## 07/12/2026 — dashboard tiếng Anh, camera và bảng nút Nano

- 52 kiểm thử app đạt. Source smoke kiểm tra WebGL, video giả lập 1280 × 720, UART và luồng START/STOP/lấy mốc/quỹ đạo. Ảnh kiểm tra cho thấy camera lớn phía trên, mô hình 3D nhỏ hơn phía dưới. Camera và chất lượng Internet thật chưa được đo.
- Hai bộ host test firmware đạt. Harness Nano kiểm tra cấp quyền qua A3, START bị từ chối trước khi cấp quyền, A4 hở khóa và gửi STOP đến state machine Uno thật, nhả A4 vẫn khóa, cần nhả rồi bấm A3 lại; GPIO còi đã kiểm tra khi cấp quyền và dừng khẩn. Harness ESP32 kiểm tra GPIO7 ở nhịp khẩn.
- Arduino CLI compile đạt ESP32-S3 **298369 flash /19688 RAM**, Nano Classic **15288 /921**, Uno B **16552 /875** (byte). Chưa nạp board thật. Uno B giữ cơ chế watchdog 500 ms khi CAN mất.
- `build.ps1 -DistDirectory dist/EnglishDashboard` hoàn tất, gồm smoke EXE dashboard, MOVE với UART loopback và WebGL, GUI mạng cũ, local Master/Slave và cổng UDP bị chiếm. File EXE nằm ở `dist/EnglishDashboard/Robot6DOF.exe`.

## Nút vật lý master/slave

- 52 kiểm thử app đạt. Kiểm tra một cạnh START mới, quyền slave bắt buộc, mở lại COM lấy số đếm làm mốc và dừng khẩn từ master qua hai đầu UDP loopback.
- `run_tests.py` và `run_pc_uart_tests.py` đạt. Các sketch thật với GPIO/CAN/PWM giả lập kiểm tra chân NC hở, D4 phải nhả rồi bấm lại, STOP thu hồi quyền chưa dùng, Uno khóa tại chỗ dù CAN mất, Nano từ chối START trước khi nhận quyền và ESP32 chặn START khi đang dừng khẩn.
- Arduino CLI compile đạt trên ESP32-S3 (298365 byte flash / 19688 RAM tĩnh), Uno (17250 / 893), Nano Classic ATmega328P (14662 / 911). Chưa đo hoặc nạp lên robot thật.
- Giao diện source và EXE mới `dist/PhysicalButtons/Robot6DOF.exe` nhận cạnh START giả lập và hiển thị trạng thái nút. Các kiểm tra EXE MOVE với loopback UART/WebGL, GUI mạng cũ, local Master/Slave và từ chối cổng UDP bị chiếm đều đạt.

## 05/12/2026 — lấy lại mốc master từ app

- 50 kiểm thử Python đạt, gồm khung UART, không phát lệnh khi chỉ kết nối, khóa START trong lúc lấy mốc, hủy lệnh chờ khi STOP và gửi `ZERO_MASTER` tới đúng ESP32 trong chế độ Internet – Master qua hai đầu UDP mô phỏng.
- `run_pc_uart_tests.py` với sketch ESP32 thật và ngoại vi giả lập xác nhận mốc mới, giữ scale, khóa START trong lúc lấy mẫu, STOP hủy, hết 10 giây khi cảm biến lỗi và lấy lại được mốc sau khi khắc phục. Không phát frame góc CAN khi lấy mốc.
- Source GUI và EXE smoke bấm nút, nhận xác nhận `50/50`, kiểm tra chỉ một lệnh `ZERO_MASTER` được gửi trước START, rồi tiếp tục kiểm tra điều khiển và quỹ đạo. ESP32-S3 compile **297193 byte flash / 19656 byte RAM tĩnh**. Chưa nạp hoặc thử trên robot thật.

## 28/11/2026 — sửa thứ tự đọc hai bộ đệm MCP2515

- Từ log người dùng: Uno khóa reason4/CAN00 lúc14:45:32 và14:45:46, master báo phiên slave đổi; init/setup xuất hiện lại lúc14:41:42 là một lần khởi động lại riêng, chưa xác định nguồn/reset/watchdog. Chưa đủ dữ liệu để khẳng định lỗi góc min/max hay nguyên nhân reset.
- Liên kết **source autowp-mcp2515 1.3.1 cài thật + mô hình SPI/thanh ghi + protocol.c thật**: mảnh0 ởRXB0,1 ởRXB1; nạp2 vàoRXB0 sau khi đọc0. Reader cũ ưu tiênRXB0 trả0,2,1 và parser lỗiORDER, EFLG00. Regression mới fail trước sửa và pass sau sửa cùng packet. Wrapper lưu ưu tiên rolloverRXB1 và quan sát RX1 sau khi đọcRX0. Giữ CRC/session/sequence/giới hạn/STOP/watchdog, không bỏ khóa hoặc tự chạy lại sau lỗi.
- `run_can_io_test.py`, `run_tests.py`, `run_pc_uart_tests.py`, `run_angle_master_tests.py` đạt. Thêm phân loại DLC/ORDER/SIZE/SHORT/CRC/POSE/PART/BUS và snapshot CAN0x304, master chỉ chuyển thành log text có bộ đệm/giới hạn lặp. Kiểm tra lỗiORDER vàCRC qua sketch slave thật, snapshot không bị STOP tới sau ghi đè, UART đầy giữ log và frame lặp không làm spam. Master encoder regression vẫn118/418 ms trong mô phỏng.
- Compile Uno đạt **16552 byte flash /875 byte RAM tĩnh**, ESP32-S3 UART **296525 byte flash /19648 byte RAM tĩnh**. Không đổi app/giao diện/EXE; không upload hoặc kiểm chứng trên robot thật. Nạp lại cả hai sketch từ `E:\App_robot_6dof\firmware\can101` để thử; không tự đồng bộ bản xuất cũ ngoài workspace.

## 28/11/2026 — ghi và phát chương trình quỹ đạo

- `build.ps1` hoàn tất exit0: **42/42 unittest**; source/frozen UART-CAN, network cũ, native WebGL + MOVE loopback; frozen local Master/Slave và bài chiếm cổng UDP trả exit1 đúng mong đợi. GUI quỹ đạo kiểm tra ghi giữ yên, kết thúc/lưu JSON nguyên tử, danh sách/tải/phát theo thời gian, xóa và STOP không tự phát lại. Có camera demo và mô hình slave offline. Không mở COM robot.
- Các test mới kiểm tra timestamp uint32 vòng, mẫu thiếu/trùng/sai checksum/quá hạn, file hỏng/vượt giới hạn/lỗi ghi, hủy tải chương trình sau STOP, firmware cũ, scale được lưu trong metadata và playback chờ sẵn sàng trước khi tính thời gian. File IO chạy QThread; GUI không chờ đóng worker.
- `run_pc_uart_tests.py` đạt với sketch master UART thật + CAN/slave C thật và ngoại vi giả: HOLD không phát chuyển động, FOLLOW ghi sau HOME, PLAYBACK tay/kẹp cùng nhau, PWM lỗi và slave đổi phiên dừng ghi. UART đầy không chặn; tăng bộ đếm mẫu mất; giữ log kết thúc tới khi có chỗ; burst khung sai không quá một dòng log/giây. Trong1,2 giây ghi, ít nhất50 mẫu và tổng dữ liệu <12000 byte. Regression encoder30° vẫn **118 ms bước đầu / 418 ms tới đích** ở hai pha giả lập.
- `run_tests.py` đạt, gồm TRACK và S-curve cũ ở SPEED_SCALE0,75/1/1,5/3; `run_angle_master_tests.py` đạt. Watchdog500 ms, checksum/session/J2=J1, newest mailbox, STOP và trình tự khởi động cũ giữ lại. TRACK dùng nhịp riêng40 ms (tick15 ms), gồm kẹp; SPEED_SCALE tiếp tục tác động S-curve ở các chế độ cũ và lúc vào điểm đầu.
- Arduino CLI build đạt: ESP32-S3 UART **296149 byte flash /19632 byte RAM tĩnh**, Uno **16004 byte flash /859 byte RAM tĩnh**. Chưa upload board, chưa đo độ bám quỹ đạo/độ êm/độ trễ của servo và bus thật. Cần nạp cả master UART và Uno mới cùng EXE để dùng đầy đủ tính năng.
- EXE: `E:\App_robot_6dof\dist\Robot6DOF.exe`, **168588937 byte**, SHA256 `2797E333127ECF0617FB5D6C7264CA8040D552DB35717584DFE2E22D6403ED64`. EXE/build/log không đưa vào Git. Hướng dẫn vận hành: [HUONG_DAN_QUY_DAO.md](trajectories.md).

## 26/11/2026 — sửa phản hồi chậm khi theo encoder

- Đối chiếu `ArmRobot.ino` gốc: mặc định 20 ms/bước; bản trước ép 40 ms ở cả master và Uno. Khôi phục encoder UART 20 ms/bước, Uno sàn 20 ms; HOME/manual/auto tiếp tục gửi 40 ms. CAN pose 100 → 50 ms, fragment 3 → 1 ms. Không sửa app EXE/Wi-Fi master/góc/HOME/watchdog.
- Kiểm tra core Arduino ESP32 2.0.17 cục bộ: HardwareSerial TX mặc định `_txBufferSize(0)`. Đã đặt 2048 byte trước begin và kiểm tra chỗ trống trước snapshot; tránh đợi truyền telemetry dài trong vòng control. Mock kiểm tra TX đầy không ghi snapshot, còn chỗ thì ghi bình thường.
- Regression chạy `.ino` thật + protocol/assembly/slave state thật với fake sensor/Arduino/CAN: đổi E1 +30° ở hai pha thời gian. Trước sửa: bước PWM đầu tối đa **71 ms**, tới đích **1231 ms**, fail ngưỡng 750 ms. Sau sửa: **59 ms / 639 ms**, pass. Số liệu mô phỏng không bao gồm thời gian I/O driver và điện/cơ thật; không phải cam kết latency phần cứng.
- `run_pc_uart_tests.py`, `run_tests.py`, `run_angle_master_tests.py` đều đạt. Bao phủ 20 ms floor/40 ms requested, 1° mỗi nhịp/no catch-up, J2=J1, newest target, kẹp sau tay, STOP/session/watchdog, START/HOME, lỗi encoder.
- Arduino CLI compile cả hai đạt: S3 core 2.0.17 **286825 byte flash / 19528 byte RAM**; Uno **13462 byte flash / 709 byte RAM**. Không upload robot.
- Không đổi GUI/đóng gói nên EXE và hash bên dưới giữ nguyên. Cần nạp lại **cả hai board** để kích hoạt tốc độ mới; nếu Uno còn bản cũ sẽ tiếp tục ép 40 ms.

## Cập nhật 26/11/2026 — app UART/CAN và slave STEP

- `build.ps1` hoàn tất exit 0: **31/31 unittest**, source/frozen GUI UART-CAN, source/frozen native WebGL + loopback MOVE, source/frozen màn hình network cũ, frozen local Master/Slave. Test âm tính chiếm cổng UDP trả exit 1 đúng mong đợi. Các test mạng chạy có quyền loopback.
- UART-CAN smoke dùng adapter giả: không TX khi mở COM, START thủ công, góc mới vào viewer slave, camera demo, STOP khóa và không phát lại MOVE. Không mở COM/camera vật lý. GUI đóng bất đồng bộ sau khi worker dừng.
- Parser app kiểm tra XOR, schema, giới hạn, trạng thái cũ/trùng, đổi boot/epoch, START bị từ chối, STOP ưu tiên, hủy lệnh khi reconnect. Worker ghép khung UART bị chia nhỏ và gửi STOP khi ngắt.
- C host tests mới `firmware/tests/run_pc_uart_tests.py` đạt, gồm parser UART nghiêm ngặt, thứ tự uint32, các góc đi qua bộ ghép CAN và `slave_state.c` thật; chia bước 1°/40 ms, STOP.
- Harness C++ biên dịch **file `.ino` UART mới thật** với Arduino/SPI/sensor mocks: boot không chạy, START/HOME, CAN đi qua state machine slave thật, STOP/epoch chống phát lại, heartbeat PC >500 ms, lỗi encoder E3 giữ nguyên nguyên nhân đầu tiên, mất status CAN. Đây là mô phỏng phần mềm, không kiểm chứng timing/điện trên board.
- Arduino CLI compile `code_master_uart_101` đạt trên ESP32 core **2.0.17**, FQBN ESP32S3 CDC disabled: **286629 byte flash / 19528 byte RAM**. Không upload. Uno/Wi-Fi master/test cũ không sửa trong đợt này.
- STEP người dùng chuyển thành **423 mesh / 356707 tam giác**, nhúng offline. Native WebGL hiển thị được trong source và frozen app; ảnh smoke đã kiểm tra. Trục/chiều 3D dựng từ hình học, chưa hiệu chuẩn cơ khí; độ mở kẹp chỉ minh họa. Góc viewer là PWM command telemetry, không phải feedback đo servo.
- Giữ nguyên HTML master nhúng của `--uart-move`; không sửa STEP/HTML nguồn. Không có firmware Wi-Fi/HTTP/WebSocket trong sketch UART mới.

EXE mới: `E:\App_robot_6dof\dist\Robot6DOF.exe`, **168577949 byte**, SHA256:

```
3FB3D9FFB85647CE8C61126AB39876258848072ACDF783383096FC8CC30771AA
```

Chưa kiểm chứng: COM/camera USB thật, công suất/servo, độ êm thực tế, chiều/map từng khớp, độ chính xác trục CAD và độ mở kẹp. Xem [hướng dẫn chạy](operation.md); START bắt buộc, STOP/watchdog vẫn khóa, giữ HOME slave cũ.

## Cập nhật 27/10/2026 — 3D + UART MOVE

Môi trường bổ sung: Windows x64, Python 3.10.6, PyQtWebEngine 5.15.7 / QtWebEngine-Qt5 5.15.2; giữ bộ PyQt5/OpenCV/numpy/pyserial/PyInstaller ở mốc cũ.

| Kiểm tra | Kết quả |
|---|---|
| Toàn bộ unittest | **24/24 đạt** (13 cũ + 11 mới) |
| Control cũ UDP loopback / watchdog | Khoảng 49,9–50,9 Hz trong hai lần chạy; watchdog SerialThread và ngắt link GUI khoảng 500,0 ms |
| MOVE order, tám servo, J2=J1, từng giới hạn và delay | Đạt; HOME chính xác `MOVE 0 0 0 0 0 0 0 0 20\n` |
| Latest mailbox / reconnect | Không replay lệnh chờ; không tự gửi HOME khi kết nối |
| UART cấu hình 115200/8N1, đọc phản hồi | Đạt trên adapter giả và loopback |
| Ghi thiếu khung / giả lập rút USB | Ngắt worker, không ghi TX thành công sai, hủy debounce/Realtime |
| Slider/spin, preset, mở/đóng kẹp, reset nguyên tử | Đạt |
| Realtime | Debounce 100 ms, chỉ gửi pose cuối; bật checkbox không tự gửi |
| Quét COM | Trong QThread, giữ lựa chọn khi scan lại |
| HTML nhúng | Hash nguồn khớp; không sửa file HTML ngoài dự án |
| Native WebGL + J7 | 168 mesh; J7 mở/đóng 64→4 đơn vị minh họa, sáu góc tay giữ nguyên |
| Góc thực trong mô hình ở mọi MIN/MAX | Đúng với native controls, gồm Base +97° và Wrist 1 +91°; không bị clamp về ±90° của HTML cũ |
| Source `--uart-move --smoke-test` | Exit 0: TX/RX loop://, WebGL, pose 3D, shoulder duplicate, kẹp J7 |
| Frozen EXE `--uart-move --smoke-test` | Exit 0: đủ TX/RX, WebGL và J7; không mở COM thật |
| Frozen GUI thường, local Master/Slave | Exit 0; negative occupied-port local smoke exit 1 đúng mong đợi |
| `build.ps1` | Hoàn tất toàn bộ suite/build/smoke; không cần custom hook |
| `pip check` | Không có dependency xung đột |

Mô hình nguồn: `MASTER_V4_1_XEM_CHUYEN_DONG.html`, SHA256 `d9ca15ad460434f9576b8f29ee8da62b1ae14ea5f5e9ccf27ec9cf2921fc6c93`. Kẹp mới là hình học minh họa, không phải CAD/độ mở đã hiệu chuẩn. Các kiểm tra UART MOVE dùng adapter giả/loopback; chưa kết nối COM vật lý hoặc điều khiển motor/robot thật.

Binary mới tại **`E:\App_robot_6dof\dist\Robot6DOF.exe`**, **164.602.313 byte** (khoảng 157 MiB). SHA256:

```text
4065E06560D2DF4CB7A656F74DD8A583102C957CB6638258DC289BDA0B5EC09D
```

EXE bao gồm mô hình HTML và QtWebEngineProcess/resources/locales; không cần giữ đường dẫn mô hình nguồn hoặc tải thư viện 3D từ Internet. Chưa thử EXE trên một máy Windows sạch khác. Không dùng binary/hash ở mốc lịch sử 08/10 dưới đây để nhận diện bản có MOVE.

## Mốc lịch sử — 08/10/2026

Môi trường: Windows x64 (build 26200), Python 3.10.6, PyQt5 5.15.11, OpenCV 4.13.0, numpy 2.2.6, pyserial 3.5, PyInstaller 6.20.0 / hooks-contrib 2026.8.

| Kiểm tra | Kết quả |
|---|---|
| `python -m unittest discover -s tests -v` | 13/13 đạt |
| Control UDP thật giữa 127.0.0.1 và 127.0.0.2, UART giả | Khoảng 49,9 Hz trong lần đo gần nhất |
| Watchdog tại SerialThread, không có GUI và không có EMG qua mạng | EMG tại 500–516 ms từ DAT cuối trong các lần đo |
| E-stop / dữ liệu mới quay lại | Giữ dừng cho đến manual rearm |
| Checksum, byte UART chia đoạn, NaN/Inf, Min/Max | Đạt |
| Sequence trùng, challenge cũ, sai IP/port | Bỏ gói; không cập nhật góc |
| JPEG encode → chunks đảo thứ tự → assemble → decode → QImage | Đạt |
| Video CRC sai, chunk thiếu / hết hạn, giới hạn bộ đệm | Đạt |
| GUI Windows Master và Slave | Kiểm tra trực quan bố cục/chữ tiếng Việt |
| Đóng GUI khi QThread UDP và video receiver đang hoạt động | Thoát sạch |
| `main.py --smoke-test` | Exit code 0 |
| `dist\Robot6DOF.exe --smoke-test` | Exit code 0 |
| `pip check` | Không có dependency xung đột |
| Hai GUI local với UART giả lập, video UDP thật | DAT 50 Hz, hiển thị ảnh test, không mở COM thật |
| Nút ngắt UDP local (ngắt cả EMG qua mạng) | Slave watchdog tại khoảng 500,0 ms; phát UART EMG |
| Khôi phục UDP local | Nhận góc lại; giữ dừng đến manual rearm |
| Stop/Start camera trong cùng session mạng | Frame mới hiển thị ngay, không chờ ID bắt kịp |
| `.exe --local-test master --smoke-test` / `slave` | Exit code 0 |
| Hai GUI chạy cổng mặc định 15050/15051 | Góc/video hoạt động; không dùng cổng ngẫu nhiên thay cho cổng mặc định |
| Cố tình giữ cổng UDP rồi chạy smoke test local | Exit code 1; GUI báo lỗi IP/port; không khởi động video receiver khi control bind thất bại |

Chế độ local tự bind Master 127.0.0.1 và Slave 127.0.0.2, cùng port control/video, nên hai cửa sổ chạy trên cùng laptop. Dùng `test_local.cmd` để mở cả hai; launcher kiểm tra cả bốn endpoint và truyền cùng cặp port còn trống vào hai app bằng `--port`.

Đã xác định nguyên nhân lỗi WinError 10013 người dùng báo: `0.0.0.0:5050` được giữ bởi `svchost.exe` PID 11724, dịch vụ **CDPSvc** trên máy kiểm tra. Cặp 15050/15051 và 23000/23001 đã mở thành công đồng thời trên hai IP loopback. Mặc định mới là **15050/15051**. Không thay đổi dịch vụ/firewall Windows.

Bài smoke test cũ chỉ kiểm tra GUI nên vẫn trả code 0 khi UDP bind thất bại. Bản sửa kiểm tra cả UART giả lập, UDP bind và worker/ảnh video local. Script build cũng cố tình giữ một cổng để kiểm tra `.exe` báo thất bại đúng cách.

Bản `dist\Robot6DOF.exe` có dung lượng **88.306.467 byte**. SHA256:

```text
B58B8453744C0C0F68BBA90AC045DB8F57F27D77CD21987BA07CBE98A4E0C445
```

Đây là kết quả đo cục bộ của lần kiểm chứng, không bảo đảm jitter hoặc RTT trên Internet. Chưa có hai MCU, webcam thật, hai laptop trong tailnet hoặc robot vật lý để kiểm tra. Chưa thử `.exe` trên một máy Windows sạch khác. Cần kiểm tra firmware xử lý EMG, watchdog MCU, giới hạn khớp và tốc độ trước vận hành phần cứng.

Xem README để chạy lại test và build; không cần đưa thư mục tests lên máy chạy `.exe`.
