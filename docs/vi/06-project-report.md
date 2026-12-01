🌐 **Ngôn ngữ:** [English](../en/06-project-report.md) | **Tiếng Việt**

[← Trung tâm Tài liệu](../README.md)

# 06. Báo cáo Kỹ thuật Dự án Desk Buddy

Báo cáo tổng hợp thiết kế kỹ thuật, hiện thực hóa 4 phân hệ cốt lõi và kết quả đo kiểm xác minh của hệ thống giám sát môi trường bàn làm việc và nhắc nghỉ thông minh **Desk Buddy** trên nền tảng **ESP32-S3 DevKitC-1**.

---

## 1. Tóm tắt Điều hành & Phạm vi Dự án

**Mục tiêu:** Xây dựng một hệ thống IoT hoàn chỉnh từ đầu đến cuối (End-to-End) nhằm theo dõi liên tục 4 thông số môi trường tại góc học tập/làm việc (nhiệt độ, độ ẩm, chất lượng không khí tương đối, độ sáng), cảnh báo vượt ngưỡng theo thời gian thực và hỗ trợ quản lý nhịp làm việc Pomodoro kết hợp tín hiệu nhắc nghỉ vật lý.

### Phạm vi Hệ thống Đã Bàn giao

- **Phần cứng biên:** Bo mạch **ESP32-S3 DevKitC-1** tích hợp 3 cảm biến (`DHT11`, `MQ-135` kép AO/DO, `LDR`) và 2 cơ cấu chấp hành (`Active Buzzer`, `Status LED`).
- **Giao thức truyền thông:** MQTT hai chiều (`deskbuddy/node1/telemetry` chiều lên mỗi `5 giây`; `deskbuddy/node1/cmd` chiều xuống theo sự kiện).
- **Xử lý & Lưu trữ:** Bộ thu Python kiểm chuẩn dữ liệu nghiêm ngặt và hỗ trợ lưu trữ kép `MongoStore` / `FileStore` (`data/telemetry.jsonl`).
- **Ứng dụng người dùng:** Flask REST API (`5` endpoint) và React Dashboard (`3` tuyến giao diện `/`, `/alerts`, `/break`) cập nhật mỗi `3000 ms`.

---

## 2. Phân hệ 1: Phần cứng Biên & Firmware MQTT (ESP32-S3)

Firmware được quản lý bằng PlatformIO với 3 môi trường **ESP32-S3 DevKitC-1** (`board = esp32-s3-devkitc-1`, cờ `-D ARDUINO_USB_CDC_ON_BOOT=1 -D ARDUINO_USB_MODE=1 -D BOARD_ESP32_S3=1`): `[env:desk_buddy_s3]` *(mặc định, `+<desk_buddy/*.cpp>`)*, `[env:01_dht_s3]` (`+<01_dht_serial/*.cpp>`) và `[env:02_mq135_s3]` (`+<02_mq135_gpio4/*.cpp>`).

### Kiến trúc Phần cứng

- **Ánh xạ chân phần cứng (`firmware/desk_buddy/config.h`):**
  - `DHT11`: `GPIO 21` (nguồn `3V3`, kéo lên `10kΩ`, tránh bus SPI flash nội bộ).
  - `MQ-135 AO`: `GPIO 4` (`ADC1_CH3`, loại bỏ xung đột Wi-Fi RF); `MQ-135 DO`: `GPIO 5` (ngõ vào số tích cực mức thấp `LOW` từ bộ so sánh LM393).
  - `LDR`: `GPIO 1` (`ADC1_CH0`, cầu phân áp `3V3 -> LDR -> GPIO 1 -> 10kΩ -> GND`, tránh octal PSRAM).
  - `Active Buzzer`: `GPIO 12` (tích cực mức `HIGH`); `Status LED`: `GPIO 13` (tích cực mức `HIGH` qua điện trở `220Ω`).

### Kết nối Mạng & Độ bền Vận hành

