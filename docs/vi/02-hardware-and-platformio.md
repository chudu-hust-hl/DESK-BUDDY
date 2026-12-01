🌐 **Ngôn ngữ:** [English](../en/02-hardware-and-platformio.md) | **Tiếng Việt**

[← Trung tâm Tài liệu](../README.md)

# 02. Phần cứng ESP32-S3 & Hướng dẫn PlatformIO

Tài liệu đặc tả kỹ thuật phần cứng dành riêng cho nền tảng **ESP32-S3 DevKitC-1**, bao gồm danh mục vật tư (BOM), sơ đồ chân đấu dây, cơ chế đọc cảm biến MQ-135 kép AO/DO, cấu hình PlatformIO và bảng xử lý lỗi phần cứng.

---

## 1. Danh mục Vật tư (BOM)

| STT | Linh kiện | Thông số kỹ thuật | Số lượng | Ghi chú |
| :---: | :--- | :--- | :---: | :--- |
| 1 | **ESP32-S3 DevKitC-1** | MCU lõi kép Xtensa LX7, USB CDC tích hợp | 1 | Board mục tiêu duy nhất (`esp32-s3-devkitc-1`) |
| 2 | **Cảm biến DHT11** | Đo nhiệt độ (`0–50°C`) & độ ẩm (`20–90% RH`) | 1 | Cấp nguồn `3V3` |
| 3 | **Module MQ-135** | Ngõ ra kép Analog (`AO`) + Digital (`DO` LM393) | 1 | Cuộn đốt heater cần nguồn `5V` ổn định |
| 4 | **Quang trở LDR** | GL5528 hoặc tương đương | 1 | Mắc thành cầu phân áp với điện trở `10kΩ` |
| 5 | **Active Buzzer** | Còi chủ động `3.3V` / `5V` (kích mức `HIGH`) | 1 | Phát âm báo khi có lệnh `buzzer` hoặc `break` |
| 6 | **LED đơn 5mm** | Màu bất kỳ (xanh/đỏ/vàng) | 1 | Đèn báo trạng thái nối tiếp điện trở `220Ω` |
| 7 | **Điện trở** | `10kΩ` (×2), `220Ω` (×1) | 3 | Kéo lên DHT11, cầu phân áp LDR, hạn dòng LED |
| 8 | **Breadboard & Dây cắm** | Breadboard 830 lỗ, dây jumper đực-đực / đực-cái | 1 bộ | Đảm bảo dây nguồn `5V` và `GND` tiếp xúc chắc |

---

## 2. Sơ đồ Chân & Đặc tả Đấu dây ESP32-S3 DevKitC-1

Toàn bộ định nghĩa chân được quản lý tập trung trong `firmware/desk_buddy/config.h`:

| Linh kiện | Chân linh kiện | Macro `config.h` | Chân ESP32-S3 | Kênh / Chế độ | Ghi chú điện học bắt buộc |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **DHT11** | `DATA` | `DHTPIN` | `GPIO 21` | Digital I/O | Mắc điện trở kéo lên `10kΩ` giữa `GPIO 21` và `3V3`; tránh bus SPI flash nội bộ |
| **DHT11** | `VCC` / `GND` | — | `3V3` / `GND` | Nguồn | Không cấp `5V` trực tiếp vào chân `DATA` |
| **MQ-135** | `AO` (Analog) | `MQ135_AO_PIN` | `GPIO 4` | `ADC1_CH3` | Dùng bộ `ADC1` để loại bỏ hoàn toàn xung đột khi bật Wi-Fi RF |
| **MQ-135** | `DO` (Digital) | `MQ135_DO_PIN` | `GPIO 5` | Digital Input | Ngõ ra bộ so sánh LM393, tích cực mức thấp (`LOW`) khi vượt ngưỡng chiết áp |
| **MQ-135** | `VCC` / `GND` | — | `5V` / `GND` | Nguồn | Cấp `5V` cho cuộn gia nhiệt; đảm bảo ngưỡng áp `AO` không vượt quá `3.3V` |
| **LDR** | Nút chia áp | `LDR_PIN` | `GPIO 1` | `ADC1_CH0` | Mắc `3V3 -> LDR -> GPIO 1 -> 10kΩ -> GND`; tránh vùng chân octal PSRAM |
| **Active Buzzer** | `+` (`SIG`) | `BUZZER_PIN` | `GPIO 12` | Digital Output | Tích cực mức cao (`HIGH`), chân `-` nối `GND`; chỉ điều khiển qua lệnh MQTT (`deskbuddy/node1/cmd`) |
| **Status LED** | Anode (`+`) | `LED_PIN` | `GPIO 13` | Digital Output | Tích cực mức cao (`HIGH`) qua điện trở `220Ω` xuống `GND`; chỉ điều khiển qua lệnh MQTT (`deskbuddy/node1/cmd`) |

