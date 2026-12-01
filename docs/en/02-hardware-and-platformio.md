🌐 **Language:** **English** | [Tiếng Việt](../vi/02-hardware-and-platformio.md)

[← Documentation Hub](../README.md)

# 02 — Hardware & PlatformIO Guide (ESP32-S3 DevKitC-1)

> Complete electrical specification, **ESP32-S3 DevKitC-1** pinout, MQ-135 dual AO/DO calibration math, PlatformIO build environments, and hardware troubleshooting matrix.

---

## 1. Bill of Materials (BOM)

| # | Component | Specification | Qty | Role in Desk Buddy |
| :-: | :--- | :--- | :-: | :--- |
| 1 | **ESP32-S3 DevKitC-1** | Dual-core Xtensa LX7, USB-C CDC, 2.4 GHz Wi-Fi | 1 | Edge MCU, sensor acquisition, MQTT client, non-blocking actuator controller |
| 2 | **DHT11 Sensor Module** | 3.3V–5V digital temperature & humidity sensor | 1 | Ambient temperature (`tempC`) and relative humidity (`humidity`) |
| 3 | **MQ-135 Gas Sensor Module** | 5V heater, analog (`AO`) + LM393 comparator (`DO`) | 1 | Relative indoor air quality (`airRaw`) and hardware gas-spike override |
| 4 | **LDR Photoresistor** | 5 mm CdS light-dependent resistor | 1 | Workspace ambient illuminance (`lightRaw`) |
| 5 | **Active Buzzer** | 3.3V / 5V active piezo buzzer | 1 | Pomodoro break chime and alert beep (`GPIO 12`) |
| 6 | **Status LED** | 5 mm standard LED | 1 | Visual status / remote toggle indicator (`GPIO 13`) |
| 7 | **Resistors** | `10 kΩ` (×2), `220 Ω` (×1) | 3 | DHT11 pull-up (`10 kΩ`), LDR divider (`10 kΩ`), LED current limiter (`220 Ω`) |
| 8 | **Breadboard & Jumpers** | 830-tie breadboard + M-M / M-F jumper wires | 1 set | Solderless prototyping and bench wiring |
| 9 | **USB-C Data Cable** | Data-capable USB-C cable (not charge-only) | 1 | Flashing, Serial monitor (`115200`), and 5V board power |

---

## 2. ESP32-S3 DevKitC-1 Pinout & Wiring Specification

All pin assignments are defined in `firmware/desk_buddy/config.h` for `BOARD_ESP32_S3=1`. Analog sensors are placed strictly on **ADC1** (`GPIO 1` and `GPIO 4`) to eliminate Wi-Fi RF contention, while avoiding internal SPI flash and octal PSRAM pins.

| Subsystem | Macro (`config.h`) | ESP32-S3 GPIO | ADC / Bus | Power & Wiring Details |
| :--- | :--- | :--- | :--- | :--- |
| **DHT11 Data** | `DHTPIN` | **GPIO 21** | Digital I/O | `VCC -> 3V3`, `GND -> GND`, `DATA -> GPIO 21` with `10 kΩ` pull-up to `3V3` |
| **MQ-135 Analog** | `MQ135_AO_PIN` | **GPIO 4** | **ADC1_CH3** | `VCC -> 5V` (heater), `GND -> GND`, `AO -> GPIO 4` (keep `AO <= 3.3V`) |
| **MQ-135 Digital** | `MQ135_DO_PIN` | **GPIO 5** | Digital Input | `DO -> GPIO 5` (active-LOW LM393 comparator output) |
| **LDR Light** | `LDR_PIN` | **GPIO 1** | **ADC1_CH0** | Voltage divider: `3V3 -> LDR -> GPIO 1 -> 10 kΩ -> GND` |
| **Active Buzzer** | `BUZZER_PIN` | **GPIO 12** | Digital Output | `+ -> GPIO 12` (active HIGH), `- -> GND`; strictly MQTT command-driven (`deskbuddy/node1/cmd`) |
| **Status LED** | `LED_PIN` | **GPIO 13** | Digital Output | `GPIO 13 -> 220 Ω -> LED Anode (+) -> Cathode (-) -> GND`; strictly MQTT command-driven (`deskbuddy/node1/cmd`) |

