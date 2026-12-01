🌐 **Ngôn ngữ:** [English](../en/01-getting-started.md) | **Tiếng Việt**

[← Trung tâm Tài liệu](../README.md)

# 01. Khởi chạy & Cài đặt Hệ thống

Tài liệu này hướng dẫn từng bước thiết lập môi trường phát triển, chạy thử hệ thống bằng bộ mô phỏng tích hợp và kết nối bo mạch phần cứng **ESP32-S3 DevKitC-1** thực tế.

---

## 1. Yêu cầu tiên quyết

Đảm bảo máy tính đã cài đặt đầy đủ các công cụ sau:

| Thành phần | Phiên bản khuyến nghị | Mục đích |
| :--- | :--- | :--- |
| **Python** | `3.10+` | Chạy `bridge/subscriber.py`, `bridge/simulate.py`, `backend/app.py`, `pytest` |
| **Node.js & npm** | Node `18+` / npm `9+` | Khởi chạy giao diện `Frontend_Dashboard/` (React `^18.2.0`) |
| **MQTT Broker** | Eclipse Mosquitto `2.x` | Trung chuyển bản tin `deskbuddy/node1/telemetry` và `deskbuddy/node1/cmd` |
| **PlatformIO** | CLI hoặc VS Code Extension | Biên dịch & nạp firmware cho **ESP32-S3 DevKitC-1** (`desk_buddy_s3`) |
| **MongoDB** *(tùy chọn)* | `6.0+` hoặc MongoDB Atlas | Lưu trữ dài hạn; bỏ qua nếu dùng chế độ `FileStore` mặc định |

---

## 2. Thiết lập Kho mã nguồn & Môi trường Python

**Bước 1 — Sao chép kho mã nguồn và tạo môi trường ảo Python:**

```bash
git clone <repository-url> DESK-BUDDY
cd DESK-BUDDY
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

**Bước 2 — Cài đặt thư viện giao diện React Dashboard:**

```bash
cd Frontend_Dashboard
npm install
cd ..
```

**Bước 3 — Khởi động MQTT Broker (Mosquitto) trên cổng `1883`:**

```bash
# macOS (Homebrew)
brew install mosquitto
brew services start mosquitto

# Ubuntu / Debian
sudo apt-get install -y mosquitto mosquitto-clients
sudo systemctl enable --now mosquitto
```

**Bước 4 — Cấu hình biến môi trường (tùy chọn):**

Mặc định hệ thống chạy ngay với `MQTT_HOST=127.0.0.1`, `MQTT_PORT=1883`, và lưu trữ bằng `FileStore` tại `data/telemetry.jsonl`. Nếu muốn dùng MongoDB, thiết lập biến `MONGO_URI` trước khi chạy `subscriber.py` và `backend/app.py`:

```bash
export MONGO_URI="mongodb://127.0.0.1:27017"
export MONGO_DB="sensor"
export MONGO_COLLECTION="telemetry"
```

---

## 3. Chạy thử với Bộ mô phỏng Tích hợp (Không cần Phần cứng)

Bạn có thể kiểm chứng toàn bộ luồng dữ liệu từ MQTT đến giao diện web mà không cần kết nối bo mạch ESP32-S3.

### Terminal 1 — Khởi chạy MQTT Broker (`:1883`)

```bash
mosquitto -p 1883
```

### Terminal 2 — Khởi chạy Cầu nối Thu thập MQTT

```bash
source .venv/bin/activate
python3 bridge/subscriber.py
```

### Terminal 3 — Khởi chạy Flask REST API (`:5000`)

```bash
source .venv/bin/activate
python3 backend/app.py
```

### Terminal 4 — Khởi chạy Bộ mô phỏng Telemetry & React Dashboard (`:3000`)

```bash
# Gửi dữ liệu mô phỏng liên tục mỗi 5 giây (hoặc --once --alert để thử cảnh báo tức thời)
source .venv/bin/activate
python3 bridge/simulate.py