### Tổng quan Sơ đồ Đấu dây

> **Lưu ý chung về nối đất (Common GND):** Toàn bộ nguồn `3V3`, `5V`, các module cảm biến và bo mạch **ESP32-S3 DevKitC-1** bắt buộc phải nối chung một đường `GND` để giá trị đọc ADC chính xác và không bị nhiễu trôi.

---

## 3. Hiệu chuẩn Cảm biến, Thời gian Làm nóng 30s & Vận hành Kép AO/DO

Firmware `firmware/desk_buddy/desk_buddy.cpp` cấu hình bộ chuyển đổi tương tự-số ngay trong `setup()`:

- Đặt độ phân giải `analogReadResolution(12)` (dải `0–4095`).
- Thiết lập suy hao `ADC_11db` trên cả `GPIO 4` (`MQ-135 AO`) và `GPIO 1` (`LDR`) để đọc toàn dải điện áp đến ~`3.3V`.
- Chờ `1s` ổn định USB CDC sau `Serial.begin(115200)` và `2s` ổn định nguồn trước khi khởi tạo mạng.

### Quy trình 3 bước `readAirQuality()` của MQ-135

1. **Ưu tiên ngưỡng cứng LM393 (`DO` trên `GPIO 5`):** Firmware kiểm tra `digitalRead(5) == LOW` trước tiên. Nếu bộ so sánh phần cứng kích hoạt mức thấp, hàm trả về ngay giá trị cực đại `4095` để đảm bảo cảnh báo tức thời không bị trễ.
2. **Cửa sổ làm nóng đầu dò (`MQ135_WARMUP_MS = 30000` ms):** Khi `millis() < 30000`, Serial Monitor ghi log đếm ngược thời gian làm nóng cuộn đốt MQ-135. Giá trị đọc trong `30 giây` đầu chỉ mang tính tham khảo cho tới khi nhiệt độ đầu dò ổn định.
3. **Đọc điện áp hiệu chuẩn eFuse (`analogReadMilliVolts(4)`):** Thay vì đọc thô `analogRead()`, firmware đọc giá trị millivolt đã hiệu chuẩn từ nhà máy của ESP32-S3 rồi quy đổi sang thang `12-bit`:

```cpp
raw = (mv * 4095 + 1650) / 3300; // kẹp trong khoảng [0, 4095]
```

### Hành vi Cảm biến DHT11 & LDR

- **Chuỗi thu thập DHT11 chịu lỗi (`firmware/desk_buddy/config.h` & `desk_buddy.cpp`):**
  1. **Mồi khởi động lạnh (`primeDhtSensor()`):** Ngay sau khi ổn định nguồn trong `setup()`, firmware thử đọc tối đa `DHT_BOOT_MAX_RETRIES = 3` lần (giãn cách `DHT_BOOT_RETRY_DELAY_MS = 1200` ms) để nạp mẫu hợp lệ đầu tiên trước khi kết nối Wi-Fi/MQTT.
  2. **Lấy mẫu nền không chặn (`serviceDht()`):** Trong `loop()`, firmware đọc DHT11 mỗi `DHT_SAMPLE_MS = 2500` ms (tách biệt khỏi chu kỳ gửi `PUBLISH_MS = 5000` ms).
  3. **Kiểm chuẩn dải vật lý (`isValidDhtSample()`):** Từ chối mọi mẫu `NaN` hoặc nằm ngoài dải datasheet của DHT11 (`0–50 °C` theo `DHT_TEMP_MIN_C`/`DHT_TEMP_MAX_C` và `5–100 %RH` theo `DHT_HUM_MIN_PCT`/`DHT_HUM_MAX_PCT`).
  4. **Bộ nhớ đệm LKG `60s` (`DHT_CACHE_MAX_AGE_MS = 60000` ms):** Khi cảm biến lỗi đọc tạm thời, `resolveDhtTelemetry()` giữ lại giá trị hợp lệ gần nhất (Last-Known-Good) trong tối đa `60 giây`.
  5. **Dự phòng `0.0` khi ngoại tuyến/quá hạn:** Nếu cảm biến chưa từng đọc thành công hoặc LKG đã quá `60 giây`, firmware gửi `0.0` (`DHT_FALLBACK_TEMP_C = 0.0f`, `DHT_FALLBACK_HUM_PCT = 0.0f`) để **không bao giờ làm rớt dữ liệu `MQ-135` (`airRaw`) và `LDR` (`lightRaw`)** trên mỗi chu kỳ `5000 ms`.
