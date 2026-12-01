🌐 **Ngôn ngữ:** [English](../en/05-architecture-and-adr.md) | **Tiếng Việt**

[← Trung tâm Tài liệu](../README.md)

# 05. Kiến trúc Hệ thống & Hồ sơ Quyết định (ADR)

Tài liệu mô tả kiến trúc phân tầng của Desk Buddy, luồng trao đổi bản tin hai chiều, vòng đời xử lý không chặn (non-blocking) trên firmware **ESP32-S3 DevKitC-1** và các Hồ sơ Quyết định Kiến trúc (ADR) cốt lõi.

---

## 1. Ngữ cảnh Hệ thống & Kiến trúc Container

Desk Buddy được thiết kế theo mô hình hướng sự kiện nhẹ (lightweight event-driven) tách biệt hoàn toàn giữa tầng thiết bị biên, tầng thu thập dữ liệu, tầng lưu trữ và tầng hiển thị:

```mermaid
flowchart TB
    subgraph Edge["Tầng Thiết bị Biên (ESP32-S3 DevKitC-1)"]
        SENS["Cảm biến: DHT11 (GPIO 21), MQ-135 AO/DO (GPIO 4/5), LDR (GPIO 1)"]
        ACT["Chấp hành: Active Buzzer (GPIO 12), Status LED (GPIO 13)"]
        FW["Firmware desk_buddy.cpp (Wi-Fi, NTP, PubSubClient)"]
        SENS --> FW
        FW --> ACT
    end

    subgraph Broker["Tầng Trung chuyển"]
        MOSQ["Mosquitto MQTT Broker (:1883)"]
    end

    subgraph Backend["Tầng Dịch vụ Python"]
        SUB["bridge/subscriber.py"]
        VAL["shared/telemetry.py (Kiểm chuẩn & Cảnh báo)"]
        STORE["shared/store.py (MongoStore / FileStore)"]
        API["backend/app.py (Flask REST API :5000)"]
        SUB --> VAL --> STORE
        STORE --> API
    end

    subgraph Frontend["Tầng Trình bày"]
        UI["Frontend_Dashboard (React 18 + MUI 5 + Nivo :3000)"]
    end

    FW -- "PUB deskbuddy/node1/telemetry (5s)" --> MOSQ
    MOSQ -- "SUB deskbuddy/node1/cmd" --> FW
    MOSQ -- "SUB telemetry" --> SUB
    API -- "PUB cmd" --> MOSQ
    UI -- "HTTP Polling (3000 ms) & POST /api/commands" --> API
```

---

## 2. Luồng Tuần tự Telemetry & Lệnh Điều khiển

```mermaid
sequenceDiagram
    participant ESP as ESP32-S3 (deskbuddy-node1)
    participant MQTT as Mosquitto (:1883)
    participant SUB as bridge/subscriber.py
    participant DB as Store (Mongo / JSONL)
    participant API as Flask API (:5000)
    participant UI as React Dashboard (:3000)

    loop Mỗi 5000 ms (PUBLISH_MS)
        ESP->>ESP: serviceDht() (2500 ms, 60s LKG / 0.0 fallback), MQ-135 (DO ưu tiên, AO mV), LDR
        ESP->>MQTT: PUB deskbuddy/node1/telemetry (QoS 0)
        MQTT->>SUB: Chuyển tiếp JSON telemetry
        SUB->>SUB: Kiểm chuẩn biên & gắn receivedAt (UTC)
        SUB->>DB: Ghi bản ghi (cắt gọn 2000 dòng nếu FileStore)
    end

    loop Mỗi 3000 ms (usePoll)
        UI->>API: GET /api/latest & GET /api/history?limit=40
        API->>DB: Truy vấn bản ghi & tính cảnh báo
        API-->>UI: JSON telemetry + alerts
    end

    Note over UI,ESP: Khi đồng hồ Pomodoro chạm 00:00 hoặc người dùng bấm thử còi
    UI->>API: POST /api/commands {"break": true}
    API->>MQTT: PUB deskbuddy/node1/cmd
    MQTT->>ESP: Giao bản tin lệnh
    ESP->>ESP: serviceActuators() phát 3 tiếng bíp non-blocking
```

---

## 3. Vòng đời Firmware Không chặn & Kho Lưu trữ

### Vòng lặp Thực thi Firmware (`firmware/desk_buddy/desk_buddy.cpp`)

