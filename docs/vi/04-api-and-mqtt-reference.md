🌐 **Ngôn ngữ:** [English](../en/04-api-and-mqtt-reference.md) | **Tiếng Việt**

[← Trung tâm Tài liệu](../README.md)

# 04. Tham chiếu API & MQTT

Tài liệu đặc tả đầy đủ hợp đồng bản tin MQTT hai chiều, quy tắc kiểm chuẩn dữ liệu (`shared/telemetry.py`), ngưỡng cảnh báo, 5 endpoint của Flask REST API (`backend/app.py`), tham số CLI của bộ mô phỏng và danh mục biến môi trường.

---

## 1. Hợp đồng Bản tin MQTT

Hệ thống sử dụng hai topic cố định cho nút mặc định `node1` (MQTT Client ID thiết bị: `deskbuddy-node1`):

| Hướng | Topic | QoS | Retained | Tần suất / Kích hoạt | Bên phát (Publisher) | Bên nhận (Subscriber) |
| :--- | :--- | :---: | :---: | :--- | :--- | :--- |
| **Chiều lên (Uplink)** | `deskbuddy/node1/telemetry` | `0` | `false` | Mỗi `5000 ms` (`5 giây`) | ESP32-S3 / `bridge/simulate.py` | `bridge/subscriber.py` |
| **Chiều xuống (Downlink)** | `deskbuddy/node1/cmd` | `0` | `false` | Theo sự kiện (on-demand) | `backend/app.py` | ESP32-S3 (`desk_buddy.cpp`) |

### Lược đồ Payload Telemetry (`deskbuddy/node1/telemetry`)

```json
{
  "nodeId": "node1",
  "ts": 1735689600,
  "tempC": 27.4,
  "humidity": 62.5,
  "airRaw": 842,
  "lightRaw": 1650
}
```

| Trường | Kiểu | Phạm vi hợp lệ | Mô tả |
| :--- | :--- | :--- | :--- |
| `nodeId` | `string` | Không rỗng | Định danh nút cảm biến (mặc định `"node1"`) |
| `ts` | `int` | Unix UTC hoặc uptime | Dấu thời gian Unix giây (NTP) hoặc `millis()/1000` nếu chưa đồng bộ NTP (`< 1700000000`) |
| `tempC` | `float` | `[-40, 80]` | Nhiệt độ môi trường (°C, làm tròn 1 chữ số thập phân; từ `DHT11` trên `GPIO 21`, dùng `60s` LKG cache hoặc `0.0` fallback khi quá hạn để không rơi `airRaw`/`lightRaw`) |
| `humidity` | `float` | `[0, 100]` | Độ ẩm tương đối (% RH, làm tròn 1 chữ số thập phân; từ `DHT11` trên `GPIO 21`, dùng `60s` LKG cache hoặc `0.0` fallback khi quá hạn) |
| `airRaw` | `int` | `[0, 4095]` | Giá trị ADC 12-bit tương đối chưa hiệu chuẩn ppm (**càng cao = không khí càng kém**) |
| `lightRaw` | `int` | `[0, 4095]` | Giá trị ADC 12-bit từ cầu phân áp LDR (**càng cao = ánh sáng càng mạnh**) |

### Lược đồ Payload Lệnh (`deskbuddy/node1/cmd`)

```json
{"buzzer": true, "ms": 800}
{"led": true}
{"break": true}
```

---

## 2. Kiểm chuẩn Dữ liệu & Lưu trữ Bền vững

Mọi bản tin nhận được trên `deskbuddy/node1/telemetry` đều đi qua bộ kiểm chuẩn `shared/telemetry.py` trước khi lưu xuống `shared/store.py`:

### Quy tắc Kiểm chuẩn (`shared/telemetry.py`)

- Từ chối JSON sai cú pháp, thiếu bất kỳ trường bắt buộc nào (`nodeId`, `ts`, `tempC`, `humidity`, `airRaw`, `lightRaw`), hoặc sai kiểu dữ liệu.
- Từ chối `nodeId` rỗng hoặc chỉ chứa khoảng trắng.
- Từ chối giá trị vượt biên vật lý: `tempC` ngoài `[-40, 80]`, `humidity` ngoài `[0, 100]`, `airRaw` hoặc `lightRaw` ngoài `[0, 4095]`.
- Tự động chuẩn hóa và chèn trường `receivedAt` theo định dạng ISO-8601 UTC (ví dụ `"2026-01-01T00:00:00Z"`).

