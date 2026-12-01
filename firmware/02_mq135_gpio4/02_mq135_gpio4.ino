// Lát cắt 2: kiểm tra cảm biến chất lượng không khí MQ-135 trên chân GPIO 4 ra Serial.
// Chưa Wi-Fi, chưa MQTT.
// Nạp file này để kiểm tra cảm biến MQ-135 và đường tín hiệu trên GPIO 4 (ESP32 / ESP32-S3).
//
// Chế độ ESP32-S3 (BOARD_ESP32_S3=1):
// 1. Chân AO (Analog Output): đọc trên ESP32-S3 ADC1_CH3 (GPIO 4).
//    Triệt tiêu 100% hiện tượng tranh chấp kênh Wi-Fi RF (do sử dụng ADC1).
//    Hỗ trợ đọc điện áp chuẩn qua analogReadMilliVolts() với eFuse calibration.
// 2. Chân DO (Digital Output): đọc mức logic từ bộ so sánh LM393 trên GPIO 5.
//    - HIGH (1): Mức khí trong ngưỡng an toàn (sạch).
//    - LOW  (0): Ô nhiễm vượt ngưỡng đã chỉnh bằng biến trở (active-LOW trigger).
// 3. Theo dõi thời gian sấy cảm biến (warmup 30s) trước khi đo ổn định.
//
// Chế độ Classic ESP32 (mặc định):
// - GPIO 4 thuộc ADC2_CH0 (hoặc DO). Chế độ offline không bật Wi-Fi nên ADC2 đọc ổn định.

#include <Arduino.h>

#if BOARD_ESP32_S3
#define MQ135_AO_PIN 4  // ADC1_CH3 (Zero Wi-Fi RF contention)
#define MQ135_DO_PIN 5  // Digital active-LOW LM393 comparator threshold
#define MQ135_PIN MQ135_AO_PIN
#else
#define MQ135_PIN 4
#define MQ135_AO_PIN 4
#define MQ135_DO_PIN 4
#endif

const unsigned long MQ135_WARMUP_MS = 30000;
unsigned long bootTime = 0;

void setup() {
  Serial.begin(115200);
#if BOARD_ESP32_S3 && ARDUINO_USB_CDC_ON_BOOT
  delay(1000); // Allow USB CDC to initialize on ESP32-S3
#endif
  delay(1000);
  bootTime = millis();

#if BOARD_ESP32_S3
  pinMode(MQ135_AO_PIN, INPUT);
  pinMode(MQ135_DO_PIN, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(MQ135_AO_PIN, ADC_11db);

  Serial.println("==================================================");
  Serial.println("   DESK BUDDY - MQ-135 ESP32-S3 VERIFICATION     ");
  Serial.println("==================================================");
  Serial.println("Hardware: ESP32-S3 (ADC1_CH3 on GPIO 4, DO on GPIO 5)");
  Serial.println("Feature: ZERO Wi-Fi contention (ADC1 used!)");
  Serial.println("Calibration: analogReadMilliVolts factory eFuse");
  Serial.println("Dual-mode: AO Analog + DO LM393 Active-LOW Comparator");
  Serial.println("Warmup period: 30 seconds stabilization tracker");
  Serial.println("--------------------------------------------------");
#else
  // Cấu hình chân GPIO 4 làm input
  pinMode(MQ135_PIN, INPUT);

  // Cấu hình ADC cho đọc analog (độ phân giải 12-bit: 0 - 4095, suy hao 11dB cho dải đo ~0 - 3.3V)
  analogReadResolution(12);
  analogSetPinAttenuation(MQ135_PIN, ADC_11db);

  Serial.println("==================================================");
  Serial.println("   DESK BUDDY - MQ-135 GPIO 4 VERIFICATION TEST   ");
  Serial.println("==================================================");
  Serial.println("Mo ta: Kiem tra tin hieu cam bien MQ-135 tai GPIO 4.");
  Serial.println("Che do ho tro: Analog (AO) va Digital Threshold (DO).");
  Serial.println("Luu y: ESP32 GPIO 4 thuoc ADC2. Che do offline doc ADC on dinh.");
  Serial.println("Cho 2 giay de cam bien on dinh truoc khi doc mau dau tien...");
  Serial.println("--------------------------------------------------");
#endif
  delay(2000);
}

void loop() {
  unsigned long now = millis();
  unsigned long elapsed = now - bootTime;
  bool isWarmingUp = (elapsed < MQ135_WARMUP_MS);

#if BOARD_ESP32_S3
  int analogVal = analogRead(MQ135_AO_PIN);
  uint32_t milliVolts = analogReadMilliVolts(MQ135_AO_PIN);
  float voltage = milliVolts / 1000.0f;
  int digitalVal = digitalRead(MQ135_DO_PIN);

  Serial.print("MQ-135 [S3 GPIO4/5] -> ");
  if (isWarmingUp) {
    Serial.print("[WARMUP ");
    Serial.print((MQ135_WARMUP_MS - elapsed) / 1000);
    Serial.print("s] ");
  } else {
    Serial.print("[READY] ");
  }
  Serial.print("AnalogRaw: ");
  Serial.print(analogVal);
  Serial.print(" | Calibrated: ");
  Serial.print(milliVolts);
  Serial.print("mV (");
  Serial.print(voltage, 3);
  Serial.print("V) | DO(GPIO5): ");
  Serial.print(digitalVal);
  if (digitalVal == LOW) {
    Serial.print(" [CANH BAO / KHI VUOT NGUONG - ACTIVE LOW]");
  } else {
    Serial.print(" [BINH THUONG]");
  }
  Serial.println();
#else
  // Đọc tín hiệu Analog từ chân AO
  int analogVal = analogRead(MQ135_PIN);
  float voltage = (analogVal / 4095.0f) * 3.3f;

  // Đọc tín hiệu Digital từ chân DO (nếu cắm DO)
  int digitalVal = digitalRead(MQ135_PIN);

  Serial.print("MQ-135 [GPIO 4] -> ");
  Serial.print("AnalogRaw: ");
  Serial.print(analogVal);
  Serial.print(" (");
  Serial.print(voltage, 2);
  Serial.print("V) | DigitalState(D0): ");
  Serial.print(digitalVal);
  if (digitalVal == LOW) {
    Serial.print(" [CANH BAO / KHI VUOT NGUONG]");
  } else {
    Serial.print(" [BINH THUONG]");
  }
  Serial.println();
#endif

  delay(2000);
}