- **Khởi tạo an toàn (`setup()`):** Khởi động `Serial.begin(115200)`, chờ `1s` ổn định USB CDC, cấu hình `analogReadResolution(12)` và suy hao `ADC_11db` cho `GPIO 4` và `GPIO 1`, chờ `2s` ổn định điện áp, chạy `primeDhtSensor()` (`DHT_BOOT_MAX_RETRIES = 3`, giãn cách `DHT_BOOT_RETRY_DELAY_MS = 1200` ms) trước khi bật Wi-Fi (`WIFI_STA`).
- **Thu thập DHT11 không chặn & Chịu lỗi (`serviceDht()` + `resolveDhtTelemetry()`):** Trong `loop()`, `serviceDht()` lấy mẫu mỗi `DHT_SAMPLE_MS = 2500` ms, kiểm chuẩn `!isnan` và dải vật lý (`0–50 °C`, `5–100 %RH`), lưu vào bộ nhớ đệm LKG tối đa `DHT_CACHE_MAX_AGE_MS = 60000` ms (`60 giây`), và dự phòng `0.0` (`DHT_FALLBACK_TEMP_C`, `DHT_FALLBACK_HUM_PCT`) khi cảm biến ngoại tuyến/quá hạn để dữ liệu `MQ-135` và `LDR` luôn được gửi đều mỗi `5000 ms`.
- **Tự phục hồi kết nối:** Tự động kết nối lại Wi-Fi nếu rớt mạng, đồng bộ NTP (`pool.ntp.org`, `time.nist.gov`) có dự phòng `millis()/1000` khi `time < 1700000000`, và tự động đăng ký lại `deskbuddy/node1/cmd` ngay sau khi kết nối lại MQTT với Client ID `deskbuddy-node1`.
- **Cơ cấu chấp hành không chặn (`serviceActuators()`):** Thay vì dùng `delay()` làm treo vòng lặp MQTT, firmware duy trì bộ máy trạng thái dựa trên `millis()` và **chỉ kích hoạt theo lệnh MQTT (`deskbuddy/node1/cmd`)** — các cảnh báo DHT11 (`hot`/`humid`) được đánh giá ở backend/dashboard, không tự bật còi cục bộ:
  - Lệnh `break`: Chạy tuần tự mảng `BREAK_STEPS = {120, 100, 120, 100, 200, 150}` ms (3 tiếng bíp ngắn ngắt quãng).
  - Lệnh `buzzer`: Kích `GPIO 12` trong thời lượng `ms` (mặc định `800`, kẹp `[100, 10000]`).
  - Lệnh `led`: Bật/tắt tức thời `GPIO 13` (`HIGH`/`LOW`).

### Vòng đời Kho Lưu trữ (`shared/store.py`)

- Sử dụng cùng một giao diện trừu tượng cho cả `MongoStore` và `FileStore`, cho phép `bridge/subscriber.py` và `backend/app.py` hoán đổi tầng lưu trữ hoàn toàn trong suốt thông qua biến môi trường `MONGO_URI`.

---

## 4. Hồ sơ Quyết định Kiến trúc (ADRs)

### 4.1 ADR-001: Chuẩn hóa Nền tảng ESP32-S3 DevKitC-1 & Bản đồ Chân ADC1

- **Trạng thái:** Đã phê duyệt (Accepted)
- **Bối cảnh:** Trong giai đoạn đầu của dự án, bản thử nghiệm từng chạy trên bo mạch Classic ESP32 với sơ đồ chân cũ. Khi nâng cấp hệ thống lên **ESP32-S3 DevKitC-1** (`board = esp32-s3-devkitc-1`), bố cục chân ADC, vùng bus SPI flash và vùng octal PSRAM thay đổi hoàn toàn, đòi hỏi một bản đồ chân mới an toàn và tránh tuyệt đối xung đột giữa ADC2 và Wi-Fi RF.
- **Quyết định:** Chuẩn hóa toàn bộ firmware và tài liệu hoạt động duy nhất trên **ESP32-S3 DevKitC-1** với 3 môi trường PlatformIO (`desk_buddy_s3`, `01_dht_s3`, `02_mq135_s3`), gán toàn bộ cảm biến tương tự vào bộ `ADC1` (`MQ-135 AO` -> `GPIO 4` / `ADC1_CH3`, `LDR` -> `GPIO 1` / `ADC1_CH0`), đặt `DHT11` tại `GPIO 21` (tránh SPI flash), `MQ-135 DO` tại `GPIO 5`, và cơ cấu chấp hành tại `GPIO 12` (Buzzer) và `GPIO 13` (LED).
- **Hệ quả:** Loại bỏ hoàn toàn hiện tượng lỗi đọc ADC khi bật Wi-Fi, tận dụng `analogReadMilliVolts()` hiệu chuẩn eFuse trên ESP32-S3 và giữ cấu hình PlatformIO thống nhất.