# Mở thêm một tab cho React Dashboard (cổng 3000)
cd Frontend_Dashboard && npm start
```

> **Chế độ dự phòng ngoại tuyến:** Nếu MQTT Broker chưa bật, `bridge/simulate.py` tự động in bản tin JSON ra `stdout` thay vì dừng đột ngột, giúp bạn kiểm tra định dạng payload ngay cả khi không có broker.

---

## 4. Kết nối Phần cứng ESP32-S3 Thực tế

Sau khi xác nhận phần mềm hoạt động ổn định, thực hiện 4 bước sau để kết nối bo mạch **ESP32-S3 DevKitC-1**:

1. **Đấu dây cảm biến và cơ cấu chấp hành** theo đúng sơ đồ chân ESP32-S3 (`DHT11 -> GPIO 21`, `MQ-135 AO -> GPIO 4`, `MQ-135 DO -> GPIO 5`, `LDR -> GPIO 1`, `Buzzer -> GPIO 12`, `LED -> GPIO 13`). Chi tiết xem tại [02-hardware-and-platformio.md](./02-hardware-and-platformio.md).
2. **Cấu hình thông tin Wi-Fi và IP Broker** trong `firmware/desk_buddy/config.h` (điền `WIFI_SSID`, `WIFI_PASS`, `MQTT_HOST` là địa chỉ LAN của máy chạy Mosquitto — không dùng `127.0.0.1` trên ESP32-S3).
3. **Biên dịch và nạp firmware bằng PlatformIO:**

```bash
pio run -e desk_buddy_s3 -t upload
pio device monitor -e desk_buddy_s3 -b 115200
```

4. **Quan sát Serial Monitor (`115200 baud`):**
   - ESP32-S3 chờ `1s` khởi tạo USB CDC và `2s` ổn định điện áp, sau đó chạy `primeDhtSensor()` (tối đa `3` lần thử, giãn cách `1200 ms` trên `GPIO 21`), thiết lập độ phân giải `12-bit` (`ADC_11db` trên `GPIO 4` và `GPIO 1`), kết nối Wi-Fi và đồng bộ thời gian NTP (`pool.ntp.org`, `time.nist.gov`).
   - Kết nối MQTT với Client ID `deskbuddy-node1` và tự động đăng ký nhận lệnh trên `deskbuddy/node1/cmd` (Buzzer `GPIO 12` và LED `GPIO 13` chỉ điều khiển qua lệnh MQTT).
   - Trong `30 giây` đầu (`MQ135_WARMUP_MS = 30000`), Serial ghi nhận tiến trình làm nóng đầu dò MQ-135 trước khi giá trị `airRaw` ổn định, trong khi gửi telemetry mỗi `5000 ms` (`serviceDht()` lấy mẫu mỗi `2500 ms`, `60s` LKG cache và `0.0` fallback khi lỗi).

---

## 5. Xác minh Toàn tuyến (End-to-End Pipeline)

Thực hiện bộ lệnh kiểm tra sau để chắc chắn toàn bộ 4 tầng (Thiết bị/Mô phỏng → MQTT → Lưu trữ/API → Giao diện) thông suốt:

**1. Chạy bộ kiểm thử tự động (6 bộ kiểm thử pytest):**

```bash
source .venv/bin/activate
pytest shared/test_flow.py -v
```

**2. Kiểm tra các endpoint REST API chính:**

```bash
# Kiểm tra trạng thái API & tên topic
curl -s http://127.0.0.1:5000/api/health

# Kiểm tra bản ghi mới nhất & cảnh báo đang hoạt động
curl -s http://127.0.0.1:5000/api/latest

# Kiểm tra lịch sử 10 bản ghi gần nhất
curl -s "http://127.0.0.1:5000/api/history?limit=10"

# Kiểm tra danh sách cảnh báo & ngưỡng
curl -s http://127.0.0.1:5000/api/alerts
```

**3. Kiểm tra luồng lệnh chiều xuống (Downlink Command):**

```bash
# Kích hoạt còi báo trong 800 ms
curl -s -X POST http://127.0.0.1:5000/api/commands \
  -H "Content-Type: application/json" \
  -d '{"buzzer": true, "ms": 800}'

# Kích hoạt chuỗi 3 tiếng bíp nhắc nghỉ giải lao (break)
curl -s -X POST http://127.0.0.1:5000/api/commands \
  -H "Content-Type: application/json" \
  -d '{"break": true}'
```

**4. Xác nhận trên trình duyệt (`http://localhost:3000`):**
- Trang `/` hiển thị 4 thẻ KPI (Nhiệt độ, Độ ẩm, Không khí, Ánh sáng) và 4 biểu đồ Nivo cập nhật định kỳ mỗi `3000 ms`.
- Trang `/alerts` hiển thị bảng ngưỡng cảnh báo và lịch sử cảnh báo gần đây.
- Trang `/break` cho phép chạy bộ đếm Pomodoro (`25 phút` tập trung / `5 phút` nghỉ) và bấm nút thử còi báo thủ công.