- Cấu hình `analogReadResolution(12)` và `ADC_11db` trên `GPIO 4` và `GPIO 1`.
- Hàm `readAirQuality()` kiểm tra ưu tiên ngưỡng cứng `digitalRead(5) == LOW` (trả về ngay `4095`), ghi log đếm ngược thời gian làm nóng đầu dò `MQ135_WARMUP_MS = 30000` ms, sau đó đọc `analogReadMilliVolts(4)` hiệu chuẩn eFuse và quy đổi `raw = (mv * 4095 + 1650) / 3300` (kẹp `[0, 4095]`).
- Chuỗi thu thập DHT11 chịu lỗi: `primeDhtSensor()` thử mồi tối đa `DHT_BOOT_MAX_RETRIES = 3` lần (giãn cách `1200 ms`) lúc khởi động, `serviceDht()` lấy mẫu nền mỗi `DHT_SAMPLE_MS = 2500` ms, kiểm chuẩn `!isnan` và dải vật lý (`0–50 °C`, `5–100 %RH`), lưu bộ nhớ đệm LKG trong `DHT_CACHE_MAX_AGE_MS = 60000` ms (`60 giây`) rồi dự phòng `0.0` (`DHT_FALLBACK_TEMP_C`, `DHT_FALLBACK_HUM_PCT`) khi ngoại tuyến/quá hạn để **luồng `airRaw`/`lightRaw` không bao giờ bị bỏ qua**. Đồng bộ thời gian NTP (`pool.ntp.org`, `time.nist.gov`) có dự phòng `millis()/1000` khi `time < 1700000000`.
- Bộ máy trạng thái `serviceActuators()` thực thi lệnh `break` (`BREAK_STEPS = {120, 100, 120, 100, 200, 150}` ms), `buzzer` (`[100..10000]` ms, mặc định `800` ms) và `led` hoàn toàn không chặn và **chỉ kích hoạt qua lệnh MQTT (`deskbuddy/node1/cmd`)**; cảnh báo `hot`/`humid` được đánh giá ở backend/dashboard.

---

## 3. Phân hệ 2: Cầu nối Thu thập & Lưu trữ Kép

Phân hệ cầu nối (`bridge/subscriber.py`, `shared/telemetry.py`, `shared/store.py`) đảm nhiệm việc tách rời hạ tầng thiết bị khỏi tầng ứng dụng:

### Kiểm chuẩn Hợp đồng Dữ liệu (`shared/telemetry.py`)

- Đảm bảo tính toàn vẹn dữ liệu đầu vào trước khi ghi — từ chối mọi bản tin thiếu trường, sai kiểu, `nodeId` rỗng, hoặc vượt phạm vi hợp lệ (`tempC` trong `[-40, 80]`, `humidity` trong `[0, 100]`, `airRaw`/`lightRaw` trong `[0, 4095]`), đồng thời bổ sung dấu thời gian UTC `receivedAt` (ISO-8601).

### Lưu trữ Kép (`shared/store.py`)

- `MongoStore`: Kích hoạt khi `MONGO_URI` được thiết lập (`MONGO_DB="sensor"`, `MONGO_COLLECTION="telemetry"`, `serverSelectionTimeoutMS=4000`, đánh chỉ mục theo `ts`).
- `FileStore`: Mặc định khi `MONGO_URI` trống, ghi vào `data/telemetry.jsonl` và tự động cắt gọn tối đa `2000` bản ghi gần nhất để kiểm soát dung lượng đĩa.
- **Công cụ mô phỏng (`bridge/simulate.py`):** Hỗ trợ đầy đủ kịch bản `--once`, `--alert`, `--gas-alert`/`--digital-air`, `--digital-clean` và tự động in `stdout` khi không kết nối được MQTT Broker.

---

## 4. Phân hệ 3: Flask REST API & Cổng Gửi lệnh

Dịch vụ `backend/app.py` (cổng `5000`) cung cấp giao diện HTTP/JSON chuẩn cho tầng giao diện và công cụ bên ngoài:

- **4 endpoint truy vấn dữ liệu:** `GET /api/health` (trạng thái & cấu hình topic), `GET /api/latest` (bản ghi mới nhất & cảnh báo hiện tại), `GET /api/history?limit=50` (lịch sử tăng dần theo thời gian, kẹp `limit` trong `[1, 500]`), và `GET /api/alerts` (cảnh báo đang hoạt động, tối đa `30` sự kiện gần nhất từ `100` bản ghi mới nhất, kèm bảng ngưỡng).
- **1 endpoint điều khiển chiều xuống:** `POST /api/commands` kiểm tra tính hợp lệ của các lệnh `buzzer`, `led`, `break` (trả về `400` nếu sai định dạng, `503` nếu MQTT Broker không khả dụng) rồi phát trực tiếp lên `deskbuddy/node1/cmd`.