- **Cơ cấu chấp hành chỉ điều khiển qua MQTT:** Còi báo (`GPIO 12`) và LED (`GPIO 13`) chỉ phản hồi lệnh từ topic `deskbuddy/node1/cmd` (`buzzer`, `led`, `break`). Các cảnh báo DHT11 (`hot` khi `tempC >= 32`, `humid` khi `humidity >= 80`) được đánh giá tại tầng backend/dashboard, không tự động kích còi cục bộ trên ESP32-S3.
- **Chuẩn diễn giải giá trị `airRaw` và `lightRaw`:**
  - `airRaw` (`0–4095`): Giá trị ADC tương đối chưa quy đổi ppm; **giá trị càng cao biểu thị chất lượng không khí càng kém** (ngưỡng cảnh báo mặc định `>= 1800`).
  - `lightRaw` (`0–4095`): Giá trị ADC từ cầu phân áp LDR; **giá trị càng cao biểu thị ánh sáng càng mạnh** (ngưỡng cảnh báo tối mặc định `<= 400`).

---

## 4. Cấu hình PlatformIO & Các Môi trường Biên dịch

Tệp `platformio.ini` tại thư mục gốc định nghĩa cấu hình chuẩn hóa cho **ESP32-S3 DevKitC-1**:

- `default_envs = desk_buddy_s3`
- `src_dir = firmware`
- `platform = espressif32`
- `board = esp32-s3-devkitc-1`
- `framework = arduino`
- `monitor_speed = 115200`
- `upload_speed = 921600`
- `build_flags`:
  - `-D ARDUINO_USB_CDC_ON_BOOT=1` (bật cổng Serial qua USB gốc của ESP32-S3)
  - `-D ARDUINO_USB_MODE=1`
  - `-D BOARD_ESP32_S3=1`
- `lib_deps`:
  - `adafruit/DHT sensor library@^1.4.6`
  - `adafruit/Adafruit Unified Sensor@^1.1.14`
  - `knolleary/PubSubClient@^2.8`

### Các Môi trường Biên dịch Khả dụng

`platformio.ini` tách riêng phạm vi biên dịch bằng `build_src_filter = -<*> +<.../*.cpp>` cho 3 môi trường **ESP32-S3 DevKitC-1**:

| Môi trường PlatformIO | Bộ lọc mã nguồn (`build_src_filter`) | Mục đích sử dụng |
| :--- | :--- | :--- |
| `[env:desk_buddy_s3]` *(mặc định)* | `+<desk_buddy/*.cpp>` | Firmware sản xuất đầy đủ: đọc 3 cảm biến (`primeDhtSensor` + `serviceDht` + `60s` LKG/`0.0` fallback), Wi-Fi, NTP, MQTT 2 chiều, điều khiển non-blocking |
| `[env:01_dht_s3]` | `+<01_dht_serial/*.cpp>` | Chương trình bench-test độc lập cho DHT11 trên `GPIO 21` (trễ `ARDUINO_USB_CDC_ON_BOOT`, kiểm tra `!isnan` và dải `0–50 °C` / `5–100 %RH`, in `tempC`, `humidity`, `heatIndexC`, bộ đếm `ok`/`fail` mỗi `2000 ms`) |
| `[env:02_mq135_s3]` | `+<02_mq135_gpio4/*.cpp>` | Chương trình bench-test riêng cho cảm biến MQ-135 (lấy mẫu quá mức 32 mẫu, giãn cách `2 ms`, in log mỗi `1000 ms`) |

> **Lưu ý quan trọng về Bench-test (`02_mq135_gpio4.cpp`):** Tệp `firmware/02_mq135_gpio4/02_mq135_gpio4.cpp` hiện đang khai báo `#define MQ135_PIN 8` trong mã nguồn. Khi chạy môi trường `pio run -e 02_mq135_s3`, bạn cần **kiểm tra dây cắm vào `GPIO 8` hoặc sửa macro thành `#define MQ135_PIN 4`** để khớp với sơ đồ chân chính thức (`GPIO 4` / `ADC1_CH3`).

---

## 5. Quy trình Nạp Firmware & Bench-Test (IDE & CLI)

### Nạp Firmware Sản xuất (`desk_buddy_s3`)

