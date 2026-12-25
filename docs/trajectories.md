# Ghi và phát quỹ đạo trên laptop — 28/11/2026

## Chuẩn bị

Mở `dist/Robot6DOF.exe`, kết nối COM master ESP32-S3 ở 115200/8N1. Bản này cần nạp lại cả hai sketch:

- Master: `firmware/master_esp32/master_esp32.ino`.
- Uno: `firmware/slave_uno/slave_uno.ino`.

Chế độ Internet cần app mới ở **cả hai laptop** và nạp `firmware/gateway_nano/gateway_nano.ino` mới vào Nano để ghi chạy theo/phát mà không bấm CHO PHÉP. Không cần nạp robot để chạy các kiểm thử mô phỏng. Firmware cũ vẫn dùng được với luồng cấp quyền cũ.

Giữ các chân đấu, giới hạn góc, chiều encoder và HOME đã hiệu chuẩn của robot. Không nạp nhầm sketch giữa hai board. Các chế độ điều khiển cũ vẫn dùng được; master cũ sẽ không bật chức năng quỹ đạo, Uno cũ sẽ không cho phát lại. App nhận khả năng từ firmware, không suy đoán theo tên COM.

## Tạo chương trình

1. Đợi encoder zero **50/50**, cả 7 cảm biến OK, slave đã khóa và CAN/PWM tốt. Đặt scale kẹp mong muốn trước khi ghi.
2. Mở tab **Quỹ đạo**, nhập tên. Mặc định bỏ chọn **Slave chạy theo trong lúc ghi**: slave giữ lệnh PWM hiện tại, không về HOME và không chạy theo master. Nếu chọn tùy chọn này, START sẽ về/giữ HOME theo trình tự cũ rồi mới bắt đầu ghi và chạy theo.
3. Bấm **START ghi**. Chờ báo **Đang ghi quỹ đạo**, rồi thao tác master và kẹp. Khi dùng chế độ chạy theo, thao tác trong lúc HOME chưa được ghi.
4. Bấm **Kết thúc ghi**; app dừng phiên điều khiển. Bấm **Lưu** để lưu tên và toàn bộ mẫu trên PC. **Bỏ bản ghi** hủy bản tạm. Cần ít nhất hai mẫu.
5. Có thể lặp lại để thêm nhiều chương trình, kể cả cùng tên. Mỗi lần Lưu tạo một file riêng; không ghi đè chương trình cũ. App không cho thay scale trong lúc ghi hoặc phát.

Mỗi mẫu chứa thời gian từ mẫu đầu và bảy **góc lệnh robotAngle** đã áp dụng zero/chiều/gain/scale/giới hạn, thứ tự J0, J1, J3, J4, J5, J6, J7; J2 luôn bằng J1. Đây là quỹ đạo trong không gian khớp, không phải đường thẳng Cartesian hay phép đo vị trí servo thực. Thời gian lấy từ master, không lấy theo thời điểm PC nhận UART. Tối đa 30.000 mẫu / khoảng 10 phút; tới giới hạn thì tự kết thúc, người dùng vẫn cần bấm Lưu.

## Lưu trữ và danh sách

Thư mục: `%LOCALAPPDATA%\Robot6DOF\trajectories` (thường là `C:\Users\ADMIN\AppData\Local\Robot6DOF\trajectories`). Mỗi chương trình là một file JSON có tên mã ngẫu nhiên, kèm tên hiển thị, thời gian tạo, mẫu và thông tin cấu hình encoder/scale lúc ghi. Có thể sao lưu cả thư mục sang máy khác. **Làm mới** quét lại danh sách; **Xóa chương trình** có hộp xác nhận và chỉ xóa chương trình đang chọn.

Ghi file qua file tạm rồi đổi tên nguyên tử, tránh làm hỏng chương trình cũ khi lưu thất bại. Lỗi lưu giữ bản tạm trong app để thử lại. Bản chưa Lưu nằm trong RAM và mất khi đóng app. File sai cấu trúc, sai giới hạn, thiếu mẫu liên tục hoặc quá lớn bị bỏ qua và báo số lượng; không phát nội dung không hợp lệ. Đọc/ghi/quét file chạy trong QThread riêng.

