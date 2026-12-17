🌐 **Ngôn ngữ:** [English](../en/07-presentation-guide.md) | **Tiếng Việt**

[← Trung tâm Tài liệu](../README.md)

# 07. Hướng dẫn Thuyết trình & Bảo vệ Dự án

Tài liệu hỗ trợ đội ngũ trình bày dự án **Desk Buddy** mạch lạc trong khung thời gian **8 phút**, bao gồm phân bổ thời lượng, ghi chú diễn giả cho từng slide, ma trận phản biện Q&A và danh sách bàn giao sang phần demo trực tiếp.

Slide tiến độ là [docs/progress.tex](../progress.tex). Slide bảo vệ cuối là [docs/final-presentation.tex](../final-presentation.tex), cùng template. Khi sửa chân, ngưỡng, hoặc dải DHT11, sửa cả hai file cùng hướng dẫn này. Số liệu lấy từ `firmware/desk_buddy/config.h` và `shared/contract.json`:

- Board: **ESP32-S3 DevKitC-1**. DHT11 `GPIO 21`, MQ-135 AO `GPIO 4`, DO `GPIO 5`, LDR `GPIO 1`, còi `GPIO 12`, LED `GPIO 13`.
- Mẫu DHT11 hợp lệ: `0–50 °C` và `20–90 %RH`. Ngoài dải thì giữ mẫu tốt gần nhất trong `60 giây`, rồi gửi `0.0`. Cầu nối vẫn nhận `humidity` trong `[0, 100]`, nên `0.0` vẫn được lưu.
- Ngưỡng cảnh báo: nóng `≥ 32`, ẩm `≥ 80`, không khí `≥ 1800`, tối `≤ 400`.
- Bench `[env:02_mq135_s3]` trung bình `32` mẫu trên `GPIO 8`. Node chính không dùng chân đó.

---

## 1. Cấu trúc Bài thuyết trình & Phân bổ Thời gian (8 Phút)

| Slide | Chủ đề chính | Thời lượng | Mục tiêu truyền đạt |
| :---: | :--- | :---: | :--- |
| **1** | Tiêu đề & Bài toán thực tiễn | `0:45` | Đặt vấn đề môi trường bàn học/làm việc và sức khỏe tập trung |
| **2** | Kiến trúc hệ thống End-to-End | `1:15` | Trình bày luồng 4 tầng: ESP32-S3 → MQTT → Python/Store → React |
| **3** | Thiết kế phần cứng ESP32-S3 DevKitC-1 | `1:15` | Nhấn mạnh lựa chọn chân `ADC1`, cảm biến kép MQ-135 AO/DO và non-blocking |
| **4** | Tầng Dữ liệu, Kiểm chuẩn & REST API | `1:00` | Minh họa hợp đồng MQTT, lưu trữ kép MongoDB/JSONL và 5 endpoint REST |
| **5** | Giao diện React Dashboard & Pomodoro | `1:00` | Giới thiệu 3 trang `/`, `/alerts`, `/break` và vòng lặp điều khiển 2 chiều |
| **6** | Demo trực tiếp (Live Demo) | `2:00` | Chứng minh cảm biến thật/mô phỏng, cảnh báo và còi nhắc nghỉ Pomodoro |
| **7** | Kiểm thử, Đánh giá & Hướng phát triển | `0:45` | Kết quả 6/6 pytest pass, khả năng mở rộng đa nút và tổng kết |

---

## 2. Ghi chú Diễn giả Từng Slide

### Slide 1 — Bài toán & Tầm nhìn (`0:45`)

Nêu thực trạng người làm việc lâu tại bàn thường không nhận ra phòng nóng (`>= 32°C`), bí khí (`airRaw >= 1800`), thiếu sáng (`lightRaw <= 400`) hoặc quên nghỉ giải lao. Desk Buddy kết hợp giám sát môi trường thụ động với nhắc nghỉ chủ động bằng phần cứng tại chỗ.

### Slide 2 — Kiến trúc Hệ thống End-to-End (`1:00`)

