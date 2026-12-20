# Dàn ý thuyết trình Desk Buddy (bản cuối kỳ)

Dàn ý này bám theo 12 slide trong [final-presentation.tex](./final-presentation.tex) và 6 phần kiến thức của học phần IT4735 "IoT và ứng dụng". Mọi con số đều lấy từ code hiện tại. Nếu sửa code hoặc slide, hãy sửa cả dàn ý này.

- Thời lượng đề xuất: khoảng **8 phút slide và 3 phút demo**. Nếu bị giới hạn chặt hơn, rút ngắn các slide 6–9 trước.
- Người nói được chia theo bảng phân công ở slide Team. Nhóm có thể đổi người cho từng phần.

| # | Slide | Phần lý thuyết IT4735 | Người nói | Thời gian |
|:-:|---|---|---|:-:|
| 1 | Title | | Trung Dung | 0:15 |
| 2 | Desk Buddy: an IoT application | Tổng quan IoT, lĩnh vực ứng dụng | Thanh Tung | 0:45 |
| 3 | How it runs | Luồng chạy end-to-end | Thanh Tung | 0:45 |
| 4 | Overall architecture: the IoT layer model | Kiến trúc, mô hình phân lớp | Trung Dung | 1:00 |
| 5 | Perception layer: hardware | Thành phần lớp thiết bị | Cao Phong | 0:45 |
| 6 | Communication protocols | Giao thức truyền thông | Cao Phong | 0:45 |
| 7 | The MQTT message | Giao thức truyền thông | Cao Phong | 0:30 |
| 8 | IoT data: from the sensor to the page | Thu thập, xử lý, lưu trữ, trình bày, phân tích dữ liệu | Thanh Tung | 0:45 |
| 9 | Reliability | Độ tin cậy | Cao Phong | 0:40 |
| 10 | Security and privacy | Bảo mật, quyền riêng tư | Trung Dung | 0:50 |
| — | Demo trực tiếp | Dự án nhóm | Anh Dung | 3:00 |
| 11 | Team | Dự án nhóm | Trung Dung | 0:20 |
| 12 | Thank you | | | 0:05 |

---

## Slide 1: Title (0:15)

- Chào hội đồng và giới thiệu: nhóm làm Desk Buddy cho học phần IoT và ứng dụng.
- Nói một câu về sản phẩm: một thiết bị IoT đặt trên bàn học, theo dõi môi trường quanh bàn và nhắc người dùng nghỉ giải lao.
- Báo trước cấu trúc bài: vấn đề, cách hệ thống chạy, kiến trúc theo mô hình phân lớp, giao thức, dữ liệu, độ tin cậy và bảo mật, rồi demo.

## Slide 2: Desk Buddy: an IoT application (0:45)

**Vấn đề (khối "A long session at a closed desk")**
- Khi ngồi lâu trong phòng kín, người ta khó tự nhận ra phòng đang nóng, ẩm, thiếu sáng hay không khí bí.
- Sự tập trung giảm dần mà người dùng không để ý, và rất dễ quên nghỉ giải lao.

**Dự án làm gì (khối "What this project does")**: đi lần lượt 4 vai trò của một hệ IoT.
- **Sensing:** ESP32-S3 đọc nhiệt độ, độ ẩm, chất lượng không khí và ánh sáng.
- **Connectivity:** mỗi 5 giây gửi một bản tin JSON về laptop qua MQTT.
- **Service:** trang web hiển thị số liệu trực tiếp, biểu đồ và cảnh báo.
- **Actuation:** hết một phiên tập trung 25 phút, thiết bị trên bàn kêu bíp.

**Lĩnh vực ứng dụng**
- Smart office: giám sát môi trường trong nhà, kèm đồng hồ tập trung.

**Ý cần nhấn mạnh:** đây là hệ IoT có cả hai chiều. Dữ liệu đi lên (sensing) và lệnh đi xuống thiết bị thật (actuation).

**Chuyển tiếp:** "Trước khi vào kiến trúc, xem nhanh một vòng chạy của hệ thống."

## Slide 3: How it runs (0:45)