## Phát lại

1. Chọn chương trình đã lưu và bấm **▶ Chạy chương trình** khi slave đã khóa, kết nối tốt. Chọn tên trong danh sách chưa làm robot chạy. Lưu hoặc bỏ bản ghi tạm trước.
   Với app mới trên cả hai laptop và firmware Nano mới, không cần bấm CHO PHÉP trong app Slave hoặc PERMIT trên Nano cho mỗi lượt chạy chương trình/ghi chạy theo. Sau E-stop, watchdog, lỗi hoặc mất kết nối, cần cấp quyền lại thủ công tại Slave. Ghi giữ yên vẫn không cần Slave.
2. Slave về HOME và giữ HOME theo trình tự hiện có, rồi tới điểm đầu bằng chuyển động S-curve cũ. Khi master báo sẵn sàng, app mới bắt đầu đồng hồ quỹ đạo.
3. App nội suy các mẫu theo thời gian và gửi đích mới nhất mỗi khoảng 40 ms. Uno nội suy J0–J6 và cập nhật trực tiếp đích J7 khi nhận gói TRACK hợp lệ. Phát kết thúc khi hết thời gian và telemetry góc lệnh xác nhận điểm cuối. Sau 5 giây chờ xác nhận, app dừng và báo lỗi.
4. Chỉ chạy **một lượt**, không tự lặp. STOP dùng chung ở đầu giao diện. Muốn chạy lần nữa cần chủ động bấm Chạy quỹ đạo.

Phát theo thời gian gốc 1×. `SPEED_SCALE` của Uno tiếp tục dùng cho chuyển động S-curve ở HOME, tới điểm đầu và các chế độ cũ; không thay đổi đồng hồ TRACK. Trong TRACK, Uno nội suy tuyến tính tới đích mới trong 40 ms, cập nhật lệnh mỗi 15 ms. CAN, UART, lịch Windows và khả năng bám của servo tạo sai lệch thời gian; chưa xác nhận quỹ đạo hoặc độ êm trên robot thật. Trước khi vận hành, thử một bản ghi ngắn, nhỏ quanh HOME và đối chiếu robot thực. Mô hình 3D hiển thị góc lệnh PWM, không phải encoder trên slave.

## Khôi phục sau lỗi/mất mạng

Áp dụng cho **Playback** và **Follow master/ánh xạ encoder**; không tự hoàn thiện bản ghi bị mất mẫu. Watchdog vẫn khóa trong 500 ms, bỏ mục tiêu chưa gửi và đổi phiên như trước. Sau lỗi/E-stop, heartbeat không mở khóa. App giữ mốc trong RAM của phiên app đang mở; kết nối lại chỉ cập nhật trạng thái, không gửi lại chuyển động.

1. Khắc phục mạng/UART/encoder/CAN/PWM, nhả E-stop và cấp quyền mới tại Slave. Chờ Slave đã khóa và có góc lệnh mới. Hộp phục hồi nằm trên màn hình chính, hiện nguyên nhân và điều kiện còn thiếu.
2. Kiểm tra robot/vật đang cầm/vùng chuyển động rồi đánh dấu ô xác nhận. Góc Slave là góc lệnh PWM, **không phải phép đo tư thế vật lý**; app không tự phát hiện servo bị dịch chuyển hoặc mất nguồn công suất.
3. Chọn **Chạy tiếp từ vị trí hiện tại**: không HOME. Playback giữ con trỏ của TRACK đã được controller/Slave xác nhận, không cộng thời gian chờ vào chương trình; controller khởi động từ góc đang giữ, tới mốc đó bằng chuyển động MOVE rồi mới tiếp tục đồng hồ TRACK. Có thể có đoạn nối ngắn tới mốc được xác nhận. Ánh xạ giữ tư thế Slave, lấy mẫu Master khỏe đầu tiên làm mốc tương đối mới; dịch chuyển Master tiếp theo tạo dịch chuyển tương ứng ở Slave, vẫn chặn biên khớp. Sau một START mới, ánh xạ gốc được dùng lại.
4. Hoặc chọn **Dừng chương trình + về HOME**: bỏ phần còn lại, gửi lệnh HOME riêng, giữ HOME 3 giây rồi khóa. Không chạy lại chương trình/ánh xạ sau HOME. HOME không cần encoder Master khỏe, nhưng vẫn cần mạng/UART, CAN/PWM, E-stop và quyền Slave hợp lệ.

