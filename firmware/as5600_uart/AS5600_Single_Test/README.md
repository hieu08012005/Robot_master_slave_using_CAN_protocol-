# Test riêng một encoder AS5600 trên ESP32-S3

Mở **AS5600_Single_Test.ino** trong Arduino IDE. Sketch dùng I²C phần cứng `Wire` có sẵn trong board package ESP32 để kiểm tra độc lập từng module. Các file `.c/.h` cùng thư mục được build tự động, không cần cài thư viện AS5600.

## Cách test từng cái

1. Tắt nguồn. Tách một module khỏi dây cũ và chỉ nối module cần test: **SDA → GPIO20, SCL → GPIO19, GND → GND**, nguồn 3.3 V phù hợp với module. SDA/SCL cần pull-up lên 3.3 V; kiểm tra điện trở sẵn trên module. Không nối SDA/SCL lên 5 V.
2. Nạp sketch bằng cổng **USB–UART**, chọn **ESP32S3 Dev Module**, **USB CDC On Boot → Disabled** và cấu hình flash đúng board. GPIO19/20 đang dùng cho I²C nên không dùng cổng native USB/OTG. UART0 TX=GPIO43, RX=GPIO44.
3. Mở Serial Monitor **115200 baud**, chờ dữ liệu tự chạy mỗi khoảng 100 ms.
4. Đặt nam châm đúng tâm IC AS5600, xoay chậm một vòng và quan sát góc/raw/trạng thái. Góc phải thay đổi theo chuyển động; khi qua vị trí 360° sẽ trở về gần 0°.
5. Tắt nguồn, thay bằng module tiếp theo vào **cùng bộ dây GPIO20/19**, lặp lại. Dùng cùng nam châm tốt và cùng khoảng cách để so sánh module.

Nếu muốn đọc riêng một encoder trong hệ dây đang có, đổi **TEST_SDA_PIN** trong `test_config.h` thành `20`, `21`, `47`, `48`, `45` hoặc `0` theo kênh cũ; SCL vẫn `19`. Chỉ có một SDA được chương trình sử dụng. Cách tách riêng từng module ở trên giúp loại trừ ảnh hưởng của hệ dây chung khi chẩn đoán. GPIO0/45 có thể ảnh hưởng boot; khuyến nghị test các module đó bằng cách chuyển sang cùng GPIO20/19. Xem lưu ý chân boot và nguồn trong [README chung](../README.md).

## Ví dụ dòng dữ liệu

```text
t=100 ms | angle=90.000 deg raw=1024 | STATUS=0x30 MD=1 ML=1 MH=0 [MAG_WEAK] | AGC=128 | MAG=321
```

Các số trên chỉ minh họa định dạng, không phải ngưỡng đạt của mọi module.

- `angle`: RAW ANGLE × 360 / 4096, hiển thị 0…359.912°, không phải góc tương đối đã hiệu chuẩn của khớp robot.
- `raw`: 12 bit, 0…4095.
- `MD`: chip báo đã phát hiện nam châm.
- `ML` / `MAG_WEAK`: chip báo từ trường yếu, AGC chạm giới hạn khuếch đại cao.
- `MH` / `MAG_STRONG`: chip báo từ trường mạnh, AGC chạm giới hạn khuếch đại thấp.
- `AGC`: mức khuếch đại tự động (datasheet: 0…128 ở chế độ 3.3 V, 0…255 ở chế độ 5 V), dùng để so sánh khi chỉnh nam châm; không phải giá trị góc.
- `MAG`: độ lớn tín hiệu CORDIC 12 bit, không phải đơn vị mT và không có một ngưỡng đạt chung được đặt trong sketch.
- `MAG_FLAGS_CONFLICT`: đọc thấy cả ML và MH cùng bật; kiểm tra lại giao tiếp/nguồn/module, chưa kết luận từ trường yếu hay mạnh.
- `*_READ_ERR`: giao dịch I²C không đọc đủ byte; dữ liệu tương ứng in `--`, không dùng lại giá trị cũ. Kiểm tra nguồn, GND, SDA/SCL và pull-up.

**Bản test vẫn in góc kể cả MAG_WEAK, MAG_STRONG hoặc NO_MAG** để bạn nhìn được phản ứng khi dịch chuyển nam châm. Các góc đang có cảnh báo chỉ dùng chẩn đoán; việc đọc được raw không xác nhận góc chính xác. Bản 6 encoder cũ vẫn giữ cách ẩn góc khi có cảnh báo.

Với lỗi MAG_WEAK, thử cùng viên nam châm đã cho `OK` trên một module khác, đặt đúng tâm và chỉnh khoảng cách. AS5600 dùng nam châm từ hóa theo đường kính. Không ghi/burn OTP hoặc thay đổi zero bằng sketch này.

## Các file

- `test_config.h`: SDA/SCL, UART, timeout và chu kỳ đọc.
- `as5600_diag.c/.h`: đọc STATUS `0x0B`, RAW ANGLE `0x0C/0x0D`, AGC `0x1A`, MAGNITUDE `0x1B/0x1C`; từng trường có cờ đọc thành công riêng.
- `AS5600_Single_Test.ino`: backend Wire, UART và vòng lặp Arduino. Các thanh ghi được đọc lần lượt, không phải một mẫu chụp đồng thời.

Kiểm thử host: `python tests/run_single_tests.py` từ thư mục gốc `E:\code_robot6_dof`. Kết quả build/test nằm trong `VALIDATION.md` ở thư mục gốc. Chưa xác nhận trên phần cứng thật.

Tham khảo [datasheet AS5600](https://look.ams-osram.com/m/7059eac7531a86fd/original/AS5600-DS000365.pdf).
