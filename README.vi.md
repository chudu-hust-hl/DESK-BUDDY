🌐 **Ngôn ngữ:** [English](./README.md) | **Tiếng Việt**

# Desk Buddy

**Desk Buddy** là hệ thống giám sát môi trường bàn làm việc và nhắc nghỉ giải lao thông minh theo thời gian thực dựa trên nền tảng IoT **ESP32-S3 DevKitC-1**, truyền dữ liệu hai chiều qua **MQTT**, lưu trữ kép (**MongoDB** / **JSONL cục bộ**), cung cấp **Flask REST API** và bảng điều khiển **React Dashboard** tích hợp đồng hồ Pomodoro.

---

## 1. Tổng quan

Desk Buddy giải quyết bài toán theo dõi chất lượng không gian học tập và làm việc (nhiệt độ, độ ẩm, chất lượng không khí tương đối, cường độ ánh sáng) kết hợp cơ chế nhắc nghỉ chủ động bằng còi báo (buzzer) và đèn trạng thái (LED) trên bàn làm việc.

- **Thu thập dữ liệu biên thời gian thực:** Bo mạch **ESP32-S3 DevKitC-1** đọc 3 cảm biến (`DHT11` với lấy mẫu nền `2500 ms`, bộ đệm LKG `60s` và dự phòng `0.0`, `MQ-135` kép AO/DO, `LDR`) và gửi bản tin JSON lên topic `deskbuddy/node1/telemetry` mỗi `5000 ms` (`5 giây`).
- **Điều khiển hai chiều không chặn (Non-blocking):** Giao diện web hoặc REST API gửi lệnh `buzzer`, `led`, `break` qua topic `deskbuddy/node1/cmd` mà không làm treo vòng lặp đọc cảm biến. Còi báo (`GPIO 12`) và LED (`GPIO 13`) chỉ kích hoạt theo lệnh MQTT; các cảnh báo nhiệt/ẩm (`hot`/`humid`) được đánh giá tại backend và dashboard.
- **Lưu trữ linh hoạt không phụ thuộc hạ tầng:** Tự động sử dụng `MongoStore` khi cấu hình `MONGO_URI`, hoặc dự phòng bằng `FileStore` (`data/telemetry.jsonl`, tự động giữ tối đa `2000` bản ghi mới nhất) khi vận hành cục bộ.
- **Chế độ mô phỏng tích hợp:** Trình mô phỏng `bridge/simulate.py` cho phép kiểm thử toàn bộ luồng dữ liệu, ngưỡng cảnh báo và giao diện web mà không cần cắm phần cứng thật.

---

## 2. Kiến trúc hệ thống

```mermaid
flowchart LR
    ESP["ESP32-S3 DevKitC-1 (DHT11, MQ-135 AO/DO, LDR, Buzzer, LED)"]
    SIM["bridge/simulate.py (Bộ mô phỏng)"]
    MQTT["MQTT Broker (Mosquitto :1883)"]
    SUB["bridge/subscriber.py (Kiểm chuẩn & Ghi dữ liệu)"]
    STORE["Lưu trữ (MongoDB / data/telemetry.jsonl)"]
    API["Flask REST API (backend/app.py :5000)"]
    UI["React Dashboard (Frontend_Dashboard :3000)"]

    ESP -- "PUB deskbuddy/node1/telemetry (5s)" --> MQTT
    SIM -. "PUB mô phỏng (tùy chọn)" .-> MQTT
    MQTT -- "SUB telemetry" --> SUB
    SUB -- "Chuẩn hóa & Lưu" --> STORE
    STORE -- "Truy vấn latest/history/alerts" --> API
    API -- "HTTP Polling (3000 ms)" --> UI
    UI -- "POST /api/commands" --> API
    API -- "PUB deskbuddy/node1/cmd" --> MQTT
    MQTT -- "SUB cmd" --> ESP
```

---

## 3. Tóm tắt phần cứng (ESP32-S3 DevKitC-1)