Chỉ vào sơ đồ kiến trúc để làm rõ tính tách biệt (decoupling): thiết bị biên chỉ giao tiếp với Mosquitto qua `deskbuddy/node1/telemetry` (mỗi `5s`) và `deskbuddy/node1/cmd`, hoàn toàn độc lập với giao diện web.

### Slide 3 — Thiết kế Phần cứng Biên (`1:15`)

Giải thích lý do chọn **ESP32-S3 DevKitC-1**: gom toàn bộ cảm biến tương tự vào `ADC1` (`MQ-135 AO` trên `GPIO 4 / ADC1_CH3`, `LDR` trên `GPIO 1 / ADC1_CH0`) để tránh xung đột Wi-Fi RF; đọc điện áp hiệu chuẩn eFuse `analogReadMilliVolts(4)` sau `30s` warmup; kết hợp `MQ-135 DO` trên `GPIO 5` để phản ứng tức thời (`4095`) khi khí vượt ngưỡng; chạy chuỗi thu thập DHT11 chịu lỗi trên `GPIO 21` (`primeDhtSensor`, `serviceDht` `2500 ms`, `60s` LKG cache, `0.0` fallback); và dùng `serviceActuators()` không chặn chỉ nhận lệnh MQTT cho Buzzer (`GPIO 12`) và LED (`GPIO 13`).

### Slide 4 — Hợp đồng Dữ liệu & Lưu trữ Kép (`1:00`)

Nhấn mạnh bộ kiểm chuẩn `shared/telemetry.py` chặn dữ liệu lỗi ngay từ cửa ngõ, và kiến trúc lưu trữ kép (`MongoStore` khi có `MONGO_URI`, tự động chuyển `FileStore` `data/telemetry.jsonl` tối đa `2000` bản ghi khi chạy cục bộ), cùng 3 màn hình chính của React Dashboard (`^18.2.0`, MUI `^5.10.5`, Nivo Line `^0.87.0`).

### Slide 5 — Trình diễn Trực tiếp (`2:30`)

Chạy nhanh theo kịch bản trong [03-demo-and-operations-runbook.md](./03-demo-and-operations-runbook.md): quan sát KPI & biểu đồ cập nhật mỗi `3000 ms` trên `/`, che LDR hoặc chạy `simulate.py --once --alert` để kích hoạt cảnh báo trên `/alerts`, và bấm thử còi / gửi `{"break": true}` trên `/break`.

### Slide 6 — Xác minh & Đánh đổi Kỹ thuật (`1:00`)

Trình bày kết quả `6/6` bộ kiểm thử tự động trong `shared/test_flow.py`, giải thích đánh đổi giữa giá trị `airRaw` tương đối so với ppm tuyệt đối, chuỗi thu thập DHT11 chịu lỗi (`serviceDht` `2500 ms`, cửa sổ `0–50 °C` / `20–90 %RH`, LKG `60s`, fallback `0.0`), và cơ chế non-blocking `BREAK_STEPS` đảm bảo không rớt gói MQTT. Bench `01_dht_s3` đọc `GPIO 21`. Bench `02_mq135_s3` trung bình `32` mẫu trên `GPIO 8`; node chính đọc AO `GPIO 4` và DO `GPIO 5`.

### Slide 7 — Lộ trình Phát triển & Kết luận (`0:30`)

Tóm tắt giá trị cốt lõi của Desk Buddy và hướng mở rộng đa nút (`deskbuddy/+/telemetry`), xác thực MQTT over TLS (cổng `8883`) khi triển khai thực tế.

---

## 3. Ma trận Hỏi đáp Phản biện (Q&A Defense)