Nếu controller đã reboot hoặc Slave báo BOOT, app chặn Chạy tiếp; chỉ cho chọn HOME sau kiểm tra và cấp quyền. Tắt app làm mất mốc tạm; không có tự khôi phục sau mất nguồn. Nút STOP thông thường hủy mốc và giữ góc như trước, không tự HOME. Với firmware cũ, hai lựa chọn giữ bị khóa và hiện yêu cầu cập nhật; không thay RESUME bằng START cũ vì START cũ sẽ HOME.

Internet cần EXE mới trên cả hai laptop và `firmware/gateway_nano`; Local cần `firmware/master_esp32` mới. Giao thức CAN/Uno không đổi. Trước khi dùng trên robot thật, thử ngắt mạng và lỗi encoder với động tác nhỏ gần HOME; các kiểm thử trong repo chỉ kiểm chứng phần mềm và góc lệnh.

## STOP, lỗi và log

- PC gửi heartbeat 100 ms; watchdog điều khiển vẫn 500 ms. TRACK không thay thế heartbeat. STOP/mất phiên/mất kết nối hủy phiên; kết nối lại không tự phát lại lệnh hoặc chương trình. STOP trong lúc file còn đang tải cũng hủy yêu cầu phát đó.
- Thiếu/sai thứ tự mẫu, checksum lỗi, khoảng mẫu quá 150 ms hoặc mất mẫu quá 200 ms khi đang ghi sẽ hủy bản ghi và dừng phiên. Không lưu bản thiếu dữ liệu như một bản hoàn chỉnh. Khi slave lỗi CAN/PWM/đổi phiên trong lúc ghi giữ yên, master cũng dừng ghi.
- STOP giữ lệnh PWM cuối, không cắt nguồn servo. Ghi giữ yên không tự bật lại PWM khi slave chưa sẵn sàng.
- Master vẫn có log `[START]`, `[HOME]`, `[RECORD]`, `[PLAY]`, `[SLAVE SESSION]` và nguyên nhân khóa. Log chỉ báo các mốc, không in từng mẫu. Các khung UART sai được gom thành một dòng đếm tối đa mỗi giây khi có chỗ TX.
- Góc ghi truyền bằng khung gọn 50 Hz; telemetry đầy đủ giảm còn 5 Hz trong lúc ghi (bình thường 10 Hz). Không chờ UART rảnh trong vòng điều khiển: trạng thái cũ được bỏ, mẫu không gửi được được đếm và app hủy bản ghi. App không ghi log các dòng mẫu, HB hay TRACK định kỳ. Log xoay vòng nằm tại `%LOCALAPPDATA%\Robot6DOF\can-uart.log`.

## Kiểm chứng phần mềm

Kiểm thử tự động gồm lưu nguyên tử/xóa/file lỗi, timestamp vòng uint32, mất mẫu, STOP/ngắt kết nối, hủy tải sau STOP, nội suy/thời điểm phát và firmware cũ. Kiểm thử sketch master thật với CAN/slave giả lập xác nhận ghi giữ yên không phát chuyển động, ghi theo sau HOME, phát đồng thời tay/kẹp, watchdog và lỗi. GUI source/frozen kiểm tra WebGL, UART mô phỏng, ghi → lưu → danh sách → phát → xóa. Không mở COM robot trong các smoke test.
