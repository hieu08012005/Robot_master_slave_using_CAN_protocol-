# Kiểm thử RobotMaster7 — 10/11/2026

- `python tests/run_tests.py`: PASS. GCC C11 với `-Wall -Wextra -Werror -pedantic`. Kiểm tra bus 7 SDA có giá trị riêng, START/repeated START/STOP/ACK/NACK, lỗi SDA/SCL và khôi phục. Kiểm tra lấy mốc đứng yên, chuyển qua 0°/360°, ánh xạ 7→8, J2=J1, giới hạn, parser MOVE 9 số với LF, giới hạn bước, thời gian chờ, chỉ giữ tư thế mới nhất, lỗi kênh thứ 7, khóa/rearm, watchdog 500 ms và tràn millis.
- `python tests/check_slave.py "C:\Users\ADMIN\Downloads\01. Robot6DOF\01. Robot6DOF\ArmRobot-Arduino Code\ArmRobot.ino"`: PASS. Đối chiếu parser, baud, vai đồng bộ, bảng HOME/chiều và mọi góc nguyên trong khoảng gửi với giới hạn servo/PWM thực tế.
- SHA256 file slave đã đối chiếu: `440583044e1b0e7e6fb263a7a238614a4fe5b1a09d09fd795cda5b811f23dc61`. Không sửa file đó.
- Arduino CLI 1.2.0, esp32 2.0.17, FQBN `esp32:esp32:esp32s3:CDCOnBoot=default,USBMode=hwcdc,UploadMode=default`: PASS, **263949 byte flash**, **18616 byte RAM tĩnh**.
- Chưa nạp hoặc chạy trên robot thật, chưa đo UART vật lý hoặc kiểm tra chiều quay/tỉ số truyền từng khớp. Mức +1 và tỉ số 1:1 là cấu hình ban đầu cần đối chiếu cơ khí. Chưa xác định biến thể bộ nhớ của board để khẳng định GPIO35 sử dụng được.
- Pacing chỉ mô phỏng thời gian vòng lặp slave, không thay thế ACK. Không xác nhận dừng động cơ khi mất dây/lỗi vì firmware slave không hỗ trợ chức năng này.
- Không thay đổi GUI, EXE hay giao thức điều khiển của ứng dụng Windows; không chạy smoke GUI/frozen cho bổ sung firmware độc lập này.
