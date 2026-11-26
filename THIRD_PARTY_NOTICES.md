# Thư viện và tài sản nhúng

Mô hình slave bổ sung 26/11/2026 lấy từ STEP do người dùng cung cấp `V3-Robot_6DOFSTEM_In_3D_200826.STEP`. Chuyển thành 423 mesh bằng FreeCAD 1.1.4, giảm còn 356707 tam giác, nén vào `main.py`; không nhúng runtime FreeCAD. Hash STEP lưu ở `SLAVE_STEP_SHA256`. Phần viewer slave dùng lại Three.js bên dưới; khớp/chiều cần hiệu chuẩn thực tế, kẹp minh họa. File CAD gốc không bị sửa và không được đưa vào Git.

Mô hình HTML do người dùng cung cấp: `MASTER_V4_1_XEM_CHUYEN_DONG.html`, SHA256 `d9ca15ad460434f9576b8f29ee8da62b1ae14ea5f5e9ccf27ec9cf2921fc6c93`. Ứng dụng nhúng nguyên bản nén trong `main.py`, sau đó thêm phần điều khiển/khớp kẹp khi nạp. Không sửa file nguồn ngoài dự án.

## Three.js — MIT license

Thư viện Three.js nằm sẵn trong HTML; nội dung giấy phép từ `viewer/vendor/THREE-LICENSE.txt`:

```text
The MIT License

Copyright © 2010-2023 three.js authors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

PyQt5 và PyQtWebEngine được phân phối theo giấy phép của nhà cung cấp; các file license của thư viện và Qt được công cụ đóng gói thu thập theo hooks.