Tài liệu và mã nguồn firmware hiện tại chuẩn hóa duy nhất trên **ESP32-S3 DevKitC-1** (`board = esp32-s3-devkitc-1`) với 3 môi trường PlatformIO: `desk_buddy_s3` (mặc định), `01_dht_s3` (kiểm thử DHT11) và `02_mq135_s3` (kiểm thử MQ-135).

| Linh kiện | Macro (`config.h`) | Chân ESP32-S3 | Giao tiếp / Kênh | Ghi chú kỹ thuật |
| :--- | :--- | :--- | :--- | :--- |
| **DHT11** (Nhiệt độ & Độ ẩm) | `DHTPIN` | `GPIO 21` | Digital (1-Wire) | Nguồn `3V3`, kéo lên `10kΩ`; `primeDhtSensor()` (3 lần), `serviceDht()` (`2500 ms`), LKG `60s`, fallback `0.0` |
| **MQ-135 AO** (Khí/Chất lượng không khí) | `MQ135_AO_PIN` | `GPIO 4` | `ADC1_CH3` (12-bit) | Không xung đột Wi-Fi RF; đọc mV hiệu chuẩn sau `MQ135_WARMUP_MS = 30000` ms |
| **MQ-135 DO** (Ngưỡng cứng LM393) | `MQ135_DO_PIN` | `GPIO 5` | Digital Input | Tích cực mức thấp (`LOW`); ghi đè tức thời `airRaw = 4095` |
| **LDR** (Quang trở ánh sáng) | `LDR_PIN` | `GPIO 1` | `ADC1_CH0` (12-bit) | Cầu phân áp `3V3 -> LDR -> GPIO 1 -> 10kΩ -> GND`; tránh octal PSRAM |
| **Active Buzzer** (Còi báo) | `BUZZER_PIN` | `GPIO 12` | Digital Output | Tích cực mức cao (`HIGH`); chỉ điều khiển qua MQTT (`buzzer`, `break`) |
| **Status LED** (Đèn trạng thái) | `LED_PIN` | `GPIO 13` | Digital Output | Tích cực mức cao (`HIGH`) qua điện trở `220Ω`; chỉ điều khiển qua MQTT (`led`) |

Xem sơ đồ đấu dây chi tiết, quy trình hiệu chuẩn và PlatformIO tại [02-hardware-and-platformio.md](./docs/vi/02-hardware-and-platformio.md).

---

## 4. Khởi chạy nhanh (< 5 phút)

Chạy toàn bộ hệ thống cục bộ bằng bộ mô phỏng (không cần phần cứng ESP32-S3):

### Bước 1: Sao chép Kho mã nguồn & Cài đặt Thư viện Python

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

### Bước 2: Khởi động MQTT Broker (Mosquitto)

```bash
# macOS (Homebrew)
brew services start mosquitto

# Hoặc chạy trực tiếp trong terminal
mosquitto -p 1883
```

### Bước 3: Khởi chạy Cầu nối Thu thập, REST API & Bộ mô phỏng (3 Terminal)

```bash
# Terminal 1: Bộ thu MQTT & lưu trữ dữ liệu
source .venv/bin/activate && python3 bridge/subscriber.py

# Terminal 2: Flask REST API (cổng 5000)
source .venv/bin/activate && python3 backend/app.py

# Terminal 3: Bộ mô phỏng cảm biến (mỗi 5 giây)
source .venv/bin/activate && python3 bridge/simulate.py
```

### Bước 4: Khởi chạy React Dashboard (`:3000`)

```bash
# Terminal 4: React Dashboard (cổng 3000)
cd Frontend_Dashboard && npm install && npm start
```

Truy cập giao diện tại `http://localhost:3000` và kiểm tra sức khỏe API tại `http://127.0.0.1:5000/api/health`.

---

## 5. Cấu hình & Biến môi trường

