# Sơ đồ đấu nối & Phần cứng ESP32 Moto Smartkey

> [!CAUTION]
> **An toàn điện xe máy:** Điện ắc quy xe máy (12V–14.8V khi sạc) có xung nhiễu cao áp rất mạnh từ bugi và cuộn đề. Luôn dùng **cầu chì 3A–5A**, **diode bảo vệ**, và **mạch hạ áp (Buck)** chất lượng trước khi cấp nguồn cho ESP32. Tuyệt đối thử nghiệm hoàn chỉnh trên bàn với LED/đồng hồ đo trước khi lắp lên xe thật.

## 1. Danh sách linh kiện gợi ý

1. **ESP32 DevKit V1** (WROOM-32, 30 hoặc 38 chân).
2. **Module 4 Relay 5V có Optocoupler cách ly** (hoặc 3 Relay rời 12V/30A điều khiển qua transistor/optocoupler).
   - *Lưu ý:* Với dây **ổ khóa chính (IGN/ACC)** và **nút đề**, nên dùng Relay 12V chịu dòng cao (**Relay ô tô/xe máy 30A–40A**), kích qua Relay 5V trên module hoặc mạch MOSFET/Opto.
3. **Mạch hạ áp DC-DC Buck Converter 12V -> 5V** (LM2596 hoặc MP1584EN có tụ lọc đầu vào >= 25V) cấp vào chân `VIN (5V)` của ESP32 và `VCC` của module relay.
4. **Mạch bảo vệ đầu vào 12V**:
   - 1x Cầu chì 3A (nối ngay sau cực `+` ắc quy).
   - 1x Diode Schottky `1N5819` hoặc `SS34` chống ngược cực.
   - 1x Tụ điện `1000uF / 25V` + `100nF` lọc nhiễu nguồn trước module Buck.
5. **Đo áp ắc quy (tùy chọn)**: 1x Điện trở `47kΩ` + 1x `10kΩ` + 1x Zener `3.3V` bảo vệ chân ADC `GPIO 34`.
6. **Cảm biến máy đang nổ (tùy chọn nhưng rất khuyến nghị)**: 1x Optocoupler `PC817` + điện trở `2.2kΩ` lấy tín hiệu đèn pha/bơm xăng/cuộn kích hoặc rơ-le sạc (>13.2V) để báo cho ESP32 biết động cơ đang chạy.
7. **Còi Buzzer 5V (Active Buzzer)** + **1x Nút nhấn vật lý** (dự phòng).

---

## 2. Sơ đồ khối kết nối

```mermaid
flowchart LR
    BAT["Ắc quy 12V (cầu chì 3A)"] --> PROT["Diode chống ngược + Tụ 1000uF/25V"]
    PROT --> BUCK["Buck 12V -> 5V"]
    BUCK --> ESP["ESP32 DevKit V1 (VIN 5V)"]
    BUCK --> RELAY_VCC["Module Relay 5V (VCC)"]

    ESP -->|GPIO 26| R1["Relay 1: Ổ khóa chính (IGN/ACC)"]
    ESP -->|GPIO 27| R2["Relay 2: Nút đề (Starter)"]
    ESP -->|GPIO 25| R3["Relay 3: Xi-nhan / Còi (Tìm xe)"]
    ESP -->|GPIO 33| BUZ["Còi Buzzer 5V"]
    ESP -->|GPIO 32| BTN["Nút nhấn dự phòng (GND)"]

    BAT -->|Cầu phân áp 47k/10k + Zener 3.3V| GPIO34["ESP32 GPIO 34 (ADC Vbat)"]
    ENG["Tín hiệu máy nổ / N+"] -->|Opto PC817| GPIO35["ESP32 GPIO 35 (Engine Sense)"]
```

---

## 3. Bảng chân GPIO ESP32

| Chân ESP32 | Chức năng | Ghi chú phần cứng |
|---|---|---|
| `GPIO 26` | **Relay 1 — Ổ khóa chính (IGN/ACC)** | Nối tiếp hoặc song song ổ khóa cơ (qua tiếp điểm NO/COM của Relay 30A) |
| `GPIO 27` | **Relay 2 — Nút đề (Starter)** | Nối song song hai dây của nút bấm đề trên tay lái (kích xung 750ms) |
| `GPIO 25` | **Relay 3 — Tìm xe (Xi-nhan / Còi)** | Nháy 3 lần khi bấm "Tìm xe" |
| `GPIO 33` | **Buzzer báo trạng thái** | Kêu bíp khi khóa/mở/nhập sai PIN |
| `GPIO 2` | **LED trạng thái** | LED tích hợp trên board ESP32 |
| `GPIO 32` | **Nút nhấn vật lý** | Nối giữa `GPIO 32` và `GND` (`INPUT_PULLUP`). Nhấn giữ 2.5s để khóa/tìm xe |
| `GPIO 35` | **Cảm biến máy đang nổ** | Input-only (`PC817` kéo xuống `GND` khi máy đang chạy -> cần điện trở kéo lên `10kΩ` lên `3.3V` vì GPIO 35 không có pull-up nội) |
| `GPIO 34` | **Đo điện áp ắc quy 12V** | Input-only ADC. Nối điểm giữa cầu phân áp `47kΩ` (từ +12V) và `10kΩ` (xuống GND), kèm Zener `3.3V` |

> [!IMPORTANT]
> Chân `GPIO 34` và `GPIO 35` trên ESP32 là chân **chỉ đọc (Input-only)** và **không có điện trở kéo lên/xuống nội bộ (`INPUT_PULLUP`/`INPUT_PULLDOWN` không hoạt động)**. Khi đấu cảm biến `GPIO 35` với Optocoupler `PC817`, bắt buộc phải gắn thêm **điện trở kéo lên `10kΩ` từ `GPIO 35` lên `3.3V`** (nếu không dùng cảm biến này, hãy nối tạm `GPIO 35` lên `3.3V` qua trở `10kΩ` để tránh nhiễu đọc sai là máy đang nổ).

---

## 4. Cấu hình cực tính Relay trong `include/config.h`

Mặc định phần lớn module Relay 5V có optocoupler là **Active-LOW** (tức mức `LOW` là đóng relay). Nếu module của bạn là Active-HIGH, hãy đổi dòng sau trong `include/config.h`:

```cpp
#define RELAY_ACTIVE_LOW 0
```
