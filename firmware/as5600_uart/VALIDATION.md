# Kết quả kiểm thử firmware AS5600 — 03/11/2026

## Bổ sung sketch test một encoder — 10/11/2026: PASS

- Thư mục `AS5600_Single_Test`, dùng Wire phần cứng, mặc định SDA=GPIO20 và SCL=GPIO19, UART0 115200/8N1.
- `python tests/run_single_tests.py`: PASS với C11 và `-Wall -Wextra -Werror -pedantic -O2`. Kiểm tra địa chỉ thanh ghi/độ dài, mask 12 bit, góc biên, giữ raw để chẩn đoán khi cảnh báo nam châm, cả 16 tổ hợp lỗi đọc độc lập giữa STATUS/ANGLE/AGC/MAGNITUDE, xóa dữ liệu cũ và cờ ML/MH đồng thời.
- Arduino CLI 1.2.0 + esp32 2.0.17, FQBN `esp32:esp32:esp32s3:CDCOnBoot=default,USBMode=hwcdc,UploadMode=default`: build/link PASS; flash **275005 byte**, RAM tĩnh **18704 byte**. Chỉ sử dụng Wire tích hợp sẵn.
- Chưa nạp lên ESP32-S3 hoặc kiểm chứng góc/UART trên phần cứng trong phiên này. Dữ liệu trường được đọc tuần tự; góc có cảnh báo chỉ phục vụ chẩn đoán.

## Host tests: PASS

Đã chạy `python tests/run_tests.py` bằng Python 3.14 và GCC, với `-std=c11 -Wall -Wextra -Werror -pedantic -O2`.

Kiểm thử liên kết trực tiếp các file C thật (`soft_i2c_parallel.c`, `as5600.c`, `uart_report.c`) với mô hình AS5600 phản hồi theo cạnh SCL/SDA:

- 1, 4 và 6 kênh, từng kênh có góc khác nhau; kiểm tra mask 12 bit và thứ tự byte.
- Địa chỉ `0x36`, thanh ghi STATUS `0x0B`, RAW ANGLE `0x0C/0x0D`, repeated START, STOP, ACK byte đầu và NACK byte cuối.
- Rút một số hoặc tất cả cảm biến; không giữ lại góc cũ sau mất kết nối.
- NACK riêng từng bước: địa chỉ ghi, thanh ghi, địa chỉ đọc.
- Một SDA bị giữ LOW: loại riêng kênh đó và vẫn đọc được các kênh khác, có thử phục hồi bus.
- SCL chung bị giữ LOW: báo lỗi mọi kênh trong thời gian hữu hạn; đọc lại được khi hết lỗi.
- Cờ thiếu/yếu/mạnh nam châm và góc tại raw 0, 1024, 2048, 4095.
- Dòng UART, timestamp 32 bit, CRLF, ẩn góc lỗi, số kênh và giới hạn buffer.

## Biên dịch ESP32-S3: PASS (4 và 6 kênh)

- Arduino CLI 1.2.0, esp32 by Espressif Systems 2.0.17 đang cài trên máy.
- FQBN: `esp32:esp32:esp32s3:CDCOnBoot=default,USBMode=hwcdc,UploadMode=default`.
- Bản mặc định 6 kênh: flash **262377 byte**, RAM tĩnh **18408 byte**.
- Bản 4 kênh: biên dịch với `-DENCODER_COUNT=4` cho cả C và C++, flash **262377 byte**, RAM tĩnh **18408 byte**. File binary khác bản 6 kênh; kích thước bằng nhau không có nghĩa cùng nội dung.
- Kiểm tra qua cả compiler C và linker Arduino/C++, không dùng thư viện AS5600 bên ngoài.

## Giới hạn đã biết

Chưa nạp hoặc đo trên ESP32-S3/cảm biến thật trong phiên làm việc này. Chưa xác nhận nam châm, điện trở, boot với GPIO0/45, dung lượng flash/PSRAM thực tế, cổng USB–UART trên board cụ thể, dạng sóng I²C hay dữ liệu UART thực tế. Ảnh pinout không đủ xác nhận các chi tiết phần cứng đó. Xem README trước khi đấu/nạp.

Đây là bổ sung firmware đo độc lập, không sửa GUI/PyQt5, gói EXE, watchdog hoặc giao thức điều khiển Windows. Không thực hiện smoke test GUI/frozen EXE vì không có thay đổi ở các thành phần này.