| Biến môi trường | Mặc định | Thành phần sử dụng | Mô tả |
| :--- | :--- | :--- | :--- |
| `MQTT_HOST` | `127.0.0.1` | `bridge/*`, `backend/app.py` | Địa chỉ IP/hostname của MQTT Broker |
| `MQTT_PORT` | `1883` | `bridge/*`, `backend/app.py` | Cổng TCP của MQTT Broker |
| `MONGO_URI` | *(trống)* | `shared/store.py` | Chuỗi kết nối MongoDB; để trống sẽ tự chuyển sang `FileStore` |
| `MONGO_DB` | `sensor` | `shared/store.py` | Tên cơ sở dữ liệu MongoDB khi dùng `MongoStore` |
| `MONGO_COLLECTION` | `telemetry` | `shared/store.py` | Tên collection MongoDB lưu bản ghi telemetry |
| `DATA_FILE` | `data/telemetry.jsonl` | `shared/store.py` | Đường dẫn tệp JSONL cục bộ khi không đặt `MONGO_URI` |
| `REACT_APP_API_URL` | `http://127.0.0.1:5000` | `Frontend_Dashboard/` | Địa chỉ gốc của Flask REST API cho React Dashboard |

---

## 6. Bản đồ tài liệu

Truy cập [Trung tâm Tài liệu (docs/README.md)](./docs/README.md) hoặc mở trực tiếp từng tài liệu tiếng Việt:

| # | Tài liệu tiếng Việt | Bản tiếng Anh tương đương | Nội dung chính |
| :---: | :--- | :--- | :--- |
| 01 | [Khởi chạy & Cài đặt](./docs/vi/01-getting-started.md) | [01-getting-started.md](./docs/en/01-getting-started.md) | Yêu cầu hệ thống, cài đặt Python/Node, chạy mô phỏng & phần cứng |
| 02 | [Phần cứng & PlatformIO](./docs/vi/02-hardware-and-platformio.md) | [02-hardware-and-platformio.md](./docs/en/02-hardware-and-platformio.md) | BOM, sơ đồ chân ESP32-S3, nạp firmware, bench-test DHT11 & MQ-135 |
| 03 | [Kịch bản Demo & Vận hành](./docs/vi/03-demo-and-operations-runbook.md) | [03-demo-and-operations-runbook.md](./docs/en/03-demo-and-operations-runbook.md) | Checklist trước demo, kịch bản 5 phút, xử lý sự cố & bảo mật |
| 04 | [Tham chiếu API & MQTT](./docs/vi/04-api-and-mqtt-reference.md) | [04-api-and-mqtt-reference.md](./docs/en/04-api-and-mqtt-reference.md) | Hợp đồng MQTT, chuẩn hóa dữ liệu, 5 endpoint REST & CLI |
| 05 | [Kiến trúc & Quyết định (ADR)](./docs/vi/05-architecture-and-adr.md) | [05-architecture-and-adr.md](./docs/en/05-architecture-and-adr.md) | Sơ đồ ngữ cảnh, luồng tuần tự, ADR-001/002/003 |
| 06 | [Báo cáo Kỹ thuật Dự án](./docs/vi/06-project-report.md) | [06-project-report.md](./docs/en/06-project-report.md) | Báo cáo chi tiết 4 phân hệ & nhật ký đo kiểm phần cứng |
| 07 | [Hướng dẫn Thuyết trình](./docs/vi/07-presentation-guide.md) | [07-presentation-guide.md](./docs/en/07-presentation-guide.md) | Cấu trúc 8 phút, ghi chú từng slide & ma trận hỏi đáp Q&A |

---

## 7. Kiểm thử & Xác minh

Hệ thống đi kèm bộ kiểm thử tự động `shared/test_flow.py` gồm **6 bộ kiểm thử pytest** xác minh hợp đồng MQTT, kiểm chuẩn giá trị biên, logic ngưỡng cảnh báo, bản tin mô phỏng, luồng `FileStore` + Flask API + subscriber và hàm `clamp_limit`.

```bash
source .venv/bin/activate
pytest shared/test_flow.py -v
```

Kiểm tra nhanh phản hồi REST API và gửi lệnh còi báo:

```bash
curl -s http://127.0.0.1:5000/api/health
curl -s http://127.0.0.1:5000/api/latest
curl -s -X POST http://127.0.0.1:5000/api/commands \
  -H "Content-Type: application/json" \
  -d '{"buzzer": true, "ms": 800}'
```
