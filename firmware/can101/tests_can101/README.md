# Kiểm thử bản CAN 101

Từ thư mục cha có `code_master_101`, `code_slave_101`, `tests_can101`:

```powershell
python tests_can101/run_tests.py
```

Cần Python và GCC trong PATH. Không cần phần cứng; test liên kết trực tiếp các module C thật. Mã kiểm thử không được Arduino build vì nằm ngoài hai thư mục sketch.

Web smoke dùng Node.js, Chrome cài tại đường dẫn mặc định và Playwright:

```powershell
npm.cmd install --prefix .build/webtest playwright@1.56.1
node tests_can101/web_smoke.cjs
```

WebSocket được giả lập ở đầu trình duyệt để xác nhận DOM/trạng thái/nút thao tác; không kiểm tra stack Wi-Fi/WebSocket trên ESP32 hay bus vật lý. Ảnh desktop/mobile được xuất `.build/webtest/` để xem bố cục. Không đưa `.build` vào Git.
