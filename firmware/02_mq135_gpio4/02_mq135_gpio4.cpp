#include <Arduino.h>

// MQ-135 Signal Stabilization & Noise Filtering Test (ESP32-S3 IO8)
// Ap dung thuat toan Oversampling 32 mau de triet tieu nhieu +-200 ADC.

#define MQ135_PIN 8  // Pin dang noi voi cam bien MQ-135

const int SAMPLE_COUNT = 32;

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  delay(1000);
#endif
  delay(1000);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  Serial.println();
  Serial.println("================================================================================");
  Serial.println("         MQ-135 ESP32-S3 OVERSAMPLING & FILTERING TEST (GPIO 8)                 ");
  Serial.println("================================================================================");
  Serial.println("Bo loc lay trung binh 32 mau lien tiep (moi 2ms) de triet tieu dao dong +-200.");
  Serial.println("- Filtered: Gia tri trung binh da loc sach nhieu (dung cho he thong that)");
  Serial.println("- Jitter: Do rung lac tuc thoi giua cac mau tho");
  Serial.println("--------------------------------------------------------------------------------");
}

void loop() {
  uint32_t mvSum = 0;
  long rawSum = 0;
  int rawMin = 4095;
  int rawMax = 0;

  for (int i = 0; i < SAMPLE_COUNT; i++) {
    int r = analogRead(MQ135_PIN);
    uint32_t mv = analogReadMilliVolts(MQ135_PIN);
    rawSum += r;
    mvSum += mv;
    if (r < rawMin) rawMin = r;
    if (r > rawMax) rawMax = r;
    delay(2); // Giãn cách 2ms để tụ lấy mẫu ADC nạp đầy ổn định
  }

  int rawAvg = (int)(rawSum / SAMPLE_COUNT);
  uint32_t mvAvg = mvSum / SAMPLE_COUNT;
  int jitter = (rawMax - rawMin) / 2;

  Serial.printf("MQ-135 [IO8] -> Filtered: %4d (%4dmV) | Jitter: ±%-3d | Tho: [%4d - %4d]\n",
                rawAvg, (int)mvAvg, jitter, rawMin, rawMax);

  delay(1000);
}