Nói theo ba khối, từ trên xuống.

1. **Up, every 5 seconds**
   - ESP32-S3 publish một JSON lên topic `deskbuddy/node1/telemetry`.
   - `subscriber.py` kiểm tra bản tin, hợp lệ thì lưu vào JSONL hoặc MongoDB.
   - React gọi Flask mỗi 3 giây để lấy số liệu mới.
2. **On the page**
   - Có 4 ngưỡng cảnh báo: nhiệt độ ≥ 32 °C, độ ẩm ≥ 80 %, `airRaw` ≥ 1800, `lightRaw` ≤ 400.
   - Cảnh báo chỉ hiện trên trang. Một giá trị xấu không làm còi kêu.
3. **Down to the buzzer**
   - Sau 25 phút tập trung, trang gửi `{"break": true}` qua Flask.
   - Flask publish lệnh lên `deskbuddy/node1/cmd`, và ESP32-S3 kêu ba tiếng bíp.

**Lưu ý khi nói:** slide này dùng tên `subscriber.py`, Flask, JSONL trước khi có sơ đồ. Khi nhắc đến, hãy nói thêm vài chữ về vai trò, ví dụ "Flask là API của laptop".

**Chuyển tiếp:** "Các thành phần vừa nhắc đến được xếp vào mô hình phân lớp như sau."

## Slide 4: Overall architecture: the IoT layer model (1:00)

Chỉ vào sơ đồ, đi **từ dưới lên**, theo đúng mô hình 4 lớp của IoT.

- **Perception (Desk):** cảm biến DHT11, MQ-135, LDR nối vào ESP32-S3. Buzzer và LED là bộ chấp hành. Lớp này vừa cảm nhận vừa tác động.
- **Network (Broker):** Mosquitto chạy trên laptop. ESP32-S3 giữ một phiên MQTT hai chiều qua Wi-Fi.
- **Service / platform (Laptop):**
  - Subscriber nhận telemetry, kiểm tra rồi ghi vào kho dữ liệu.
  - Flask đọc kho dữ liệu, và là nơi duy nhất gửi lệnh xuống broker.
- **Application (Browser):** React chỉ nói chuyện với Flask qua HTTP, không mở kết nối MQTT.

**Ý cần nhấn mạnh:**
- Các lớp được tách rời. Thiết bị không biết gì về trang web, và trang web không biết gì về MQTT.
- Đổi kho dữ liệu (JSONL hay MongoDB) hoặc đổi giao diện không phải sửa firmware.
- Mũi tên hai chiều chỉ có ở HTTP và phiên MQTT của thiết bị. Các mũi tên còn lại đều một chiều.

**Chuyển tiếp:** "Đi vào lớp dưới cùng: phần cứng."

## Slide 5: Perception layer: hardware (0:45)

Đọc theo bảng: Part, Pin, Role.

- **ESP32-S3 DevKitC-1:** có Wi-Fi, chạy MQTT, ADC 12-bit.
- **DHT11 (GPIO 21):** đo nhiệt độ và độ ẩm.
- **MQ-135 (GPIO 4 và 5):** đo chất lượng không khí.
  - Chân AO (GPIO 4) cho giá trị analog.
  - Chân DO (GPIO 5) là ngưỡng cứng từ bộ so sánh trên module. Khi kích hoạt, firmware đặt `airRaw` = 4095.
- **LDR (GPIO 1):** đo mức sáng qua mạch chia áp. Bàn càng sáng thì giá trị càng cao.
- **Buzzer và LED (GPIO 12, 13):** kêu bíp khi đến giờ nghỉ, và đèn trạng thái.

**Ý cần nhấn mạnh:** cả hai chân analog (GPIO 4 và GPIO 1) đều thuộc ADC1. Trên ESP32 thì ADC2 dùng chung với Wi-Fi nên dễ đọc sai khi Wi-Fi đang truyền, còn ADC1 thì không bị ảnh hưởng.