### Wiring Schematic Overview

```mermaid
flowchart LR
    subgraph SENSORS["Sensors"]
        DHT["DHT11 (3V3 + 10k pull-up)"]
        MQ["MQ-135 (5V heater, AO + DO)"]
        LDR["LDR Divider (3V3 -> LDR -> 10k -> GND)"]
    end

    subgraph MCU["ESP32-S3 DevKitC-1"]
        P21["GPIO 21 (Digital)"]
        P4["GPIO 4 (ADC1_CH3)"]
        P5["GPIO 5 (Digital Input)"]
        P1["GPIO 1 (ADC1_CH0)"]
        P12["GPIO 12 (Digital Out)"]
        P13["GPIO 13 (Digital Out)"]
    end

    subgraph ACTUATORS["Actuators"]
        BUZ["Active Buzzer (Active HIGH)"]
        LED["Status LED (via 220 Ohm)"]
    end

    DHT --> P21
    MQ -->|"AO"| P4
    MQ -->|"DO (Active LOW)"| P5
    LDR --> P1
    P12 --> BUZ
    P13 --> LED
```

> **Electrical Safety Note:** The MQ-135 heater requires `5V` (`VBUS`/`5V` rail), whereas ESP32-S3 GPIOs are **3.3V-logic only**. Verify with a multimeter that `AO` and `DO` do not exceed `3.3V` under your board's module design; add a resistive voltage divider if your module outputs 5V logic on `AO`/`DO`.

---

## 3. Sensor Calibration, 30s Warmup & Dual AO/DO Operation

The firmware in `firmware/desk_buddy/desk_buddy.cpp` configures the ADC during `setup()`:
- `analogReadResolution(12)` (0–4095 full scale)
- `analogSetPinAttenuation(MQ135_AO_PIN, ADC_11db)` (`GPIO 4`)
- `analogSetPinAttenuation(LDR_PIN, ADC_11db)` (`GPIO 1`)

### MQ-135 `readAirQuality()` 3-Stage Pipeline
1. **Stage 1 — Hardware Comparator Override (`GPIO 5`):**
   - Checks `digitalRead(5) == LOW` first.
   - If the onboard LM393 potentiometer threshold is tripped, `readAirQuality()` immediately returns `4095` regardless of analog drift.
2. **Stage 2 — 30-Second Heater Warmup (`MQ135_WARMUP_MS = 30000`):**
   - While `millis() < 30000`, the firmware logs a warmup countdown on Serial (`115200` baud) so operators know the SnO₂ sensing element is still thermally stabilizing.
3. **Stage 3 — Calibrated Millivolt Conversion (`GPIO 4`):**
   - Reads factory-calibrated voltage via `analogReadMilliVolts(4)` (compensating for ESP32-S3 ADC non-linearity) and normalizes to a 12-bit integer:
     ```cpp
     int raw = (mv * 4095 + 1650) / 3300;
     // Clamped strictly to [0, 4095]
     ```
   - `airRaw` is an **uncalibrated relative index** (`0–4095`, higher = worse air quality); dashboard alert triggers at `airRaw >= 1800`.

