# Kết quả kiểm chứng — 08/10/2026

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
