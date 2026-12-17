# Cần sửa: còi kêu khi chỉ số vượt ngưỡng

Cảnh báo trên trang web đã có. Việc còn lại là làm còi kêu một lần khi một chỉ số vừa chuyển từ đạt sang không đạt.

## Hiện trạng

- Ngưỡng nằm trong `shared/contract.json`: `hot` khi `tempC >= 32`, `humid` khi `humidity >= 80`, `air` khi `airRaw >= 1800`, `dark` khi `lightRaw <= 400`.
- `shared/telemetry.py` (`alerts_for`) tính các mã này. `GET /api/latest` và `GET /api/alerts` trả về chúng. Trang `/` và `/alerts` đã hiện chữ.
- Còi `GPIO 12` chỉ kêu khi có lệnh MQTT. Trang `/break` gửi `{"break": true}` lúc hết 25 phút, hoặc khi bấm **Thử còi**. Cảm biến không tự bật còi.

## Việc cần làm

Trong `bridge/subscriber.py`, sau khi một bản tin telemetry đã qua `normalize` và được ghi store:

1. Lấy các mã cảnh báo của bản ghi vừa lưu bằng `alerts_for`.
2. So với các mã của bản ghi hợp lệ ngay trước đó.
3. Chỉ khi một mã **mới xuất hiện**, publish một lệnh còi lên `deskbuddy/node1/cmd`.
4. Khi chỉ số vẫn xấu ở các bản tin 5 giây tiếp theo, không publish thêm.

Lệnh dùng lại đường có sẵn. Flask đã publish kiểu này trong `backend/app.py` (`publish_command`). Subscriber hiện chỉ subscribe. Thêm một client publish tới `CONTRACT["topics"]["command"]`.

Firmware không cần biết ngưỡng. `handleCommand` trong `firmware/desk_buddy/desk_buddy.cpp` đã chạy còi khi nhận `buzzer` hoặc `break`.

## Ràng buộc

- Kêu lúc vượt ngưỡng, không kêu lại mỗi 5 giây. Ví dụ `airRaw` đứng ở 2000 trong mười bản tin chỉ được một tiếng cho mã `air`. Khi `air` tắt rồi bật lại thì được kêu lần nữa.
- `buzzer` trong firmware đang tắt nhịp `break` nếu nhịp đó đang chạy. Chọn một lệnh và ghi rõ: một nhịp `{"buzzer": true, "ms": 800}`, hoặc nhịp ba tiếng `{"break": true}`. Không gửi cả hai cho cùng một mã.
- Ba mươi giây làm nóng MQ-135 (`MQ135_WARMUP_MS`) vẫn publish `airRaw`. Trong khoảng đó có thể vượt 1800. Đừng để khoảng làm nóng gây kêu oan, hoặc ghi trong ghi chú demo là còi có thể kêu lúc đầu dò chưa nóng xong.
- DHT11 hỏng thì firmware gửi `tempC = 0.0` và `humidity = 0.0`. Hai giá trị này không vượt ngưỡng nóng và ẩm. `lightRaw` bằng 0 vẫn là cảnh báo tối.
- Một node, topic giữ nguyên: `deskbuddy/node1/telemetry` và `deskbuddy/node1/cmd`. Không thêm trường JSON mới. Không chuyển việc so ngưỡng vào firmware.
- `bridge/simulate.py` publish cùng topic telemetry. Subscriber sẽ kêu cả khi chạy mô phỏng. Tắt `simulate.py` trước khi ESP32 publish.

## Kiểm tra

- `pytest shared/test_flow.py` vẫn qua. Thêm một kiểm tra: cùng một mã kéo dài nhiều bản tin chỉ tạo một lệnh. Mã biến mất rồi quay lại thì tạo lệnh mới.
- Bốn ngưỡng trên trang `/` không đổi.
- Hết 25 phút trên `/break` vẫn gửi `{"break": true}` và còi vẫn kêu.

# Cần sửa: mạng riêng và tài khoản broker

Slide Security trình bày hai việc này như đã xong. Code và Mosquitto chưa làm. Teammate triển khai cho khớp slide.

## 1. Giữ broker và trang web trong mạng riêng

- Flask giữ `127.0.0.1:5000`. Không bind `0.0.0.0`.
- Mosquitto nghe địa chỉ mạng nội bộ của laptop (node không gọi được `127.0.0.1`), cổng `1883`.
- Không chuyển tiếp cổng `1883` hay `5000` ra internet.

## 2. Tài khoản và quyền trên broker

- Tạo một user cho node và một user cho laptop. Mật khẩu không đưa vào git.
- ACL: node chỉ publish `deskbuddy/node1/telemetry` và chỉ subscribe `deskbuddy/node1/cmd`.
- ACL: laptop chỉ subscribe `deskbuddy/node1/telemetry` và chỉ publish `deskbuddy/node1/cmd`.
- Thêm user và mật khẩu vào chỗ kết nối MQTT của firmware, `bridge/subscriber.py`, `backend/app.py` khi publish lệnh, và `bridge/simulate.py`.

Chưa làm TLS. Node vẫn phải tới được broker trên LAN sau khi bật tài khoản.
