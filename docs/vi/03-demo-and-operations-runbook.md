🌐 **Ngôn ngữ:** [English](../en/03-demo-and-operations-runbook.md) | **Tiếng Việt**

[← Trung tâm Tài liệu](../README.md)

# 03. Kịch bản Demo & Sổ tay Vận hành (Operations Runbook)

Tài liệu cung cấp danh sách kiểm tra trước buổi trình diễn, kịch bản demo trực tiếp trong 5 phút, phương án xử lý sự cố ngoại tuyến và các nguyên tắc bảo mật vận hành cho hệ thống Desk Buddy.

---

## 1. Danh sách Kiểm tra Trước Demo (Pre-Demo Readiness Checklist)

Thực hiện toàn bộ các mục dưới đây ít nhất 10 phút trước khi trình diễn:

- [ ] **MQTT Broker (`1883`):** Mosquitto đang chạy và lắng nghe kết nối trên mạng LAN (nếu dùng phần cứng thật) hoặc `127.0.0.1` (nếu dùng mô phỏng).
- [ ] **Bo mạch ESP32-S3 DevKitC-1:** Đã cấp nguồn trước tối thiểu `30 giây` để vượt qua chu kỳ làm nóng `MQ135_WARMUP_MS = 30000` ms; đèn báo ngưỡng `DO` trên MQ-135 đang tắt ở không khí sạch; cảm biến `DHT11` (`GPIO 21`) hiển thị nhiệt độ/độ ẩm hợp lệ (nếu trả về `0.0` fallback, kiểm tra nhanh bằng `pio run -e 01_dht_s3 -t upload`).
- [ ] **Subscriber (`bridge/subscriber.py`):** Đang chạy và hiển thị log nhận bản tin mỗi `5 giây` từ `deskbuddy/node1/telemetry`.
- [ ] **Lưu trữ (`shared/store.py`):** Đã xác nhận chế độ mong muốn — `FileStore` (`data/telemetry.jsonl`) hoặc `MongoStore` (`MONGO_URI` hợp lệ).
- [ ] **Flask REST API (`backend/app.py`):** Trả về HTTP `200` tại `http://127.0.0.1:5000/api/health`.
- [ ] **React Dashboard (`Frontend_Dashboard/`):** Mở sẵn tại `http://localhost:3000`, các biểu đồ Nivo hiển thị dữ liệu mới nhất và cập nhật tự động mỗi `3000 ms`.
- [ ] **Kiểm thử tự động:** Chạy `pytest shared/test_flow.py -v` đạt 100% pass (6/6 bộ kiểm thử).

---

## 2. Kịch bản Trình diễn Trực tiếp 5 Phút

| Thời gian | Giai đoạn | Thao tác trực tiếp | Kết quả kỳ vọng trên màn hình / phần cứng |
| :---: | :--- | :--- | :--- |
| **0:00 – 1:00** | **Tổng quan & Dữ liệu thời gian thực** | Mở trang `/` trên Dashboard (`http://localhost:3000`). Chỉ rõ 4 thẻ KPI và 4 biểu đồ Nivo (20 điểm gần nhất từ `limit=40`). | Giá trị `tempC`, `humidity`, `airRaw`, `lightRaw` cập nhật mượt mỗi `3–5 giây`. |
| **1:00 – 2:00** | **Tương tác cảm biến phần cứng** | Che quang trở `LDR` (`GPIO 1`) bằng tay để giảm ánh sáng xuống `<= 400`, hoặc kích hoạt thử mùi cồn/khí gần `MQ-135` (`GPIO 4`/`GPIO 5`). | Thẻ KPI đổi trạng thái, cảnh báo `dark`, `air` (hoặc `hot`/`humid` từ DHT11) xuất hiện trên `/` và `/alerts`; còi/LED không tự kêu cục bộ nếu chưa có lệnh MQTT. |
| **2:00 – 3:00** | **Điều khiển hai chiều (Downlink)** | Gửi lệnh LED/Buzzer qua API hoặc chuyển sang trang `/break` và bấm nút thử còi báo thủ công. | Flask API publish lên `deskbuddy/node1/cmd`; `Active Buzzer` (`GPIO 12`) kêu ngay lập tức mà không làm gián đoạn luồng gửi telemetry. |
| **3:00 – 4:00** | **Tính năng Pomodoro & Nhắc nghỉ** | Trình bày đồng hồ Pomodoro (`25 phút` tập trung / `5 phút` nghỉ) trên `/break`; gửi lệnh `{"break": true}` mô phỏng thời điểm `00:00`. | ESP32-S3 thực thi chuỗi 3 tiếng bíp non-blocking (`{120, 100, 120, 100, 200, 150}` ms). |
| **4:00 – 5:00** | **Độ tin cậy & Bộ mô phỏng** | Chạy `python3 bridge/simulate.py --once --alert` (hoặc `--gas-alert`) và mở `/alerts` để chứng minh tính năng theo dõi lịch sử cảnh báo (tối đa 30 sự kiện từ 100 bản ghi gần nhất). | Cảnh báo mới xuất hiện tức thì; kết thúc bằng `pytest shared/test_flow.py -v`. |

---

## 3. Cẩm nang Xử lý Sự cố & Chế độ Ngoại tuyến