**Nếu bị hỏi về đấu dây:**
- DHT11 có điện trở kéo lên 10 kΩ.
- LDR mắc chia áp với điện trở 10 kΩ.
- LED nối tiếp điện trở 220 Ω.
- Heater của MQ-135 cấp nguồn 5 V, còn chân AO phải giữ ≤ 3,3 V.
- Chi tiết đầy đủ ở [en/02-hardware-and-platformio.md](./en/02-hardware-and-platformio.md).

## Slide 6: Communication protocols (0:45)

Đi theo bảng, từ cảm biến lên đến trình duyệt.

- **Single-wire, ADC:** DHT11 dùng một đường dữ liệu riêng. MQ-135 và LDR đọc qua ADC1 12-bit.
- **Wi-Fi:** thiết bị vào mạng Wi-Fi của phòng lab.
- **MQTT:** mô hình publish/subscribe qua TCP cổng 1883, một topic đi lên và một topic đi xuống.
- **HTTP, REST:** trình duyệt gọi Flask qua 4 endpoint `/api/latest`, `/api/history`, `/api/alerts`, `/api/commands`.
- **NTP:** thiết bị lấy giờ Unix để gắn vào trường `ts`.

**Lý do chọn MQTT cho thiết bị (nói miệng, slide không ghi):**
- Header nhỏ, chỉ cần giữ một phiên kết nối.
- Broker tách người gửi khỏi người nhận.
- Có sẵn chiều đi xuống để gửi lệnh, nên không cần mở thêm server trên ESP32.
- So sánh: HTTP phải mở kết nối cho mỗi lần gửi, còn CoAP chạy trên UDP và cần thêm công sức xử lý độ tin cậy.

## Slide 7: The MQTT message (0:30)

- Cứ 5 giây, ESP32-S3 gửi một JSON lên `deskbuddy/node1/telemetry`.
- Đọc nhanh 6 trường: `nodeId`, `ts`, `tempC`, `humidity`, `airRaw`, `lightRaw`.
- `airRaw` và `lightRaw` là giá trị ADC thô từ 0 đến 4095, không phải ppm hay lux. `airRaw` càng cao thì không khí càng xấu, `lightRaw` càng cao thì bàn càng sáng.
- Chiều đi xuống dùng topic `deskbuddy/node1/cmd`, với các trường `buzzer`, `led`, `break`, `ms`.
- Hai bên thống nhất định dạng qua một hợp đồng dữ liệu chung: [shared/contract.json](../shared/contract.json).

## Slide 8: IoT data: from the sensor to the page (0:45)

Đi qua 5 bước của chuỗi xử lý dữ liệu IoT.

1. **Collect:** thiết bị đọc DHT11, MQ-135, LDR và gửi một JSON mỗi 5 giây.
2. **Process:** kiểm tra khoảng giá trị ở hai nơi.
   - Trên thiết bị: DHT11 chỉ nhận 0–50 °C và 20–90 % RH.
   - Ở bridge: kiểm tra đủ 6 trường, đúng kiểu và đúng khoảng. Bản tin sai bị bỏ.
3. **Store:** mặc định lưu JSONL, giữ 2.000 bản ghi gần nhất. Nếu có `MONGO_URI` thì dùng MongoDB, có index trên `ts`.
4. **Present:** dashboard React có 4 ô số liệu trực tiếp và biểu đồ đường Nivo.
5. **Analyse:** so ngưỡng với bản ghi mới nhất. `/api/alerts` quét 100 bản ghi gần nhất và trả về tối đa 30 lần vượt ngưỡng.

**Nói trung thực:** phần phân tích hiện mới dừng ở cảnh báo theo ngưỡng. Hướng phát triển là trung bình theo giờ, xu hướng theo ngày và phát hiện bất thường.

## Slide 9: Reliability (0:40)

- **Wi-Fi và MQTT tự kết nối lại:** mỗi vòng `loop()` đều kiểm tra kết nối.
- **DHT11 đọc lỗi:**
  - Lúc khởi động, thử lại 3 lần.
  - Sau đó, nếu đọc lỗi thì giữ giá trị hợp lệ gần nhất trong 60 giây.
  - Nhờ vậy dữ liệu không khí và ánh sáng vẫn được gửi đều.
