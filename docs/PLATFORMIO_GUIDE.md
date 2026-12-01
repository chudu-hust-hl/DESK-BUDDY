# Hướng dẫn Kỹ thuật & Thực thi Firmware với Antigravity IDE / VS Code và PlatformIO

Tài liệu này cung cấp:
1. **Chi tiết các thay đổi kiến trúc phần cứng & firmware** liên quan đến việc di dời chân DHT11 sang GPIO 27 và tích hợp cảm biến MQ-135 trên GPIO 4 (hỗ trợ cả 2 chế độ Analog AO và Digital DO).
2. **Hướng dẫn từng bước thực thi** biên dịch, nạp và kiểm tra board ESP32 trên **Antigravity IDE** (hoặc Visual Studio Code) sử dụng tiện ích mở rộng **PlatformIO IDE**.

---

## Phần 1. Tổng quan các thay đổi kỹ thuật

### 1.1 Sơ đồ phân bổ chân phần cứng (Pinout Mapping)

Sau đợt refactor và tối ưu hóa hệ thống, các chân GPIO trên ESP32 DevKit được quy hoạch chính xác như sau:

| Linh kiện | Chân ESP32 | Loại Bus / Giao tiếp | Ghi chú kỹ thuật |
| :--- | :--- | :--- | :--- |
| **DHT11** (Nhiệt độ / Độ ẩm) | **GPIO 27** | Digital Bus | Chuyển từ GPIO 4 sang GPIO 27. Điện trở pull-up 10kΩ lên nguồn 3V3. An toàn, không bị ảnh hưởng bởi RF. |
| **MQ-135** (Chất lượng khí) | **GPIO 4** | ADC2_CH0 / Digital DO | Hỗ trợ 2 chế độ: Đọc Analog AO hoặc đọc Digital DO qua bộ so sánh LM393 tích cực mức thấp (LOW khi ô nhiễm). |
| **LDR** (Quang trở) | **GPIO 35** | ADC1_CH7 | Cầu phân áp: `3V3 – LDR – GPIO 35 – 10kΩ – GND`. Thuộc ADC1, đọc độc lập 100% khi Wi-Fi hoạt động. |
| **Buzzer** (Còi báo) | **GPIO 25** | Digital Output | Còi chủ động (Active Buzzer), kích mức HIGH để phát âm thanh. |
| **LED** (Đèn trạng thái) | **GPIO 26** | Digital Output | Nối qua điện trở hạn dòng 220Ω xuống GND. |

### 1.2 Phân tích vấn đề tranh chấp phần cứng: ESP32 ADC2 vs Wi-Fi

- **Nguyên nhân cốt lõi**: Khối chuyển đổi tương tự - số thứ 2 (ADC2) trên chip ESP32 dùng chung tài nguyên phần cứng với bộ điều khiển vô tuyến Wi-Fi (`phy`). Khi Wi-Fi được kích hoạt và truyền/nhận dữ liệu, driver Wi-Fi của ESP-IDF sẽ chiếm dụng ADC2, khiến các hàm `analogRead()` trên các chân thuộc ADC2 (như GPIO 0, 2, 4, 12-15, 25-27) trả về lỗi hoặc giá trị sai lệch.
- **Giải pháp 2 chế độ cho MQ-135 (GPIO 4)**:
  1. **Chế độ AO (Analog Output)**: Thích hợp kiểm tra offline (chưa bật Wi-Fi). Khi bật Wi-Fi, firmware áp dụng cơ chế fallback: nếu đọc analog bị lỗi hoặc tranh chấp, node sẽ giữ giá trị hợp lệ gần nhất (`lastAirRaw`).
  2. **Chế độ DO (Digital Comparator Output - Khuyên dùng khi chạy IoT)**:
     - Chân DO trên module MQ-135 được nối với bộ so sánh điện áp LM393 và chiết áp tinh chỉnh độ nhạy trên module.
     - Khi nồng độ khí vượt ngưỡng cài đặt trên biến trở, chân DO kéo xuống mức **LOW (0)** (active-LOW).
     - Firmware cấu hình GPIO 4 ở chế độ Digital Input (`pinMode(4, INPUT)`). Khi DO = LOW, ánh xạ thành `airRaw = 4095` (kích hoạt cảnh báo vượt ngưỡng trên hệ thống `airHighRaw: 1800`). Khi DO = HIGH (bình thường), ánh xạ thành `airRaw = 0`.
     - **Ưu điểm vượt trội**: Đọc digital trên GPIO 4 hoàn toàn độc lập, không dùng mạch ADC2, triệt tiêu 100% xung đột với Wi-Fi.