### DHT11 & LDR Behavior
- **DHT11 (`GPIO 21`) Hardened Acquisition Pipeline:**
  - **Cold-Boot Prime (`primeDhtSensor()`):** Retries up to `DHT_BOOT_MAX_RETRIES = 3` times (`DHT_BOOT_RETRY_DELAY_MS = 1200` ms apart) during `setup()` so initial telemetry has a valid sample when possible.
  - **Non-Blocking Background Sampler (`serviceDht()`):** Polls every `DHT_SAMPLE_MS = 2500` ms inside `loop()` and validates `!isnan` alongside datasheet physical bounds (`0–50 °C` via `DHT_TEMP_MIN_C`/`DHT_TEMP_MAX_C`, `5–100 %RH` via `DHT_HUM_MIN_PCT`/`DHT_HUM_MAX_PCT`).
  - **60s LKG Cache & `0.0` Stale Fallback (`resolveDhtTelemetry()`):** On transient read failures, telemetry uses the Last-Known-Good (LKG) sample for up to `DHT_CACHE_MAX_AGE_MS = 60000` ms (`60s`). If the sensor stays offline or stale beyond `60s`, firmware falls back to `0.0` (`DHT_FALLBACK_TEMP_C`, `DHT_FALLBACK_HUM_PCT`) so MQ-135 (`airRaw`) and LDR (`lightRaw`) telemetry are never dropped.
  - **Actuator Ownership:** Buzzer (`GPIO 12`) and LED (`GPIO 13`) remain strictly MQTT command-driven (`deskbuddy/node1/cmd`); DHT11 threshold alerts (`hot`, `humid`) are evaluated in the backend/dashboard rather than triggered locally on the buzzer.
- **LDR (`GPIO 1`):** Wired as `3V3 -> LDR -> GPIO 1 -> 10 kΩ -> GND`, so brighter light decreases LDR resistance and raises `lightRaw` (`0–4095`, higher = brighter; dark alert triggers at `lightRaw <= 400`).

---

## 4. PlatformIO Configuration & Build Environments

`platformio.ini` sets `src_dir = firmware` and `default_envs = desk_buddy_s3`:

| Parameter | Value | Purpose |
| :--- | :--- | :--- |
| `platform` | `espressif32` | Espressif ESP32-S3 toolchain & Arduino core |
| `board` | `esp32-s3-devkitc-1` | Target hardware definition |
| `framework` | `arduino` | Arduino-ESP32 API (`WiFi`, `PubSubClient`, `DHT`) |
| `monitor_speed` | `115200` | USB CDC Serial baud rate |
| `upload_speed` | `921600` | High-speed esptool flash rate |
| `build_flags` | `-D ARDUINO_USB_CDC_ON_BOOT=1`<br>`-D ARDUINO_USB_MODE=1`<br>`-D BOARD_ESP32_S3=1` | Enables native USB CDC serial console and S3 pin mapping |
| `lib_deps` | `adafruit/DHT sensor library@^1.4.6`<br>`adafruit/Adafruit Unified Sensor@^1.1.14`<br>`knolleary/PubSubClient@^2.8` | Sensor driver and MQTT 3.1.1 client |

### Available Environments

| Environment | Source Filter | Purpose |
| :--- | :--- | :--- |
| `desk_buddy_s3` *(default)* | `+<desk_buddy/*.cpp>` | Production Desk Buddy firmware (hardened DHT11 pipeline, MQ-135 AO/DO, LDR, MQTT, NTP, command-driven actuators) |
| `01_dht_s3` | `+<01_dht_serial/*.cpp>` | Standalone ESP32-S3 DHT11 Serial diagnostic (`GPIO 21`, `0–50 °C` / `5–100 %RH` validation, `heatIndexC`, `ok`/`fail` counters every `2000 ms`) |
| `02_mq135_s3` | `+<02_mq135_gpio4/*.cpp>` | Standalone 32-sample oversampling MQ-135 ADC noise/jitter bench test |

---

## 5. Flashing & Bench-Test Workflow (IDE & CLI)

### Flashing Production Firmware (`desk_buddy_s3`)
1. Copy credentials template and configure Wi-Fi + MQTT broker IP:
   ```bash
   cp firmware/desk_buddy/secrets.example.h firmware/desk_buddy/secrets.h
   ```
2. Build and upload via PlatformIO CLI (or click **PlatformIO: Upload** in VS Code with `desk_buddy_s3` selected):
   ```bash
   pio run -e desk_buddy_s3
   pio run -e desk_buddy_s3 -t upload
   pio device monitor -b 115200
   ```

