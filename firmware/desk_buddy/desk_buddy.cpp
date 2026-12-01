#include <Arduino.h>
// Desk Buddy node.
// Libraries: DHT sensor library (Adafruit), PubSubClient.
// Contract: shared/contract.json
//   publish deskbuddy/node1/telemetry
//   subscribe deskbuddy/node1/cmd
// Hardware Pin Architecture:
//   - ESP32-S3: DHT11=GPIO 21, MQ-135 AO=GPIO 4 (ADC1_CH3), MQ-135 DO=GPIO 5, LDR=GPIO 1 (ADC1_CH0), Buzzer=GPIO 12, LED=GPIO 13
//   - Classic ESP32: DHT11=GPIO 27, MQ-135=GPIO 4 (ADC2_CH0), LDR=GPIO 35 (ADC1_CH7), Buzzer=GPIO 25, LED=GPIO 26

#include <WiFi.h>
#include <PubSubClient.h>
#include <time.h>
#include "DHT.h"
#include "config.h"

// Set MQ135_DIGITAL_MODE to 1 if using MQ-135 D0 pin instead of AO pin on classic ESP32
#ifndef MQ135_DIGITAL_MODE
#define MQ135_DIGITAL_MODE 0
#endif

#define TELEMETRY_TOPIC "deskbuddy/node1/telemetry"
#define COMMAND_TOPIC "deskbuddy/node1/cmd"
#define PUBLISH_MS 5000

DHT dht(DHTPIN, DHTTYPE);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

unsigned long lastPublish = 0;
unsigned long buzzerUntil = 0;
bool breakActive = false;
int breakStep = 0;
unsigned long breakNext = 0;

float lastValidTempC = DHT_FALLBACK_TEMP_C;
float lastValidHumidity = DHT_FALLBACK_HUM_PCT;
unsigned long lastDhtSuccessMs = 0;
unsigned long lastDhtSampleMs = 0;
int dhtFailStreak = 0;
bool hasValidDhtSample = false;

const int BREAK_STEPS[] = {120, 100, 120, 100, 200, 150};
const int BREAK_STEP_COUNT = 6;

void serviceActuators() {
  unsigned long now = millis();
  if (breakActive) {
    if (now < breakNext) {
      return;
    }
    bool on = (breakStep % 2) == 0;
    digitalWrite(BUZZER_PIN, on ? HIGH : LOW);
    breakNext = now + BREAK_STEPS[breakStep];
    breakStep++;
    if (breakStep >= BREAK_STEP_COUNT) {
      breakActive = false;
      digitalWrite(BUZZER_PIN, LOW);
    }
    return;
  }
  if (buzzerUntil != 0 && now >= buzzerUntil) {
    digitalWrite(BUZZER_PIN, LOW);
    buzzerUntil = 0;
  }
}

void startBreak() {
  breakActive = true;
  breakStep = 0;
  breakNext = millis();
  buzzerUntil = 0;
}

int commandMs(const char* json) {
  const char* mark = strstr(json, "\"ms\"");
  if (!mark) {
    return 800;
  }
  const char* colon = strchr(mark, ':');
  if (!colon) {
    return 800;
  }
  int value = atoi(colon + 1);
  if (value < 100) {
    return 100;
  }
  if (value > 10000) {
    return 10000;
  }
  return value;
}

bool hasFlag(const char* json, const char* key, bool value) {
  char pattern[32];
  snprintf(pattern, sizeof(pattern), "\"%s\":%s", key, value ? "true" : "false");
  if (strstr(json, pattern)) {
    return true;
  }
  snprintf(pattern, sizeof(pattern), "\"%s\": %s", key, value ? "true" : "false");
  return strstr(json, pattern) != nullptr;
}

void handleCommand(const char* json) {
  Serial.print("cmd ");
  Serial.println(json);
  if (hasFlag(json, "break", true)) {
    startBreak();
    return;
  }
  if (hasFlag(json, "buzzer", true)) {
    breakActive = false;
    digitalWrite(BUZZER_PIN, HIGH);
    buzzerUntil = millis() + commandMs(json);
  } else if (hasFlag(json, "buzzer", false)) {
    breakActive = false;
    buzzerUntil = 0;
    digitalWrite(BUZZER_PIN, LOW);
  }
  if (hasFlag(json, "led", true)) {
    digitalWrite(LED_PIN, HIGH);
  } else if (hasFlag(json, "led", false)) {
    digitalWrite(LED_PIN, LOW);
  }
}

