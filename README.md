# Desk Buddy

Một node ESP32 đo môi trường bàn học, gửi một JSON qua MQTT, lưu lịch sử và hiện dashboard. Phạm vi bài tập lớn là cảm biến, giao thức và ứng dụng. Không gồm chatbot hay quản lý công việc.

Hợp đồng dùng chung nằm ở [shared/contract.json](shared/contract.json).

- Topic lên: `deskbuddy/node1/telemetry`
- Topic xuống: `deskbuddy/node1/cmd`
- Payload: `nodeId`, `ts`, `tempC`, `humidity`, `airRaw`, `lightRaw`
- Chân: MQ135 GPIO 4 (hỗ trợ DO/ADC2), LDR GPIO 35 (ADC1). DHT11 GPIO 27. Buzzer GPIO 25. LED GPIO 26.

`airRaw` và `lightRaw` là số 0–4095. MQ135 không được hiệu thành ppm (khi dùng chân DO trên GPIO 4, mức cảnh báo vượt ngưỡng trả về 4095).

## Chạy trên máy

Cài Mosquitto, rồi:

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -r bridge/requirements.txt -r backend/requirements.txt
```

Ba tiến trình:

```bash
python bridge/subscriber.py
python backend/app.py
cd Frontend_Dashboard && npm install && npm start
```

Dashboard mở ở cổng 3000, API ở cổng 5000. Chưa có ESP32 thì phát mẫu bằng `python bridge/simulate.py`. Tắt simulate trước khi ESP32 publish, vì cả hai dùng cùng topic.

Không đặt `MONGO_URI` thì dữ liệu ghi vào `data/telemetry.jsonl`. Có chuỗi Atlas của nhóm thì export `MONGO_URI` trước khi chạy subscriber và API. Không commit chuỗi này.

Wi-Fi và broker của node sửa trong [firmware/desk_buddy/config.h](firmware/desk_buddy/config.h). Nạp [firmware/01_dht_serial/01_dht_serial.ino](firmware/01_dht_serial/01_dht_serial.ino) (DHTPIN 27) hoặc [firmware/02_mq135_gpio4/02_mq135_gpio4.ino](firmware/02_mq135_gpio4/02_mq135_gpio4.ino) trước để thấy giá trị cảm biến trên Serial, rồi mới nạp [firmware/desk_buddy/desk_buddy.ino](firmware/desk_buddy/desk_buddy.ino).

## Nạp firmware với VS Code & PlatformIO

Dự án đã cấu hình sẵn [platformio.ini](platformio.ini) với 4 môi trường:
- `env:01_dht_serial`: Kiểm tra riêng DHT11 trên GPIO 27
- `env:02_mq135_gpio4`: Kiểm tra riêng MQ-135 trên GPIO 4 (cả AO và DO)
- `env:desk_buddy`: Full node chế độ Analog AO
- `env:desk_buddy_digital`: Full node chế độ Digital DO (chống xung đột ADC2 với Wi-Fi)

Xem chi tiết từng bước nạp board, cân chỉnh biến trở và xử lý lỗi tại [docs/PLATFORMIO_GUIDE.md](docs/PLATFORMIO_GUIDE.md).

Thư viện Arduino: DHT sensor library, Adafruit Unified Sensor, PubSubClient.

Kịch bản demo và phần việc trong báo cáo: [docs/DEMO.md](docs/DEMO.md), [docs/BAO_CAO.md](docs/BAO_CAO.md).

Chỉ nạp sketch trong `firmware/`. Lần cắm đầu kiểm tra DHT11 trên GPIO 27 hoặc MQ135 trên GPIO 4. LDR, còi và LED cắm sau.