- **Chân analog nằm trên ADC1:** không bị Wi-Fi làm sai số đọc.
- **Không có MongoDB thì dùng JSONL:** demo vẫn chạy được khi mất mạng.

**Có thể nói thêm:**
- Còi kêu theo kiểu không chặn (non-blocking, dựa trên `millis()`), nên trong lúc còi kêu thiết bị vẫn gửi dữ liệu.
- Có bộ mô phỏng `bridge/simulate.py` và 6 nhóm test pytest để kiểm tra luồng dữ liệu khi không có phần cứng.

## Slide 10: Security and privacy (0:50)

1. **Rủi ro trên Wi-Fi của lab**
   - Broker nhận mọi client trong mạng Wi-Fi mà không cần đăng nhập.
   - Vì vậy ai dùng chung Wi-Fi cũng đọc được số liệu, hoặc gửi lệnh làm còi kêu.
   - Về quyền riêng tư: số liệu môi trường gián tiếp cho biết lúc nào có người ngồi ở bàn.
2. **Những gì đã làm**
   - Flask chỉ lắng nghe trên laptop, ở địa chỉ `127.0.0.1`, nên máy khác không gọi được API.
   - Flask chỉ nhận các trường lệnh đã biết. Thời lượng `ms` bị giới hạn trong 100–10000.
   - Dữ liệu được kiểm tra trước khi lưu.
3. **Hướng tiếp theo**
   - Bật đăng nhập MQTT kèm ACL: thiết bị chỉ được publish telemetry và chỉ đọc lệnh của chính nó.
   - Bật TLS cho broker (cổng 8883).

**Thái độ khi trình bày:** nói thẳng rằng đây là cấu hình cho môi trường lab, không giấu điểm yếu. Hội đồng thường đánh giá cao việc nhóm tự nhận diện rủi ro.

**Chuyển sang demo:** "Giờ xin mời xem hệ thống chạy thật."

## Demo trực tiếp (3:00)

Do Anh Dung điều khiển máy. Chi tiết xem kịch bản trong [vi/03-demo-and-operations-runbook.md](./vi/03-demo-and-operations-runbook.md).

| Thời gian | Thao tác | Kết quả cần chỉ cho hội đồng |
|:-:|---|---|
| 0:00–0:45 | Mở trang `/` ở `http://localhost:3000` | 4 ô số liệu và biểu đồ tự cập nhật sau vài giây |
| 0:45–1:30 | Lấy tay che LDR | `lightRaw` giảm xuống ≤ 400 và cảnh báo tối xuất hiện trên `/` và `/alerts`. Còi không kêu |
| 1:30–2:30 | Vào trang `/break` và gửi lệnh break | Flask publish lên `deskbuddy/node1/cmd`, ESP32-S3 kêu 3 tiếng bíp, biểu đồ vẫn tiếp tục cập nhật |
| 2:30–3:00 | Mở cửa sổ terminal của `subscriber.py` | Từng JSON nhận được hiện ra, bản tin sai bị ghi `rejected` |

Nếu không tiện bấm trên trang, có thể gửi lệnh break bằng:

```bash
curl -X POST http://127.0.0.1:5000/api/commands \
  -H "Content-Type: application/json" -d '{"break": true}'
```

**Phương án dự phòng:** nếu phần cứng hoặc Wi-Fi lỗi, chạy `python -m bridge.simulate` để đẩy dữ liệu mô phỏng. Dashboard và luồng cảnh báo vẫn chạy y hệt.

## Slide 11: Team (0:20)

- Đọc nhanh phân công:
  - Cao Phong: thiết bị và firmware.
  - Thanh Tung: ý tưởng, thiết kế, subscriber và lưu trữ.
  - Trung Dung: Flask API, slide và báo cáo.
  - Anh Dung: giao diện React.
- Nhắc link repo và cách nhóm làm việc: Git và pull request, tài liệu song ngữ, ghi lại quyết định kiến trúc (ADR).

## Slide 12: Thank you (0:05)

- Cảm ơn hội đồng và mời đặt câu hỏi.