### Cơ chế Lưu trữ Kép (`shared/store.py`)

- Khi biến `MONGO_URI` được thiết lập: khởi tạo `MongoStore` (`MONGO_DB="sensor"`, `MONGO_COLLECTION="telemetry"`, `serverSelectionTimeoutMS=4000`, tạo chỉ mục index trên trường `ts`).
- Khi biến `MONGO_URI` để trống: tự động sử dụng `FileStore` ghi vào `DATA_FILE` (mặc định `data/telemetry.jsonl`) và tự cắt gọn giữ lại tối đa `2000` bản ghi mới nhất.

---

## 3. Ngưỡng Cảnh báo & Lược đồ Sự kiện

Các cảnh báo được đánh giá động dựa trên bộ ngưỡng chuẩn dùng chung giữa backend và frontend:

| Mã cảnh báo | Điều kiện kích hoạt | Ý nghĩa vận hành |
| :--- | :--- | :--- |
| `hot` | `tempC >= 32` | Nhiệt độ bàn làm việc quá cao |
| `humid` | `humidity >= 80` | Độ ẩm không khí cao, dễ gây khó chịu |
| `air` | `airRaw >= 1800` | Chất lượng không khí suy giảm hoặc kích hoạt ngưỡng `DO` (`4095`) |
| `dark` | `lightRaw <= 400` | Môi trường thiếu sáng, cần bật thêm đèn bàn |

---

## 4. Tham chiếu Flask REST API

Dịch vụ `backend/app.py` lắng nghe mặc định tại `http://127.0.0.1:5000` và bật CORS cho React Dashboard (`http://localhost:3000`).

### 4.1 GET /api/health

Kiểm tra trạng thái hoạt động của dịch vụ API và cấu hình topic MQTT.

- **Mã phản hồi:** `200 OK`
- **Ví dụ phản hồi:**

```json
{
  "ok": true,
  "nodeId": "node1",
  "topics": {
    "telemetry": "deskbuddy/node1/telemetry",
    "cmd": "deskbuddy/node1/cmd"
  }
}
```

### 4.2 GET /api/latest

Trả về bản ghi telemetry mới nhất cùng danh sách các cảnh báo đang kích hoạt trên bản ghi đó.

- **Mã phản hồi:** `200 OK` (`data` là `null` nếu kho lưu trữ chưa có dữ liệu)
- **Ví dụ phản hồi:**

```json
{
  "data": {
    "nodeId": "node1",
    "ts": 1735689600,
    "tempC": 33.2,
    "humidity": 65.0,
    "airRaw": 1200,
    "lightRaw": 1400,
    "receivedAt": "2026-01-01T00:00:00Z"
  },
  "alerts": [
    {"type": "hot", "message": "High temperature", "value": 33.2}
  ]
}
```

### 4.3 GET /api/history

Trả về danh sách lịch sử các bản ghi telemetry sắp xếp theo thứ tự thời gian tăng dần (chronological).

- **Tham số truy vấn:** `limit` (tùy chọn, mặc định `50`, được hàm `clamp_limit` kẹp chặt trong khoảng `[1, 500]`).
- **Mã phản hồi:** `200 OK`
- **Ví dụ truy vấn:** `GET /api/history?limit=40`
- **Ví dụ phản hồi:**

```json
{
  "data": [
    {"nodeId": "node1", "ts": 1735689595, "tempC": 27.1, "humidity": 60.2, "airRaw": 810, "lightRaw": 1620, "receivedAt": "2026-01-01T00:00:00Z"}
  ]
}
```

### 4.4 GET /api/alerts

Trả về cảnh báo đang hoạt động, lịch sử cảnh báo gần đây (tối đa `30` sự kiện trích xuất từ `100` bản ghi gần nhất, sắp xếp mới nhất trước) và bảng ngưỡng cấu hình.

- **Mã phản hồi:** `200 OK`
- **Ví dụ phản hồi:**