| Câu hỏi thường gặp từ Hội đồng | Hướng trả lời ngắn gọn, dựa trên bằng chứng kỹ thuật |
| :--- | :--- |
| **Tại sao `airRaw` không hiển thị đơn vị ppm?** | MQ-135 là cảm biến bán dẫn đa khí (NH3, CO2, khói, benzen); việc quy đổi sang ppm tuyệt đối cần buồng khí chuẩn và bù trừ nhiệt-ẩm riêng từng mẫu. Desk Buddy dùng thang ADC 12-bit tương đối (`0–4095`, hiệu chuẩn mV từ eFuse ESP32-S3) kết hợp ngưỡng cứng LM393 (`DO`) để cảnh báo xu hướng chất lượng không khí đáng tin cậy và minh bạch. |
| **Tại sao dùng `GPIO 4` và `GPIO 1` trên ESP32-S3?** | Trên **ESP32-S3 DevKitC-1**, `GPIO 4` (`ADC1_CH3`) và `GPIO 1` (`ADC1_CH0`) thuộc bộ `ADC1`, hoạt động hoàn toàn độc lập với Wi-Fi RF, đồng thời tránh vùng chân SPI flash nội bộ và octal PSRAM. |
| **Khi còi báo kêu 3 tiếng bíp Pomodoro, thiết bị có bị treo không?** | Không. Firmware cài đặt hàm `serviceActuators()` theo bộ máy trạng thái không chặn dựa trên `millis()` với chuỗi `BREAK_STEPS = {120, 100, 120, 100, 200, 150}` ms, nên `PubSubClient::loop()` và chu kỳ gửi telemetry `5000 ms` không hề bị gián đoạn. |
| **Điều gì xảy ra nếu mất kết nối MongoDB hoặc cảm biến DHT11 lỗi?** | Nếu không cấu hình `MONGO_URI`, `shared/store.py` tự động chuyển sang `FileStore` (`data/telemetry.jsonl`, tự cắt gọn `2000` bản ghi). Nếu `DHT11` trả về `NaN` hoặc ngoài dải (`0–50 °C`, `20–90 %RH`), firmware thử mồi lại lúc khởi động (`primeDhtSensor` 3 lần), giữ mẫu hợp lệ gần nhất trong `60 giây` (LKG cache), rồi fallback về `0.0` để không làm gián đoạn dữ liệu `MQ-135` (`airRaw`) và `LDR` (`lightRaw`); đồng thời có sẵn môi trường `[env:01_dht_s3]` để kiểm tra nhanh phần cứng `GPIO 21`. |
| **Hệ thống có thể mở rộng cho nhiều bàn làm việc cùng lúc không?** | Có. Kiến trúc đã tách `nodeId` trong payload và cấu trúc topic `deskbuddy/node1/...`; chỉ cần mở rộng subscriber theo wildcard `deskbuddy/+/telemetry` và thêm tham số lọc `nodeId` ở Flask API. |
| **Làm sao đảm bảo bảo mật nếu triển khai ngoài mạng nội bộ?** | Cần bật xác thực username/password + ACL theo topic trên Mosquitto, mã hóa kết nối bằng MQTT over TLS (cổng `8883`), phục vụ REST API qua HTTPS và giữ toàn bộ mật khẩu Wi-Fi / `MONGO_URI` ngoài Git. |

---

## 4. Danh sách Kiểm tra Kết thúc & Bàn giao Demo Trực tiếp

Trước khi chuyển màn hình từ slide sang cửa sổ demo trực tiếp, xác nhận nhanh 4 điểm sau:

- [ ] Trình duyệt mở sẵn 2 tab: `http://localhost:3000/` (Dashboard) và `http://localhost:3000/break` (Pomodoro).
- [ ] Terminal hiển thị sẵn `bridge/subscriber.py` đang nhận gói tin mỗi `5 giây` để hội đồng thấy luồng dữ liệu thật.
- [ ] Cửa sổ lệnh dự phòng đã chuẩn bị sẵn `python3 bridge/simulate.py --once --alert` và `curl -X POST http://127.0.0.1:5000/api/commands -H "Content-Type: application/json" -d '{"break": true}'`.
- [ ] Bo mạch **ESP32-S3 DevKitC-1** đặt ở vị trí dễ quan sát đèn LED (`GPIO 13`) và nghe rõ tiếng còi Active Buzzer (`GPIO 12`).
