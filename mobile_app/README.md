# Mobile App (Flutter BLE) & GitHub CI Build

Ứng dụng di động giao tiếp trực tiếp qua **BLE + HMAC-SHA256** với firmware ESP32 (`ESP32-MOTO-KEY`), không cần mạng hay host web.

## Cách build tự động bằng GitHub Actions

1. Tạo một repository trên GitHub (public hoặc private).
2. Push toàn bộ thư mục `D:\AI\esp32-moto-smartkey` lên GitHub:
   ```powershell
   cd D:\AI\esp32-moto-smartkey
   git init
   git add .
   git commit -m "Initial ESP32 Moto Smartkey + Flutter app + CI"
   git branch -M main
   git remote add origin https://github.com/<username>/<repo>.git
   git push -u origin main
   ```
3. Mở tab **Actions** trên GitHub:
   - Mỗi lần push vào `mobile_app/`, job **Build Android APK** tự chạy và xuất file `app-release.apk` trong mục **Artifacts**.
   - Để build thêm **iOS (`.ipa`)**, vào **Actions -> Build Mobile App -> Run workflow** (tích chọn *Build iOS unsigned IPA*) hoặc gắn tag `v1.0.0` (`git tag v1.0.0 && git push origin v1.0.0`) để tạo luôn bản phát hành trong mục **Releases**.

## Cách cài lên điện thoại

- **Android**: Tải `app-release.apk` từ GitHub Actions Artifacts (giải nén file zip của GitHub) -> chép vào điện thoại -> bấm cài đặt trực tiếp.
- **iPhone / iPad**:
  - Do file `esp32-moto-smartkey-unsigned.ipa` chưa ký chứng chỉ Apple Developer trả phí (\$99/năm), hãy dùng công cụ miễn phí trên Windows như **Sideloadly** hoặc **AltStore** (đăng nhập Apple ID thường) để ký và cài vào iPhone (cần refresh lại sau mỗi 7 ngày).
  - Nếu bạn có tài khoản Apple Developer trả phí, có thể thêm bước ký `.p12` + `.mobileprovision` vào workflow để cài Ad-Hoc hoặc qua TestFlight.