```json
{
  "active": [],
  "recent": [
    {"type": "air", "value": 2200, "ts": 1735689500, "receivedAt": "2026-01-01T00:00:00Z"}
  ],
  "thresholds": {
    "tempC": 32,
    "humidity": 80,
    "airRaw": 1800,
    "lightRaw": 400
  }
}
```

### 4.5 POST /api/commands

Phát lệnh điều khiển thiết bị chấp hành xuống topic `deskbuddy/node1/cmd`.

- **Thân yêu cầu (JSON):** Chấp nhận ít nhất một trong các khóa hợp lệ:
  - `buzzer` (`boolean`): Chỉ điều khiển qua lệnh MQTT — kích xung còi báo trên `GPIO 12`, kèm `ms` tùy chọn (mặc định `800`, kẹp trong `[100, 10000]`).
  - `led` (`boolean`): Chỉ điều khiển qua lệnh MQTT — bật (`HIGH`) hoặc tắt (`LOW`) đèn LED trên `GPIO 13`.
  - `break` (`boolean`): Khi `true`, kích hoạt chuỗi 3 tiếng bíp nhắc nghỉ giải lao (`{120, 100, 120, 100, 200, 150}` ms).
- **Mã phản hồi:**
  - `200 OK`: `{"ok": true, "topic": "deskbuddy/node1/cmd", "command": {"buzzer": true, "ms": 800}}`
  - `400 Bad Request`: Payload rỗng, không phải JSON hoặc không chứa khóa lệnh hợp lệ.
  - `503 Service Unavailable`: Không thể kết nối tới MQTT Broker để phát lệnh.

---

## 5. Tham chiếu CLI Bộ mô phỏng (Simulator)

Công cụ `bridge/simulate.py` hỗ trợ kiểm thử nhanh mọi kịch bản cảm biến mà không cần bo mạch vật lý:

| Cờ dòng lệnh | Hành vi / Giá trị tạo ra | Mục đích sử dụng |
| :--- | :--- | :--- |
| *(không cờ)* | Gửi bản tin bình thường theo chu kỳ mỗi `5 giây` | Kiểm thử luồng telemetry liên tục & biểu đồ Nivo |
| `--once` | Gửi đúng `1` bản tin rồi thoát | Kiểm thử nhanh bằng script hoặc xác minh từng bước |
| `--alert` | Đặt `tempC=34.0`, `airRaw=2200`, `lightRaw=200` | Kích hoạt đồng thời cảnh báo `hot`, `air`, `dark` |
| `--gas-alert` / `--digital-air` | Đặt `airRaw=4095` | Mô phỏng kích hoạt ngưỡng cứng `MQ-135 DO` (`GPIO 5` LOW) |
| `--digital-clean` | Đặt `airRaw=0` | Mô phỏng trạng thái không khí sạch tuyệt đối |

> Nếu không thể kết nối tới MQTT Broker, `bridge/simulate.py` tự động chuyển sang chế độ ngoại tuyến và in payload JSON ra `stdout`.

---

## 6. Tham chiếu Biến môi trường

| Biến môi trường | Giá trị mặc định | Phạm vi áp dụng | Ghi chú |
| :--- | :--- | :--- | :--- |
| `MQTT_HOST` | `127.0.0.1` | `bridge/*`, `backend/app.py` | Hostname/IP máy chủ Mosquitto |
| `MQTT_PORT` | `1883` | `bridge/*`, `backend/app.py` | Cổng TCP của Mosquitto |
| `MONGO_URI` | *(trống)* | `shared/store.py` | Nếu đặt giá trị -> dùng `MongoStore`; nếu trống -> dùng `FileStore` |
| `MONGO_DB` | `sensor` | `shared/store.py` | Tên cơ sở dữ liệu MongoDB |
| `MONGO_COLLECTION` | `telemetry` | `shared/store.py` | Tên collection lưu bản ghi cảm biến |
| `DATA_FILE` | `data/telemetry.jsonl` | `shared/store.py` | Tệp JSONL lưu cục bộ (tối đa `2000` dòng) |
| `REACT_APP_API_URL` | `http://127.0.0.1:5000` | `Frontend_Dashboard/` | URL gốc gọi REST API từ trình duyệt |