Khi xảy ra sự cố mạng, phần cứng hoặc cơ sở dữ liệu ngay trong buổi demo, áp dụng các phương án dự phòng tức thì sau:

| Tình huống sự cố | Dấu hiệu nhận biết | Phương án xử lý khẩn cấp (< 30 giây) |
| :--- | :--- | :--- |
| **ESP32-S3 mất Wi-Fi hoặc lỏng dây cảm biến** | Dashboard đứng số quá `10 giây`, Serial báo lỗi kết nối | Giữ nguyên `subscriber.py`, `app.py`, Dashboard; chạy ngay `python3 bridge/simulate.py` để tiếp tục trình diễn luồng thật qua MQTT. |
| **DHT11 báo `NaN` hoặc hiển thị `0.0` trên Dashboard** | Lỏng dây `GPIO 21` hoặc thiếu kéo lên `10kΩ` lên `3V3` | Firmware vẫn giữ LKG cache `60s` rồi fallback `0.0` nên `airRaw`/`lightRaw` không bị gián đoạn; dùng `pio run -e 01_dht_s3 -t upload` để kiểm tra riêng DHT11 (`ok`/`fail`) hoặc bật `simulate.py` nếu cần trình diễn nhiệt/ẩm. |
| **MongoDB bị ngắt kết nối hoặc chậm** | `MongoStore` vượt quá `serverSelectionTimeoutMS = 4000` ms | Hủy biến `unset MONGO_URI` và khởi động lại `subscriber.py` + `app.py`; hệ thống tự động chuyển sang `FileStore` (`data/telemetry.jsonl`). |
| **MQTT Broker bị lỗi / tường lửa chặn cổng `1883`** | `POST /api/commands` trả về HTTP `503` | Khởi động lại `mosquitto -p 1883` trên `127.0.0.1`; nếu vẫn cần trình diễn cấu trúc bản tin, chạy `python3 bridge/simulate.py --once --alert` (tự động in JSON ra `stdout`). |
| **Không gian demo quá tối khiến cảnh báo `dark` bật liên tục** | `lightRaw <= 400` liên tục trên Dashboard | Chiếu đèn bàn gần `LDR` (`GPIO 1`) hoặc giải thích trực tiếp đây là tính năng cảnh báo thiếu sáng đang hoạt động đúng thiết kế. |
| **Mạng trường học chặn đồng bộ NTP** | Thời gian `ts` nhỏ hơn `1700000000` | Không cần can thiệp — firmware tự động dự phòng bằng `millis()/1000` và `subscriber.py` vẫn gắn nhãn thời gian UTC chuẩn `receivedAt` (ISO-8601). |

---

## 4. Bảo mật Vận hành & Quản lý Bí mật (Secrets Hygiene)

- **Không bao giờ đưa thông tin nhạy cảm vào Git:** Mật khẩu Wi-Fi (`WIFI_SSID`, `WIFI_PASS` trong `firmware/desk_buddy/config.h`) và chuỗi kết nối có tài khoản (`MONGO_URI`) chỉ được cấu hình cục bộ hoặc qua biến môi trường; luôn kiểm tra `git diff` trước khi commit.
- **Cô lập mạng MQTT khi mở rộng:** Trong môi trường demo nội bộ, Mosquitto chạy không xác thực trên cổng `1883`. Khi triển khai thực tế trên mạng công cộng, bắt buộc bật xác thực username/password, ACL theo topic (`deskbuddy/node1/#`) và mã hóa TLS (cổng `8883`).
- **Kiểm chuẩn đầu vào chặt chẽ:** `shared/telemetry.py` từ chối mọi bản tin thiếu trường, sai kiểu hoặc vượt ngưỡng vật lý (`tempC` ngoài `[-40, 80]`, `humidity` ngoài `[0, 100]`, `airRaw`/`lightRaw` ngoài `[0, 4095]`); `backend/app.py` chỉ chấp nhận 3 khóa lệnh hợp lệ (`buzzer`, `led`, `break`) và kẹp `ms` trong `[100, 10000]`.
- **Giới hạn tài nguyên lưu trữ:** `FileStore` tự động cắt gọn `data/telemetry.jsonl` giữ lại tối đa `2000` bản ghi gần nhất để tránh đầy ổ đĩa khi chạy dài ngày.

---

## 5. Các Lệnh Xác minh Nhanh

```bash
# 1. Xác minh toàn bộ 6 bộ kiểm thử tự động
source .venv/bin/activate
pytest shared/test_flow.py -v

# 2. Kiểm tra sức khỏe Flask API
curl -s http://127.0.0.1:5000/api/health

# 3. Bắn thử 1 gói cảnh báo tổng hợp qua Simulator
python3 bridge/simulate.py --once --alert

# 4. Bắn thử 1 gói cảnh báo khí gas mức cực đại (airRaw=4095)
python3 bridge/simulate.py --once --gas-alert

# 5. Kiểm tra lệnh bật/tắt LED và phát tiếng bíp nghỉ giải lao
curl -s -X POST http://127.0.0.1:5000/api/commands \
  -H "Content-Type: application/json" \
  -d '{"led": true}'

curl -s -X POST http://127.0.0.1:5000/api/commands \
  -H "Content-Type: application/json" \
  -d '{"break": true}'
```