### Running the Standalone DHT11 Diagnostic (`01_dht_s3`)
Use `firmware/01_dht_serial/01_dht_serial.cpp` to verify DHT11 wiring on `GPIO 21` without Wi-Fi or MQTT. It applies the `ARDUINO_USB_CDC_ON_BOOT` `1000 ms` USB CDC delay plus a `2000 ms` stabilization delay, validates `!isnan` and `0–50 °C` / `5–100 %RH` bounds, and logs `tempC`, `humidity`, `heatIndexC`, and `ok`/`fail` counters every `2000 ms`:
```bash
pio run -e 01_dht_s3 -t upload
pio device monitor -b 115200
```

### Running the Standalone MQ-135 Noise Bench Test (`02_mq135_s3`)
The bench test (`firmware/02_mq135_gpio4/02_mq135_gpio4.cpp`) collects 32 ADC samples spaced `2 ms` apart and logs averaged voltage/jitter every `1000 ms`.

> **⚠️ Bench-Test Macro Caveat (`GPIO 8` vs `GPIO 4`):**
> `firmware/02_mq135_gpio4/02_mq135_gpio4.cpp` currently defines `#define MQ135_PIN 8` in source code, whereas the production Desk Buddy wiring uses **`GPIO 4`** (`ADC1_CH3`). Before running `pio run -e 02_mq135_s3 -t upload`, either move the MQ-135 `AO` jumper temporarily to `GPIO 8` or change `#define MQ135_PIN 8` to `4` in `firmware/02_mq135_gpio4/02_mq135_gpio4.cpp`.

```bash
pio run -e 02_mq135_s3 -t upload
pio device monitor -b 115200
```

---

## 6. Hardware Troubleshooting Matrix

| Symptom | Likely Root Cause | Resolution |
| :--- | :--- | :--- |
| **No Serial output after upload** | USB-C cable plugged into UART port instead of native USB CDC port, or charge-only cable | Connect to the native USB-C port; verify `-D ARDUINO_USB_CDC_ON_BOOT=1` and wait `1s` after reset; open monitor at `115200` baud |
| **`DHT11` returns `NaN` / falls back to `0.0`** | Missing `10 kΩ` pull-up resistor, loose `GPIO 21` jumper, or wrong `3V3`/`GND` polarity | Note `desk_buddy_s3` holds the `60s` LKG cache before falling back to `0.0` (so `airRaw`/`lightRaw` continue publishing). Flash `pio run -e 01_dht_s3 -t upload` to inspect `ok`/`fail` counters; verify `GPIO 21` continuity, `10 kΩ` pull-up to `3V3`, and reseat DHT11 power pins |
| **`airRaw` stuck at `4095`** | MQ-135 `DO` (`GPIO 5`) is pulled `LOW` by an overly sensitive LM393 potentiometer | Turn the blue trimpot on the MQ-135 module until the onboard DO LED turns off in clean air, or verify `GPIO 5` is not shorted to `GND` |
| **`airRaw` drifts during first 30s** | Normal SnO₂ heater thermal stabilization | Wait for `MQ135_WARMUP_MS = 30000` countdown to complete on Serial (full chemical burn-in takes longer on brand-new sensors) |
| **`lightRaw` inverted (darker = higher)** | LDR and `10 kΩ` resistor swapped in voltage divider | Rewire strictly as `3V3 -> LDR -> GPIO 1 -> 10 kΩ -> GND` |
| **MQTT fails to connect (`rc=-2`)** | Host firewall blocking `:1883`, wrong `MQTT_HOST` LAN IP in `secrets.h`, or Mosquitto bound to `127.0.0.1` only | Bind Mosquitto to `0.0.0.0:1883`, allow port `1883` in host firewall, and confirm ESP32-S3 is on the same 2.4 GHz subnet |
| **Buzzer or LED unresponsive to commands** | Polarity reversed or MQTT client not subscribed to `deskbuddy/node1/cmd` | Verify `GPIO 12` (buzzer `+`), `GPIO 13` (`220 Ω` -> LED anode), and check Serial logs for incoming JSON commands (both actuators are strictly MQTT command-driven via `deskbuddy/node1/cmd` and do not trigger locally on DHT11 alerts) |