### 4.2 ADR-002: Kiến trúc Lưu trữ Kép (MongoStore & FileStore JSONL)

- **Trạng thái:** Đã phê duyệt (Accepted)
- **Bối cảnh:** Hệ thống cần hỗ trợ triển khai linh hoạt từ môi trường lớp học/máy cá nhân (không có sẵn MongoDB) đến môi trường lưu trữ tập trung dài hạn (MongoDB cục bộ hoặc Atlas).
- **Quyết định:** Xây dựng lớp trừu tượng `shared/store.py` tự động chuyển giữa `MongoStore` (`serverSelectionTimeoutMS=4000`, đánh chỉ mục `ts`) khi có `MONGO_URI` và `FileStore` (`data/telemetry.jsonl`, tự cắt gọn `2000` bản ghi) khi không cấu hình `MONGO_URI`.
- **Hệ quả:** Khởi chạy dưới 5 phút mà không phụ thuộc dịch vụ CSDL bên ngoài, đồng thời đảm bảo kịch bản dự phòng tức thời trong buổi demo nếu mất kết nối MongoDB.

### 4.3 ADR-003: Hợp đồng MQTT Tách biệt & Bộ Máy Trạng thái Chấp hành Không chặn

- **Trạng thái:** Đã phê duyệt (Accepted)
- **Bối cảnh:** Nếu sử dụng lời gọi HTTP trực tiếp từ ESP32-S3 hoặc dùng `delay()` khi phát chuỗi 3 tiếng bíp Pomodoro, thiết bị sẽ bị nghẽn vòng lặp `PubSubClient::loop()` và bỏ lỡ gói tin điều khiển chiều xuống.
- **Quyết định:** Tách biệt kênh dữ liệu chiều lên (`deskbuddy/node1/telemetry`) và kênh lệnh chiều xuống (`deskbuddy/node1/cmd`), kết hợp hàm `serviceActuators()` không chặn chạy theo `millis()` trong `loop()` — giữ Buzzer (`GPIO 12`) và LED (`GPIO 13`) hoàn toàn điều khiển qua MQTT thay vì tự kích theo ngưỡng nhiệt/ẩm tại biên.
- **Hệ quả:** Độ trễ thực thi lệnh xuống thấp (< 200 ms trên mạng LAN), không mất nhịp gửi telemetry mỗi `5000 ms`, tách biệt rõ ràng đánh giá cảnh báo (`hot`/`humid`) ở backend khỏi phần cứng chấp hành, và dễ dàng thay thế thiết bị thật bằng `bridge/simulate.py` khi kiểm thử tự động.

---

## 5. Thuộc tính Chất lượng & Khả năng Mở rộng

- **Độ tin cậy (Reliability):** Chuỗi thu thập DHT11 chịu lỗi (`primeDhtSensor()` 3 lần thử, `serviceDht()` `2500 ms`, kiểm chuẩn `0–50 °C` / `5–100 %RH`, bộ đệm LKG `60s` và dự phòng `0.0` giúp không gián đoạn dữ liệu `MQ-135`/`LDR`); kiểm chuẩn chặt giá trị biên trong `shared/telemetry.py`; tự kết nối lại Wi-Fi và MQTT; dự phòng dấu thời gian `millis()/1000` khi mất NTP.
- **Khả năng kiểm thử (Testability):** Toàn bộ hợp đồng dữ liệu, logic cảnh báo, mô phỏng và vòng lặp API được phủ bởi 6 bộ kiểm thử tự động trong `shared/test_flow.py`.
- **Khả năng mở rộng đa nút (Multi-Node Readiness):** Cấu trúc topic `deskbuddy/<nodeId>/telemetry` và trường `nodeId` trong payload cho phép mở rộng lên nhiều bàn làm việc (`node2`, `node3`,...) bằng cách đăng ký wildcard `deskbuddy/+/telemetry` ở `subscriber.py` và thêm bộ lọc `nodeId` ở REST API.
