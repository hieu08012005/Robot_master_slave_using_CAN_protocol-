# Kết quả kiểm chứng — 08/10/2026

Môi trường: Windows x64 (build 26200), Python 3.10.6, PyQt5 5.15.11, OpenCV 4.13.0, numpy 2.2.6, pyserial 3.5, PyInstaller 6.20.0 / hooks-contrib 2026.8.

| Kiểm tra | Kết quả |
|---|---|
| `python -m unittest discover -s tests -v` | 12/12 đạt |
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

Chế độ local tự bind Master 127.0.0.1 và Slave 127.0.0.2, cùng port control/video, nên hai cửa sổ chạy trên cùng laptop. Dùng `test_local.cmd` để mở cả hai; xem hướng dẫn trong README.

Bản `dist\Robot6DOF.exe` có dung lượng **88.304.904 byte**. SHA256:

```text
5DE4967581B16CBCA1074E334874B98BB8B122198E83E4030F4399A6CCE41F20
```

Đây là kết quả đo cục bộ của lần kiểm chứng, không bảo đảm jitter hoặc RTT trên Internet. Chưa có hai MCU, webcam thật, hai laptop trong tailnet hoặc robot vật lý để kiểm tra. Chưa thử `.exe` trên một máy Windows sạch khác. Cần kiểm tra firmware xử lý EMG, watchdog MCU, giới hạn khớp và tốc độ trước vận hành phần cứng.

Xem README để chạy lại test và build; không cần đưa thư mục tests lên máy chạy `.exe`.