void onMqtt(char* topic, byte* payload, unsigned int length) {
  char body[192];
  if (length >= sizeof(body)) {
    length = sizeof(body) - 1;
  }
  memcpy(body, payload, length);
  body[length] = 0;
  handleCommand(body);
}

void connectWifi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }
  Serial.print("Wi-Fi ");
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 40) {
    delay(500);
    Serial.print(".");
    tries++;
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Wi-Fi failed, retry on next loop");
  }
}

void syncClock() {
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  for (int i = 0; i < 20; i++) {
    if (time(nullptr) > 1700000000) {
      Serial.println("NTP ok");
      return;
    }
    delay(250);
  }
  Serial.println("NTP not ready, ts will fall back to uptime");
}

void connectMqtt() {
  if (mqtt.connected() || WiFi.status() != WL_CONNECTED) {
    return;
  }
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMqtt);
  Serial.print("MQTT ");
  Serial.println(MQTT_HOST);
  if (mqtt.connect("deskbuddy-node1")) {
    mqtt.subscribe(COMMAND_TOPIC);
    Serial.println("MQTT connected");
  } else {
    Serial.print("MQTT failed rc=");
    Serial.println(mqtt.state());
  }
}

unsigned long currentTs() {
  time_t now = time(nullptr);
  if (now > 1700000000) {
    return (unsigned long)now;
  }
  return millis() / 1000;
}

int readAirQuality() {
#if BOARD_ESP32_S3
  // 1. Dual-mode support: DO active-LOW digital threshold on GPIO 5
  // If gas concentration exceeds LM393 comparator potentiometer threshold, immediately trigger alert
  if (digitalRead(MQ135_DO_PIN) == LOW) {
    Serial.println("[MQ-135 S3] DO threshold ALERT: active-LOW gas trigger detected!");
    return 4095;
  }

  // 2. Warmup tracking: 30-second initial stabilization period after boot
  if (millis() < MQ135_WARMUP_MS) {
    Serial.print("[MQ-135 S3] Sensor preheating/stabilizing: ");
    Serial.print((MQ135_WARMUP_MS - millis()) / 1000);
    Serial.println("s remaining");
  }

  // 3. Calibrated analog read via ADC1_CH3 on GPIO 4 (Zero Wi-Fi RF contention)
  #if defined(ARDUINO_ARCH_ESP32)
  uint32_t mv = analogReadMilliVolts(MQ135_AO_PIN);
  int raw = (int)((mv * 4095UL + 1650UL) / 3300UL);
  if (raw > 4095) raw = 4095;
  if (raw < 0) raw = 0;
  return raw;
  #else
  return analogRead(MQ135_AO_PIN);
  #endif

#else
  // Classic ESP32 backward-compatible fallback
  #if MQ135_DIGITAL_MODE
  // D0 active-low comparator output: LOW (0) indicates gas pollution threshold exceeded
  return (digitalRead(MQ135_PIN) == LOW) ? 4095 : 0;
  #else
  static int lastAirRaw = 0;
  int raw = analogRead(MQ135_PIN);
  if (raw >= 0) {
    lastAirRaw = raw;
    return raw;
  }
  // ADC2 contention fallback when Wi-Fi driver occupies ADC2:
  // If digital pin is pulled LOW, report alert (4095); otherwise retain last valid reading
  return (digitalRead(MQ135_PIN) == LOW) ? 4095 : lastAirRaw;
  #endif
#endif
}

bool isValidDhtSample(float tempC, float humidity) {
  return !isnan(tempC) && !isnan(humidity) &&
         tempC >= DHT_TEMP_MIN_C && tempC <= DHT_TEMP_MAX_C &&
         humidity >= DHT_HUM_MIN_PCT && humidity <= DHT_HUM_MAX_PCT;
}

bool readAndUpdateDht(bool forceRead) {
  float humidity = dht.readHumidity(forceRead);
  float tempC = dht.readTemperature(false, forceRead);
  if (isValidDhtSample(tempC, humidity)) {
    lastValidTempC = tempC;
    lastValidHumidity = humidity;
    lastDhtSuccessMs = millis();
    hasValidDhtSample = true;
    dhtFailStreak = 0;
    return true;
  }
  dhtFailStreak++;
  Serial.print("[DHT11] ");
  Serial.print((isnan(tempC) || isnan(humidity)) ? "Read failed (NaN)" : "Out-of-range sample");
  Serial.print(", streak=");
  Serial.println(dhtFailStreak);
  return false;
}