### 1.3 Cập nhật phần mềm, Simulator & Hợp đồng dữ liệu

1. **Firmware kiểm tra lát cắt 2**: Bổ sung file `firmware/02_mq135_gpio4/02_mq135_gpio4.ino` cho phép kỹ sư test độc lập cảm biến MQ-135 tại bàn thí nghiệm (đọc song song cả giá trị analog điện áp và trạng thái logic digital DO) trước khi nối mạng.
2. **Firmware chính (`firmware/desk_buddy/desk_buddy.ino`)**:
   - Thêm cờ biên dịch `MQ135_DIGITAL_MODE`. Mặc định = `0` (Analog AO); đặt `= 1` để chuyển sang chế độ Digital DO.
   - Tối ưu hóa hàm `readAirQuality()` tự động xử lý fallback tranh chấp Wi-Fi.
3. **Bộ giả lập Bridge (`bridge/simulate.py`)**:
   - Thêm cờ `--gas-alert` / `--digital-air`: Giả lập trạng thái kích hoạt mức logic của cảm biến MQ-135 (trả về `airRaw = 4095`).
   - Thêm cờ `--digital-clean`: Giả lập trạng thái không khí sạch ở chế độ digital (`airRaw = 0`).
   - Tự động bắt lỗi kết nối MQTT broker khi chạy kiểm thử offline.
4. **Hợp đồng dữ liệu & Kiểm thử tự động (`shared/contract.json` & `shared/test_flow.py`)**:
   - Bổ sung định nghĩa chân `mq135` và `mq135Ao` trong hợp đồng.
   - Bộ test tự động kiểm tra đủ 6 test suite bao gồm cấu hình chân, ngưỡng cảnh báo, REST API, lưu trữ và giả lập bridge.

---

## Phần 2. Hướng dẫn thực thi với Antigravity IDE / VS Code & PlatformIO

Thay vì sử dụng Arduino IDE truyền thống (dễ thiếu thư viện và khó quản lý cấu hình), dự án đã tích hợp sẵn file cấu hình chuẩn **`platformio.ini`** ở thư mục gốc.

> **Dành cho người dùng Antigravity IDE:**
> Antigravity IDE được xây dựng trên nền tảng mã nguồn mở của VS Code (Code-OSS). Do đó, toàn bộ hệ sinh thái Extension, cấu hình `platformio.ini`, phím tắt (`Cmd + Shift + X`, `Cmd + Shift + P`) và Terminal tích hợp đều tương thích 100%.

### 2.1 Chuẩn bị môi trường trên Antigravity IDE

1. **Cài đặt tiện ích mở rộng PlatformIO IDE trong Antigravity**:
   - Trong Antigravity IDE, nhấn tổ hợp phím `Cmd + Shift + X` (macOS) hoặc `Ctrl + Shift + X` (Windows/Linux) để mở bảng **Extensions** ở thanh bên trái.
   - Gõ tìm kiếm `PlatformIO IDE`.
   - Nhấn **Install**. Antigravity IDE sẽ tự động cài đặt extension và thiết lập PlatformIO Core (`pio`) ngầm (thường lưu tại `~/.platformio/penv/bin/pio`).
   - Sau khi cài xong, reload lại cửa sổ nếu Antigravity hiển thị thông báo yêu cầu Restart/Reload.

