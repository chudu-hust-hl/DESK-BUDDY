#pragma once

// Replace these before flashing. Keep the real password out of git if you can.

#define WIFI_SSID "p203"
#define WIFI_PASSWORD "12pdg203"
#define MQTT_HOST "192.168.0.10"
#define MQTT_PORT 1883
#define NODE_ID "node1"

// ==============================================================================
// Hardware Pinout Configuration & Board Abstraction
// ==============================================================================

#if BOARD_ESP32_S3
  // ESP32-S3 Pinout Architecture:
  // - MQ-135 AO on GPIO 4 -> ADC1_CH3 (Zero Wi-Fi RF contention!)
  // - MQ-135 DO on GPIO 5 -> Digital active-LOW LM393 comparator alert
  // - LDR AO on GPIO 1    -> ADC1_CH0 (Replaces GPIO 35 to prevent octal PSRAM collision)
  // - DHT11 Data on GPIO 21 -> Replaces GPIO 27 (avoids internal SPI flash bus)
  // - Buzzer on GPIO 12   -> Replaces GPIO 25
  // - LED on GPIO 13      -> Replaces GPIO 26
  #ifndef DHTPIN
  #define DHTPIN 21
  #endif

  #ifndef MQ135_AO_PIN
  #define MQ135_AO_PIN 4
  #endif

  #ifndef MQ135_DO_PIN
  #define MQ135_DO_PIN 5
  #endif

  #ifndef MQ135_PIN
  #define MQ135_PIN MQ135_AO_PIN
  #endif

  #ifndef LDR_PIN
  #define LDR_PIN 1
  #endif

  #ifndef BUZZER_PIN
  #define BUZZER_PIN 12
  #endif

  #ifndef LED_PIN
  #define LED_PIN 13
  #endif

#else
  // Classic ESP32 (ESP32 DevKit V1 / WROOM-32) Pinout:
  #ifndef DHTPIN
  #define DHTPIN 27
  #endif

  #ifndef MQ135_PIN
  #define MQ135_PIN 4
  #endif

  #ifndef MQ135_AO_PIN
  #define MQ135_AO_PIN 4
  #endif

  #ifndef MQ135_DO_PIN
  #define MQ135_DO_PIN 4
  #endif

  #ifndef LDR_PIN
  #define LDR_PIN 35
  #endif

  #ifndef BUZZER_PIN
  #define BUZZER_PIN 25
  #endif

  #ifndef LED_PIN
  #define LED_PIN 26
  #endif
#endif

#ifndef DHTTYPE
#define DHTTYPE DHT11
#endif

// MQ-135 sensor warmup period (30 seconds for initial heater stabilization)
#ifndef MQ135_WARMUP_MS
#define MQ135_WARMUP_MS 30000
#endif

// DHT11 acquisition, validation, LKG cache, and fallback configuration
#ifndef DHT_SAMPLE_MS
#define DHT_SAMPLE_MS 2500
#endif

#ifndef DHT_BOOT_MAX_RETRIES
#define DHT_BOOT_MAX_RETRIES 3
#endif

#ifndef DHT_BOOT_RETRY_DELAY_MS
#define DHT_BOOT_RETRY_DELAY_MS 1200
#endif

#ifndef DHT_CACHE_MAX_AGE_MS
#define DHT_CACHE_MAX_AGE_MS 60000
#endif

#ifndef DHT_TEMP_MIN_C
#define DHT_TEMP_MIN_C 0.0f
#endif

#ifndef DHT_TEMP_MAX_C
#define DHT_TEMP_MAX_C 50.0f
#endif

#ifndef DHT_HUM_MIN_PCT
#define DHT_HUM_MIN_PCT 5.0f
#endif

#ifndef DHT_HUM_MAX_PCT
#define DHT_HUM_MAX_PCT 100.0f
#endif

#ifndef DHT_FALLBACK_TEMP_C
#define DHT_FALLBACK_TEMP_C 0.0f
#endif

#ifndef DHT_FALLBACK_HUM_PCT
#define DHT_FALLBACK_HUM_PCT 0.0f
#endif
