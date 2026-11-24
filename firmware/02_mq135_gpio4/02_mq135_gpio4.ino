// Lát cắt 2: kiểm tra cảm biến chất lượng không khí MQ-135 trên chân GPIO 4 ra Serial.
// Chưa Wi-Fi, chưa MQTT.
// Nạp file này để kiểm tra cảm biến MQ-135 và đường tín hiệu trên GPIO 4 (ESP32).
//
// Hỗ trợ cả 2 chế độ đấu nối:
// 1. Chân AO (Analog Output): đọc giá trị analog raw (0 - 4095) trên ESP32 ADC2_CH0 (GPIO 4).
//    Khi không bật Wi-Fi (offline), ADC2 đọc ổn định, không bị tranh chấp kênh Wi-Fi.
// 2. Chân DO (Digital Output): đọc mức logic từ bộ so sánh LM393 trên module.
//    - HIGH (1): Mức khí trong ngưỡng an toàn (sạch).
//    - LOW  (0): Ô nhiễm vượt ngưỡng đã chỉnh bằng biến trở (active-LOW).

#include <Arduino.h>

#define MQ135_PIN 4

void setup() {
  Serial.begin(115200);
  delay(1000);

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
  delay(2000);
}

void loop() {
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

  delay(2000);
}