### Quy tắc Đánh giá Cảnh báo

- Bộ ngưỡng cảnh báo đồng nhất áp dụng trên cả `/api/latest` và `/api/alerts`: `hot` (`tempC >= 32`), `humid` (`humidity >= 80`), `air` (`airRaw >= 1800`), `dark` (`lightRaw <= 400`).

---

## 5. Phân hệ 4: Giao diện React Dashboard & Trải nghiệm Pomodoro

Ứng dụng `Frontend_Dashboard/` (cổng `3000`) xây dựng trên ngăn xếp **React `^18.2.0`**, **MUI `^5.10.5`**, **Nivo Line `^0.87.0`** và **React Router `^6.3.0`**:

- **Cơ chế cập nhật:** Hook `usePoll` tự động truy vấn API mỗi `3000 ms`, đảm bảo độ trễ hiển thị thấp mà không cần duy trì kết nối WebSocket phức tạp.
- **3 tuyến chức năng chính:**
  - `/` (**Dashboard**): Hiển thị 4 thẻ KPI thời gian thực, thanh cảnh báo trực tiếp và 4 biểu đồ đường Nivo vẽ 20 điểm gần nhất (trích từ `limit=40`).
  - `/alerts` (**Cảnh báo**): Trình bày rõ ràng bảng ngưỡng kích hoạt, các cảnh báo đang diễn ra và lịch sử sự kiện gần đây.
  - `/break` (**Nhắc nghỉ Pomodoro**): Tích hợp đồng hồ `25 phút` tập trung / `5 phút` nghỉ; khi chạm `00:00` tự động gọi `POST /api/commands` với `{"break": true}`, kèm nút kiểm tra còi báo thủ công.

---

## 6. Nhật ký Đo kiểm & Xác minh Phần cứng

Kết quả kiểm chứng tổng hợp giữa kiểm thử phần mềm tự động và kiểm thử phần cứng trên **ESP32-S3 DevKitC-1**:

| Hạng mục kiểm thử | Phương pháp thực hiện | Tiêu chí đạt | Trạng thái |
| :--- | :--- | :--- | :---: |
| **Kiểm thử tự động toàn tuyến** | `pytest shared/test_flow.py -v` (6 bộ kiểm thử) | 6/6 bộ kiểm thử vượt qua 100% | Đạt |
| **Kiểm thử biên dịch 3 môi trường S3 & DHT11 độc lập** | `pio run` cho `desk_buddy_s3`, `01_dht_s3`, `02_mq135_s3` và nạp Serial test `01_dht_s3` (`GPIO 21`) | Biên dịch sạch 3/3; `01_dht_s3` in `tempC`, `humidity`, `heatIndexC`, `ok`/`fail` mỗi `2000 ms`; `desk_buddy_s3` dùng `primeDhtSensor()` + LKG `60s` + fallback `0.0` giữ vững chu kỳ `airRaw`/`lightRaw` | Đạt |
| **Độ ổn định ADC1 khi bật Wi-Fi** | Đọc liên tục `GPIO 4` (`ADC1_CH3`) & `GPIO 1` (`ADC1_CH0`) + bench-test `02_mq135_s3` | Không lỗi treo ADC; giá trị mV hiệu chuẩn ổn định sau `30s` warmup | Đạt |
| **Ưu tiên ngưỡng cứng MQ-135 DO** | Kích hoạt cảm biến vượt ngưỡng LM393 (`GPIO 5` mức `LOW`) | `airRaw` nhảy tức thời lên `4095` và bật cảnh báo `air` | Đạt |
| **Điều khiển còi & LED không chặn** | Gửi liên tiếp `POST /api/commands` (`buzzer`, `led`, `break`) khi đang gửi telemetry | Còi phát đúng nhịp `BREAK_STEPS`, không rớt chu kỳ `5000 ms` | Đạt |
| **Dự phòng lưu trữ FileStore** | Tắt `MONGO_URI`, chạy `subscriber.py` + `app.py` | Tự động ghi `data/telemetry.jsonl`, cắt gọn `2000` bản ghi, API trả về `200` | Đạt |
