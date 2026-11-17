# Kiểm tra Wi-Fi ESP32-S3 độc lập

Tắt nguồn và tháo MCP2515/encoder khỏi ESP32, dùng nguồn USB ổn định. Đảm bảo slave đang khóa. Mở `WiFi_Test_101.ino`, chọn ESP32S3 Dev Module, USB CDC On Boot Disabled, flash/PSRAM đúng board; nạp qua USB–UART, xem Serial Monitor 115200.

Mạng: **Robot6DOF-101** / mật khẩu **robot101can**. Kênh 1, SSID không ẩn. Mở `http://192.168.4.1` sau kết nối. Log `[WIFI] AP_OK` là khởi tạo thành công; `[WIFI] ERROR` là thất bại và thử lại sau 3 giây. Dòng alive lặp 5 giây giúp phát hiện firmware có đang chạy hay reset.

Sketch không dùng CAN, encoder hay điều khiển servo; không có WebSocket/nút STOP. Không thay thế master vận hành. Khi test xong, nạp lại `code_master_101`, tắt nguồn rồi đấu lại mạch. File `wifi_start.h`/`network_config.h` giống bản master để dùng cùng thông số AP.