void primeDhtSensor() {
  for (int attempt = 1; attempt <= DHT_BOOT_MAX_RETRIES; attempt++) {
    if (readAndUpdateDht(true)) {
      lastDhtSampleMs = millis();
      Serial.print("[DHT11] Boot prime OK on attempt ");
      Serial.println(attempt);
      return;
    }
    if (attempt < DHT_BOOT_MAX_RETRIES) {
      delay(DHT_BOOT_RETRY_DELAY_MS);
    }
  }
  lastDhtSampleMs = millis();
  Serial.println("[DHT11] Boot prime exhausted; continuing with fallback until sensor recovers");
}

void serviceDht() {
  unsigned long now = millis();
  if (now - lastDhtSampleMs < DHT_SAMPLE_MS) {
    return;
  }
  lastDhtSampleMs = now;
  readAndUpdateDht(false);
}

void resolveDhtTelemetry(float& tempC, float& humidity) {
  unsigned long ageMs = millis() - lastDhtSuccessMs;
  if (hasValidDhtSample && ageMs <= DHT_CACHE_MAX_AGE_MS) {
    tempC = lastValidTempC;
    humidity = lastValidHumidity;
    if (dhtFailStreak > 0) {
      Serial.print("[DHT11] Using LKG cache, ageMs=");
      Serial.println(ageMs);
    }
    return;
  }
  Serial.println("[DHT11] offline/stale, using 0.0 fallback");
  tempC = DHT_FALLBACK_TEMP_C;
  humidity = DHT_FALLBACK_HUM_PCT;
}

void publishTelemetry() {
  int airRaw = readAirQuality();
  int lightRaw = analogRead(LDR_PIN);
  float tempC = DHT_FALLBACK_TEMP_C;
  float humidity = DHT_FALLBACK_HUM_PCT;
  resolveDhtTelemetry(tempC, humidity);

  Serial.print("airRaw=");
  Serial.print(airRaw);
#if BOARD_ESP32_S3
  #if defined(ARDUINO_ARCH_ESP32)
  Serial.print(" (");
  Serial.print(analogReadMilliVolts(MQ135_AO_PIN));
  Serial.print(" mV)");
  #endif
#endif
  Serial.print(" lightRaw=");
  Serial.println(lightRaw);

  Serial.print("tempC=");
  Serial.print(tempC, 1);
  Serial.print(" humidity=");
  Serial.println(humidity, 1);

  char body[192];
  snprintf(
    body,
    sizeof(body),
    "{\"nodeId\":\"%s\",\"ts\":%lu,\"tempC\":%.1f,\"humidity\":%.1f,\"airRaw\":%d,\"lightRaw\":%d}",
    NODE_ID,
    currentTs(),
    tempC,
    humidity,
    airRaw,
    lightRaw
  );
  Serial.println(body);
  if (!mqtt.connected()) {
    return;
  }
  mqtt.publish(TELEMETRY_TOPIC, body);
}

void setup() {
  Serial.begin(115200);
#if BOARD_ESP32_S3 && ARDUINO_USB_CDC_ON_BOOT
  delay(1000); // Allow USB CDC to enumerate upon boot
#endif
  dht.begin();
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(MQ135_AO_PIN, INPUT);
#if BOARD_ESP32_S3
  pinMode(MQ135_DO_PIN, INPUT);
#endif
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LED_PIN, LOW);
  analogReadResolution(12);
  analogSetPinAttenuation(MQ135_AO_PIN, ADC_11db);
  analogSetPinAttenuation(LDR_PIN, ADC_11db);
  delay(2000);
  primeDhtSensor();
  connectWifi();
  if (WiFi.status() == WL_CONNECTED) {
    syncClock();
  }
  connectMqtt();
}

void loop() {
  connectWifi();
  connectMqtt();
  mqtt.loop();
  serviceActuators();
  serviceDht();
  unsigned long now = millis();
  if (now - lastPublish >= PUBLISH_MS) {
    lastPublish = now;
    publishTelemetry();
  }
}