---

## Chuẩn bị hỏi đáp

| Câu hỏi có thể gặp | Hướng trả lời |
|---|---|
| Vì sao dùng MQTT mà không dùng HTTP trên thiết bị? | Header nhỏ, chỉ giữ một phiên kết nối, broker tách người gửi và người nhận, và có sẵn chiều đi xuống cho lệnh. HTTP phải mở kết nối cho mỗi lần gửi và cần cơ chế riêng để thiết bị nhận lệnh. |
| Vì sao `airRaw` không có đơn vị ppm? | MQ-135 nhạy với nhiều loại khí cùng lúc. Muốn đổi ra ppm phải hiệu chuẩn trong buồng khí chuẩn và bù nhiệt độ, độ ẩm. Dự án dùng giá trị ADC tương đối để theo dõi xu hướng, kèm ngưỡng cứng DO. |
| Khi còi kêu thì thiết bị có bị treo không? | Không. Còi chạy theo máy trạng thái dựa trên `millis()` nên không chặn vòng lặp. `mqtt.loop()` và chu kỳ gửi 5 giây vẫn chạy bình thường. |
| DHT11 hỏng thì sao? | Giữ giá trị hợp lệ gần nhất trong 60 giây, sau đó gửi `0.0` để không làm mất dữ liệu không khí và ánh sáng. **Hạn chế cần thừa nhận:** bridge vẫn chấp nhận `0.0`, nên biểu đồ sẽ tụt về 0. Cách sửa là gửi `null` hoặc để bridge loại bỏ giá trị này. |
| Không có Internet thì timestamp lấy từ đâu? | NTP dùng `pool.ntp.org`, nên cần Internet. Nếu không đồng bộ được, `ts` là số giây kể từ lúc thiết bị khởi động. Vì vậy nên demo bằng mạng có Internet, hoặc sau này để bridge tự gắn thời gian nhận (`receivedAt` đã có sẵn trong bản ghi). |
| Mất Wi-Fi thì sao? | Thiết bị tự kết nối lại. **Hạn chế:** lúc kết nối lại, vòng lặp bị chặn tối đa khoảng 20 giây (40 lần × 500 ms). Trong thời gian đó, các bản tin không được gửi. |
| Làm sao mở rộng cho nhiều bàn? | Payload đã có `nodeId` và topic đã có tên node. Chỉ cần subscriber nghe `deskbuddy/+/telemetry` và API lọc theo `nodeId`. |
| Bảo mật thế nào nếu đưa ra ngoài lab? | Bật đăng nhập và ACL cho Mosquitto, dùng TLS (cổng 8883), API chạy qua HTTPS và có đăng nhập, và không để mật khẩu Wi-Fi trong repo. |
| Phân tích dữ liệu mới chỉ là so ngưỡng? | Đúng, đây là mức hiện tại. Hướng tiếp theo là trung bình trượt, thống kê theo giờ và ngày, và phát hiện bất thường trên dữ liệu đã lưu. |
| Vì sao dùng ESP32-S3 mà không dùng ESP32 thường? | Trên S3, các chân analog cần dùng đều nằm trên ADC1 nên không bị Wi-Fi ảnh hưởng, và tránh được các chân flash/PSRAM nội bộ. Trên ESP32 thường, MQ-135 phải nằm trên ADC2 nên bị Wi-Fi gây nhiễu. |

## Kiểm tra trước giờ thuyết trình

- [ ] Mosquitto chạy với listener trong mạng LAN, và địa chỉ IP của laptop khớp với `MQTT_HOST` trong firmware.
- [ ] Mở sẵn 3 terminal (`bridge.subscriber`, `backend.app`, terminal dự phòng cho `bridge.simulate`) và dashboard `:3000`.
- [ ] Bật ESP32-S3 trước ít nhất 30 giây để MQ-135 kịp làm nóng.
- [ ] Mạng có Internet để NTP đồng bộ giờ.
- [ ] Thử gửi một lệnh break trước khi lên trình bày.
- [ ] Mở sẵn file PDF slide ở chế độ trình chiếu.