```bash
# Biên dịch kiểm tra lỗi
pio run -e desk_buddy_s3

# Nạp firmware vào ESP32-S3 DevKitC-1
pio run -e desk_buddy_s3 -t upload

# Mở Serial Monitor tốc độ 115200 baud
pio device monitor -e desk_buddy_s3 -b 115200
```

**Thao tác trên VS Code (PlatformIO IDE):**
1. Mở thư mục gốc `DESK-BUDDY` trong VS Code.
2. Tại thanh trạng thái phía dưới (Project Environment Switcher), chọn `env:desk_buddy_s3`.
3. Nhấn biểu tượng **Build (✓)** → **Upload (→)** → **Serial Monitor (🔌)**.

### Chạy Kiểm thử DHT11 Độc lập (`01_dht_s3`)

Môi trường `[env:01_dht_s3]` (`firmware/01_dht_serial/01_dht_serial.cpp`) dùng `DHTPIN = 21` trên ESP32-S3 (có `delay(1000)` cho `ARDUINO_USB_CDC_ON_BOOT`), kiểm chuẩn `!isnan` và dải vật lý `0–50 °C` / `5–100 %RH`, đồng thời in `tempC`, `humidity`, `heatIndexC` cùng bộ đếm `ok`/`fail` mỗi `2000 ms`:

```bash
pio run -e 01_dht_s3 -t upload
pio device monitor -e 01_dht_s3 -b 115200
```

### Chạy Kiểm thử Nhiễu MQ-135 Độc lập (`02_mq135_s3`)

```bash
# Kiểm tra/cập nhật #define MQ135_PIN 4 trong firmware/02_mq135_gpio4/02_mq135_gpio4.cpp trước khi nạp
pio run -e 02_mq135_s3 -t upload
pio device monitor -e 02_mq135_s3 -b 115200
```

---

## 6. Ma trận Xử lý Sự cố Phần cứng

| Hiện tượng / Lỗi | Nguyên nhân phổ biến | Cách khắc phục |
| :--- | :--- | :--- |
| **Serial Monitor trắng màn hình / không in log** | Thiếu cờ USB CDC hoặc chưa nhấn Reset sau khi nạp | Đảm bảo giữ `-D ARDUINO_USB_CDC_ON_BOOT=1` và `-D ARDUINO_USB_MODE=1`; cắm đúng cổng USB (UART/OTG) trên DevKitC-1 |
| **Không nạp được firmware (Timed out waiting for packet header)** | Bo mạch chưa vào chế độ bootloader | Giữ nút `BOOT`, nhấn thả nút `RST`, sau đó thả `BOOT` rồi chạy lại lệnh `upload` |
| **DHT11 báo `NaN` hoặc fallback về `0.0`** | Lỏng dây `GPIO 21`, thiếu điện trở kéo lên `10kΩ` lên `3V3`, hoặc cảm biến ngoại tuyến quá `60 giây` | `MQ-135`/`LDR` vẫn gửi bình thường nhờ `60s` LKG cache và `0.0` fallback; nạp `pio run -e 01_dht_s3 -t upload` để kiểm tra riêng `GPIO 21` (bộ đếm `ok`/`fail`) và kiểm tra nguồn `3V3`/`GND` |
| **`airRaw` luôn kẹt ở `4095`** | Ngõ ra `DO` (`GPIO 5`) đang ở mức `LOW` do biến trở LM393 đặt quá nhạy | Vặn chiết áp trên module MQ-135 cho đến khi đèn báo ngưỡng `DO` tắt ở môi trường không khí sạch |
| **`airRaw` dao động mạnh ngay sau khi cấp nguồn** | Cảm biến MQ-135 đang trong giai đoạn làm nóng (`30 giây` đầu) | Chờ hết `MQ135_WARMUP_MS = 30000` ms và theo dõi log trên Serial Monitor |
| **`lightRaw` luôn bằng `0` hoặc `4095`** | Sai thứ tự cầu phân áp LDR hoặc thiếu nối `GND` | Đấu lại đúng thứ tự `3V3 -> LDR -> GPIO 1 -> 10kΩ -> GND` |
| **Còi báo hoặc LED không phản hồi lệnh MQTT** | Sai chân `GPIO 12`/`13`, ngược cực LED, hoặc ESP32-S3 mất kết nối broker | Kiểm tra `GPIO 12` (Buzzer), `GPIO 13` + `220Ω` (LED) và xác nhận Serial báo đã subscribe `deskbuddy/node1/cmd` |
