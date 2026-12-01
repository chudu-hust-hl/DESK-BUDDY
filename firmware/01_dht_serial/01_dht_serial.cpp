#include <Arduino.h>
// Lát cắt 1: Test độc lập DHT11 ra Serial (chưa Wi-Fi, chưa MQTT).
// Library: DHT sensor library by Adafruit.
// Hardware: DHT11 Data trên GPIO 21 (ESP32-S3) hoặc GPIO 27 (Classic ESP32), 3.3V pull-up.

#include "DHT.h"

#if BOARD_ESP32_S3
  #define DHTPIN 21
#else
  #define DHTPIN 27
#endif
#define DHTTYPE DHT11

constexpr unsigned long SAMPLE_INTERVAL_MS = 2000;
constexpr float DHT_TEMP_MIN_C = 0.0f;
constexpr float DHT_TEMP_MAX_C = 50.0f;
constexpr float DHT_HUM_MIN_PCT = 20.0f;
constexpr float DHT_HUM_MAX_PCT = 90.0f;

DHT dht(DHTPIN, DHTTYPE);

/**
 * Validate DHT11 reading against NaN and datasheet physical bounds (0-50 C, 20-90 %).
 */
bool isValidDhtSample(float tempC, float humidity) {
  if (isnan(tempC) || isnan(humidity)) {
    return false;
  }
  return tempC >= DHT_TEMP_MIN_C && tempC <= DHT_TEMP_MAX_C &&
         humidity >= DHT_HUM_MIN_PCT && humidity <= DHT_HUM_MAX_PCT;
}

void setup() {
  Serial.begin(115200);
#if BOARD_ESP32_S3 && ARDUINO_USB_CDC_ON_BOOT
  delay(1000);
#endif

  dht.begin();

  Serial.println();
  Serial.println("================================================================================");
  Serial.println("                  DHT11 SERIAL DIAGNOSTIC (ESP32-S3 / GPIO 21)                  ");
  Serial.println("================================================================================");
  Serial.printf("Sensor: DHT11 | Data Pin: GPIO %d | Pull-up: 3.3V | Interval: %lu ms\n",
                DHTPIN, SAMPLE_INTERVAL_MS);
  Serial.println("Waiting for initial sensor stabilization...");
  Serial.println("--------------------------------------------------------------------------------");
  delay(2000);
}

void loop() {
  static unsigned long okCount = 0;
  static unsigned long failCount = 0;

  float humidity = dht.readHumidity();
  float tempC = dht.readTemperature();

  if (isValidDhtSample(tempC, humidity)) {
    okCount++;
    float heatIndexC = dht.computeHeatIndex(tempC, humidity, false);
    Serial.printf("DHT11 [GPIO %d] -> tempC=%.1f C | humidity=%.1f %% | heatIndexC=%.1f C | ok=%lu fail=%lu\n",
                  DHTPIN, tempC, humidity, heatIndexC, okCount, failCount);
  } else {
    failCount++;
    if (isnan(humidity) || isnan(tempC)) {
      Serial.printf("DHT11 [GPIO %d] WARN: NaN read (check 3.3V pull-up / wiring) | ok=%lu fail=%lu\n",
                    DHTPIN, okCount, failCount);
    } else {
      Serial.printf("DHT11 [GPIO %d] WARN: Out-of-range sample (tempC=%.1f C, humidity=%.1f %%) | ok=%lu fail=%lu\n",
                    DHTPIN, tempC, humidity, okCount, failCount);
    }
  }

  delay(SAMPLE_INTERVAL_MS);
}