2. **Cách dự phòng / Dùng Terminal tích hợp của Antigravity (Rất nhanh & ổn định)**:
   - Nếu bạn muốn dùng trực tiếp lệnh trong cửa sổ Terminal dưới đáy của Antigravity IDE (`Ctrl + \``):
     ```bash
     pip3 install -U platformio
     ```
   - Lệnh này cài đặt công cụ dòng lệnh `pio` trực tiếp vào môi trường Python máy của bạn.

3. **Cài đặt Driver USB-to-UART cho ESP32**:
   - Tùy loại chip nạp trên board ESP32 của bạn:
     - Chip **CP2102 / CP2104**: Tải driver [Silicon Labs CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers).
     - Chip **CH340 / CH341**: Tải driver [WCH CH340](http://www.wch-ic.com/downloads/CH341SER_ZIP.html).

---

### 2.2 Cấu trúc file cấu hình `platformio.ini`

File `platformio.ini` tại thư mục gốc quản lý toàn bộ board, framework, tốc độ nạp, thư viện phụ thuộc và định nghĩa 4 môi trường biên dịch:

```ini
[platformio]
default_envs = desk_buddy
src_dir = firmware

[env]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
upload_speed = 921600
lib_deps =
    adafruit/DHT sensor library@^1.4.6
    adafruit/Adafruit Unified Sensor@^1.1.14
    knolleary/PubSubClient@^2.8

; Môi trường 1: Kiểm tra riêng DHT11 trên GPIO 27
[env:01_dht_serial]
build_src_filter = -<*> +<01_dht_serial/*>

; Môi trường 2: Kiểm tra riêng MQ-135 trên GPIO 4 (cả AO và DO)
[env:02_mq135_gpio4]
build_src_filter = -<*> +<02_mq135_gpio4/*>

; Môi trường 3: Full firmware Node Desk Buddy (Chế độ Analog AO)
[env:desk_buddy]
build_src_filter = -<*> +<desk_buddy/*>

; Môi trường 4: Full firmware Node Desk Buddy (Chế độ Digital DO)
[env:desk_buddy_digital]
build_src_filter = -<*> +<desk_buddy/*>
build_flags = -D MQ135_DIGITAL_MODE=1
```

---

### 2.3 Quy trình thực hiện chi tiết trên VS Code

#### Bước 1: Mở thư mục dự án
1. Mở VS Code.
2. Chọn menu **File** -> **Open Folder...** (hoặc `Cmd + O` trên macOS / `Ctrl + K Ctrl + O` trên Windows).
3. Trỏ tới thư mục `DESK-BUDDY`.
4. PlatformIO sẽ tự động phát hiện file `platformio.ini` và kích hoạt biểu tượng con kiến (Alien Icon) trên thanh công cụ bên trái (Activity Bar).

#### Bước 2: Cấu hình thông tin mạng Wi-Fi và MQTT
Trước khi nạp firmware hoàn chỉnh, mở file **`firmware/desk_buddy/config.h`** và chỉnh sửa thông số:
```cpp
#define WIFI_SSID "Ten_Wifi_Cua_Ban"
#define WIFI_PASSWORD "Mat_Khau_Wifi"
#define MQTT_HOST "192.168.1.X"      // Địa chỉ IP của máy tính chạy Mosquitto Broker
#define MQTT_PORT 1883
#define NODE_ID "node1"
```

#### Bước 3: Chọn môi trường biên dịch (Environment Selection)
Dưới đáy màn hình VS Code (Status Bar màu xanh/tím), bạn sẽ thấy mục chọn môi trường:
- Click vào chữ `env:desk_buddy` trên thanh Status Bar.
- Một menu danh sách môi trường sẽ hiện ra ở đầu màn hình:
  - `env:01_dht_serial`: Dùng khi chỉ cắm DHT11 để kiểm tra nhiệt độ/độ ẩm.
  - `env:02_mq135_gpio4`: Dùng khi cắm MQ-135 để cân chỉnh biến trở và kiểm tra chân GPIO 4.
  - `env:desk_buddy`: Firmware đầy đủ (chế độ Analog AO).
  - `env:desk_buddy_digital`: Firmware đầy đủ (chế độ Digital DO - chống tranh chấp Wi-Fi).
- Chọn môi trường bạn muốn làm việc.

![PlatformIO Toolbar](https://docs.platformio.org/en/latest/_images/platformio-ide-vscode-status-bar.png)

#### Bước 4: Thao tác Biên dịch (Build), Nạp (Upload) & Giám sát (Monitor)

Bạn có thể thao tác nhanh bằng các biểu tượng trên **Status Bar** ở cạnh dưới màn hình:
1. **✓ (Build / Checkmark)**: Biên dịch mã nguồn và kiểm tra lỗi cú pháp mà không cần cắm board.
2. **→ (Upload / Arrow)**: Nạp chương trình vào ESP32 qua cổng USB.
3. **🔌 (Serial Monitor / Plug)**: Mở cửa sổ Serial Monitor để xem log gửi lên từ ESP32 với tốc độ baud `115200`.

*Cách khác: Sử dụng bảng PlatformIO Tasks:*
- Click vào biểu tượng **PlatformIO** (hình mặt người ngoài hành tinh) ở thanh bên trái.
- Mở rộng mục **Project Tasks** -> chọn môi trường tương ứng (ví dụ: `env:02_mq135_gpio4`) -> click **Build**, **Upload**, hoặc **Monitor**.

---

### 2.4 Kịch bản kiểm tra từng bước đề xuất (Test Slices)

Để đảm bảo phần cứng hoạt động ổn định và không gặp lỗi khi demo, nhóm nên tuân thủ quy trình kiểm thử 3 giai đoạn:

#### Giai đoạn 1: Kiểm tra DHT11 (Lát cắt 1)
1. Cắm chân Data của DHT11 vào **GPIO 27** (kèm trở pull-up 10k lên 3V3).
2. Trên VS Code, chọn môi trường: **`env:01_dht_serial`**.
3. Bấm **Upload** (mũi tên `→`), sau đó bấm **Monitor** (biểu tượng `🔌`).
4. **Kết quả mong đợi**: Cửa sổ Serial in định kỳ 2 giây:
   ```text
   tempC=27.4 humidity=61.0
   ```

#### Giai đoạn 2: Kiểm tra MQ-135 & Cân chỉnh độ nhạy (Lát cắt 2)
1. Cắm chân tín hiệu của MQ-135 vào **GPIO 4**:
   - Nếu cắm chân **AO**: Kiểm tra điện áp analog và chỉ số ADC raw.
   - Nếu cắm chân **DO**: Sử dụng tuốc-nơ-vít xoay biến trở màu xanh trên module MQ-135 sao cho ở điều kiện không khí phòng bình thường, đèn LED báo trạng thái tắt (DO = HIGH). Khi hà hơi hoặc đưa bật lửa lại gần, đèn sáng (DO = LOW).
2. Trên VS Code, chọn môi trường: **`env:02_mq135_gpio4`**.
3. Bấm **Upload** -> bấm **Monitor**.
4. **Kết quả mong đợi**:
   ```text
   MQ-135 [GPIO 4] -> AnalogRaw: 650 (0.52V) | DigitalState(D0): 1 [BINH THUONG]
   MQ-135 [GPIO 4] -> AnalogRaw: 2850 (2.29V) | DigitalState(D0): 0 [CANH BAO / KHI VUOT NGUONG]
   ```

#### Giai đoạn 3: Nạp Node Desk Buddy hoàn chỉnh (Lát cắt 3)
1. Kết nối toàn bộ linh kiện: DHT11 (GPIO 27), MQ-135 (GPIO 4), LDR (GPIO 35), Buzzer (GPIO 25), LED (GPIO 26).
2. Bật Mosquitto Broker trên máy tính và chạy script nhận dữ liệu: `python bridge/subscriber.py`.
3. Trên VS Code, chọn môi trường:
   - Nếu dùng chân DO của MQ-135 (khuyên dùng): chọn **`env:desk_buddy_digital`**.
   - Nếu dùng chân AO của MQ-135: chọn **`env:desk_buddy`**.
4. Bấm **Upload** -> bấm **Monitor**.
5. **Kết quả mong đợi**: ESP32 kết nối Wi-Fi, đồng bộ giờ NTP, kết nối MQTT broker thành công và bắt đầu gửi bản tin mỗi 5 giây lên topic `deskbuddy/node1/telemetry`:
   ```json
   {"nodeId":"node1","ts":1710000000,"tempC":27.4,"humidity":61.0,"airRaw":0,"lightRaw":1800}
   ```

---

### 2.5 Hướng dẫn sử dụng bằng lệnh Terminal (PlatformIO Core CLI)

Nếu bạn ưa thích sử dụng dòng lệnh trong VS Code Integrated Terminal (`Ctrl + \``):

```bash
# 1. Biên dịch và nạp Lát cắt 1 (DHT11)
pio run -e 01_dht_serial -t upload

# 2. Biên dịch và nạp Lát cắt 2 (MQ-135 GPIO 4)
pio run -e 02_mq135_gpio4 -t upload

# 3. Biên dịch và nạp Node hoàn chỉnh (Chế độ Digital DO)
pio run -e desk_buddy_digital -t upload

# 4. Mở Serial Monitor để theo dõi log
pio device monitor -b 115200

# 5. Dọn dẹp cache build
pio run -t clean
```

---

## Phần 3. Xử lý các sự cố thường gặp (Troubleshooting)

### 3.1 Lỗi: "A fatal error occurred: Failed to connect to ESP32: Timed out waiting for packet header"
- **Nguyên nhân**: Mạch tự động kích hoạt nạp (Auto-reset circuit qua DTR/RTS) của một số board ESP32 DevKit không kéo được chân GPIO 0 xuống LOW kịp thời khi nạp code.
- **Cách khắc phục**:
  1. Nhấn nút **Upload** trên VS Code.
  2. Khi terminal xuất hiện dòng chữ `Connecting........_____.....`, hãy **nhấn và giữ nút `BOOT`** trên board ESP32 trong 2-3 giây cho đến khi terminal hiện `Writing at 0x00010000... (%)`.
  3. Thả tay khỏi nút `BOOT` và đợi nạp hoàn tất 100%.

### 3.2 Lỗi: Không nhận cổng COM (Port not found / Permission denied)
- **Kiểm tra dây cáp USB**: Rất nhiều dây cáp micro-USB/Type-C trên thị trường chỉ có 2 lõi để sạc, không có lõi truyền dữ liệu. Hãy đảm bảo dùng cáp dữ liệu (Data cable).
- **Trên Windows**: Mở `Device Manager` kiểm tra mục `Ports (COM & LPT)`. Nếu có dấu chấm than vàng, cài driver CP210x hoặc CH340.
- **Trên macOS**: Mở Terminal kiểm tra `ls /dev/cu.usb*`. Nếu bị chặn quyền nạp, vào `System Settings -> Privacy & Security` để cấp quyền cho phụ kiện USB.
- **Trên Linux**: Cấp quyền truy cập cổng nạp bằng lệnh:
  ```bash
  sudo usermod -a -G dialout $USER
  ```
  Sau đó khởi động lại máy.

### 3.3 Chữ bị nhảy loạn trên Serial Monitor
- **Nguyên nhân**: Lệch tốc độ truyền baud rate.
- **Khắc phục**: File `platformio.ini` đã được đặt chuẩn `monitor_speed = 115200`. Đảm bảo không chỉnh sửa giá trị này vì toàn bộ mã nguồn firmware của dự án đều thiết lập `Serial.begin(115200)`.

### 3.4 ESP32 liên tục báo mất kết nối Wi-Fi hoặc broker
- ESP32 chỉ hoạt động trên băng tần **Wi-Fi 2.4 GHz**, hoàn toàn không nhận diện được Wi-Fi băng tần 5.0 GHz. Hãy phát hotspot từ điện thoại hoặc chỉnh router phát sóng 2.4 GHz riêng biệt.
- Đảm bảo máy tính chạy Mosquitto Broker và ESP32 cùng nằm trong một lớp mạng LAN (ví dụ cùng kết nối vào một trạm phát Wi-Fi).
