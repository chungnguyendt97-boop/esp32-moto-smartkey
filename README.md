# ESP32 Moto Smartkey (BLE + HMAC-SHA256)

Hệ thống khóa thông minh cho xe máy sử dụng **ESP32** và **điện thoại** qua kết nối **Bluetooth Low Energy (BLE)**, không phụ thuộc Internet.

## Tính năng chính

- **Bảo mật Challenge-Response HMAC-SHA256**: Mỗi kết nối/lệnh đều sử dụng mã ngẫu nhiên `nonce` 16 byte một lần (`esp_fill_random`) + mã PIN lưu trong bộ nhớ NVS (`Preferences`). PIN không bao giờ truyền thô qua Bluetooth, chống nghe lén và phát lại (replay attack), tự khóa tạm 30 giây nếu sai 5 lần liên tiếp.
- **Điều khiển 3 kênh Relay**:
  - **Mở/Khóa nguồn chính (IGN/ACC)** (`GPIO 26`)
  - **Đề máy (Starter Pulse)** (`GPIO 27`) — chỉ cho phép khi đã mở khóa, kích xung không chặn 750ms kèm thời gian hồi 3s tránh kẹt đề
  - **Tìm xe (Find Bike)** (`GPIO 25`) — nháy còi/xi-nhan 3 nhịp
- **Tự động mở/khóa khi lại gần (Proximity BLE)** *(tùy chọn bật/tắt)*:
  - Đo cường độ tín hiệu `RSSI` trung bình trượt + ngưỡng trễ (hysteresis) để mở khi lại gần và khóa khi đi xa hoặc mất kết nối sau 12s.
  - **Khóa an toàn khi đang chạy xe**: Nếu cảm biến `GPIO 35` báo động cơ đang nổ, hệ thống **tuyệt đối không tự tắt máy** khi rớt BLE hoặc yếu tín hiệu.
- **Giám sát điện áp ắc quy 12V** qua ADC (`GPIO 34`).
- **Web App điều khiển trực tiếp** bằng trình duyệt qua **Web Bluetooth API** (`webapp/index.html`).

---

## Cấu trúc dự án

- [platformio.ini](platformio.ini) — Cấu hình PlatformIO (`esp32dev`, `NimBLE-Arduino@^2.1.2`)
- [include/config.h](include/config.h) — Cấu hình chân GPIO, cực tính relay, ngưỡng RSSI, thời gian an toàn
- [include/security.h](include/security.h) & [src/security.cpp](src/security.cpp) — Xác thực HMAC-SHA256 (`mbedtls`) và lưu PIN/cấu hình trong NVS
- [include/moto_controller.h](include/moto_controller.h) & [src/moto_controller.cpp](src/moto_controller.cpp) — Điều khiển relay không chặn, nút nhấn, cảm biến, đo áp ắc quy
- [include/ble_service.h](include/ble_service.h) & [src/ble_service.cpp](src/ble_service.cpp) — BLE GATT Server (`ESP32-MOTO-KEY`), xử lý hàng đợi lệnh và Proximity RSSI
- [src/main.cpp](src/main.cpp) — Điểm khởi chạy chính
- [webapp/index.html](webapp/index.html) — Giao diện Web App / PWA điều khiển trên trình duyệt qua Web Bluetooth (hỗ trợ cài ra màn hình chính & chạy offline sau lần mở đầu tiên)
- [mobile_app/](mobile_app/README.md) — Ứng dụng Flutter (Android/iOS) giao tiếp BLE trực tiếp không cần web
- [.github/workflows/build-mobile.yml](.github/workflows/build-mobile.yml) — GitHub Actions CI tự động build file `.apk` (Android) và `.ipa` (iOS)
- [.github/workflows/deploy-pages.yml](.github/workflows/deploy-pages.yml) — GitHub Actions CI tự động triển khai `webapp/` lên **GitHub Pages** (`https://`)
- [docs/SO_DO_MACH.md](docs/SO_DO_MACH.md) — Sơ đồ đấu nối phần cứng và lưu ý an toàn điện xe máy

---

## Hướng dẫn biên dịch & nạp Firmware

1. Cắm ESP32 vào máy tính qua cáp USB.
2. Mở terminal trong thư mục `D:\AI\esp32-moto-smartkey`:
   ```powershell
   pio run
   pio run --target upload
   pio device monitor
   ```
3. Mã PIN mặc định lần đầu là **`123456`** (có thể đổi trực tiếp trên Web App và sẽ được lưu vào NVS của ESP32).

---

## Hướng dẫn dùng Web App trên điện thoại

Web Bluetooth API yêu cầu trình duyệt hỗ trợ và chạy ở ngữ cảnh bảo mật (`https://` hoặc `http://localhost`):

- **Trên Android**: Dùng **Google Chrome** hoặc **Edge** (bật Bluetooth + Vị trí nếu Android yêu cầu để quét BLE).
- **Trên iPhone/iPad**: Safari chưa hỗ trợ Web Bluetooth; hãy cài app trình duyệt **Bluefy** trên App Store để mở trang Web App.
- **Chạy thử từ máy tính (USB)**:
  1. Chạy `.\webapp\serve.ps1` (mở server tại `http://localhost:8080`).
  2. Trên máy tính mở Chrome vào `http://localhost:8080`, hoặc dùng cáp USB với Android (`adb reverse tcp:8080 tcp:8080`) rồi mở `http://localhost:8080` trên Chrome điện thoại.
- **Dùng thực tế ngoài đường (GitHub Pages PWA)**:
  1. Trên GitHub vào **Settings -> Pages -> Build and deployment -> Source**, chọn **GitHub Actions**.
  2. Khi push lên `main`, workflow [.github/workflows/deploy-pages.yml](.github/workflows/deploy-pages.yml) sẽ tự xuất bản Web App lên địa chỉ `https://<username>.github.io/<repo>/`.
  3. Mở link đó trên **Chrome/Edge (Android)** (có thể chọn *Thêm vào màn hình chính / Cài đặt ứng dụng* để dùng offline như app) hoặc trình duyệt **Bluefy (iPhone/iPad)** — nhớ bật Bluetooth (và Vị trí nếu Android yêu cầu).

> [!NOTE]
> Trình duyệt web sẽ tạm dừng kết nối Web Bluetooth khi bạn khóa màn hình điện thoại lâu. Nếu bạn muốn mở khóa tự động hoàn toàn **khi điện thoại vẫn nằm trong túi quần tắt màn hình**, hãy phát triển thêm bước tiếp theo là app mobile chạy nền (Android Foreground Service / Flutter BLE) kết nối vào đúng bộ GATT UUID của firmware này.
