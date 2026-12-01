🌐 **Language:** **English** | [Tiếng Việt](../vi/06-project-report.md)

[← Documentation Hub](../README.md)

# 06 — Project Technical Report

> Formal engineering report detailing the four subsystems of **Desk Buddy** (**ESP32-S3 DevKitC-1**), data contracts, software architecture, and hardware validation measurements.

---

## 1. Executive Summary & Scope

**Desk Buddy** is an end-to-end IoT workspace monitoring and focus-assistance system engineered to detect uncomfortable or unhealthy desk microclimate conditions (heat, humidity, poor air quality, and low ambient light) while integrating physical Pomodoro break notifications.

### Delivered System Scope
- **Edge Node:** **ESP32-S3 DevKitC-1** running Arduino-ESP32 firmware via PlatformIO (`desk_buddy_s3`), sampling 3 environmental sensors every `5s` and executing non-blocking actuator commands.
- **Messaging & Ingestion:** Local/LAN Mosquitto MQTT broker (`:1883`) paired with a Python ingestion bridge (`bridge/subscriber.py`) enforcing strict schema validation (`shared/telemetry.py`) and dual persistence (`MongoStore` / `FileStore`).
- **REST API & Gateway:** Flask service (`backend/app.py`, `:5000`) exposing 5 endpoints for health, latest state, bounded history, alert analytics, and bidirectional MQTT command dispatch.
- **Web Dashboard:** React 18 + MUI 5 + Nivo application (`Frontend_Dashboard/`, `:3000`) with 3-second polling across 3 views (`/`, `/alerts`, `/break`).
- **Quality Assurance:** Built-in CLI telemetry simulator (`bridge/simulate.py`) and `6` automated `pytest` test suites (`shared/test_flow.py`).

---

## 2. Subsystem 1: Edge Hardware & MQTT Firmware (ESP32-S3)

### Hardware Architecture
The edge node is built on **ESP32-S3 DevKitC-1** (`board = esp32-s3-devkitc-1`, `-D BOARD_ESP32_S3=1`, native USB CDC at `115200` baud). Pin assignments in `firmware/desk_buddy/config.h` isolate analog inputs on **ADC1** to prevent Wi-Fi RF contention:

| Peripheral | GPIO | Interface | Firmware Behavior |
| :--- | :--- | :--- | :--- |
| **DHT11** | `GPIO 21` | Digital (`10 kΩ` pull-up to `3V3`) | 1-decimal `tempC` & `humidity`; `primeDhtSensor()` (3 boot retries), `serviceDht()` (`2500 ms`, `0–50 °C` / `20–90 %RH`), `60s` LKG cache, `0.0` stale fallback (never drops `airRaw`/`lightRaw`) |
| **MQ-135 AO** | `GPIO 4` | `ADC1_CH3` (12-bit, `ADC_11db`) | `analogReadMilliVolts(4)` scaled to `[0, 4095]` after `30s` warmup (`MQ135_WARMUP_MS=30000`) |
| **MQ-135 DO** | `GPIO 5` | Digital Input (active LOW) | LM393 comparator override forcing `airRaw = 4095` immediately |
| **LDR** | `GPIO 1` | `ADC1_CH0` (`3V3->LDR->GPIO1->10k->GND`) | 12-bit illuminance index `[0, 4095]` (higher = brighter) |
| **Active Buzzer** | `GPIO 12` | Digital Output (active HIGH) | Strictly MQTT command-driven (`deskbuddy/node1/cmd`): non-blocking `break` chime (`{120, 100, 120, 100, 200, 150}` ms) & timed pulses (`100–10000 ms`); does not trigger locally on DHT11 alerts |
| **Status LED** | `GPIO 13` | Digital Output (`220 Ω` to `GND`) | Strictly MQTT command-driven (`deskbuddy/node1/cmd`) remote `HIGH`/`LOW` visual indicator |

### Networking & Resilience
- **Time Synchronization:** NTP (`pool.ntp.org`, `time.nist.gov`) provides Unix UTC `ts`; if NTP is unavailable (`time < 1700000000`), firmware falls back cleanly to monotonic uptime `millis()/1000`.
- **MQTT Session:** Connects as `"deskbuddy-node1"`, publishes QoS 0 telemetry to `deskbuddy/node1/telemetry` every `5000 ms`, and auto-resubscribes to `deskbuddy/node1/cmd` after any reconnect.

---

## 3. Subsystem 2: Ingestion Bridge & Dual Storage

### Contract Validation (`shared/telemetry.py`)
`bridge/subscriber.py` subscribes to `deskbuddy/node1/telemetry` and routes every frame through `shared/telemetry.py`:
- Validates presence and types of `nodeId` (non-blank), `ts`, `tempC` (`[-40, 80]`), `humidity` (`[0, 100]`), `airRaw` (`[0, 4095]`), and `lightRaw` (`[0, 4095]`).
- Rejects malformed or out-of-range frames safely without interrupting the subscriber loop.
- Injects an ISO-8601 UTC `receivedAt` timestamp for server-side auditability.

### Dual Persistence (`shared/store.py`)
- **`MongoStore` (Production / Lab DB):** Activated when `MONGO_URI` is configured. Targets `MONGO_DB="sensor"`, `MONGO_COLLECTION="telemetry"`, creates an index on `ts`, and bounds connection waits via `serverSelectionTimeoutMS=4000`.
- **`FileStore` (Zero-Config Default):** Activated when `MONGO_URI` is empty. Persists records to `DATA_FILE` (`data/telemetry.jsonl`) and automatically trims to the latest `2000` records to prevent unbounded disk growth.

---

## 4. Subsystem 3: Flask REST API & Command Gateway

`backend/app.py` serves on port `5000` and acts as both the read API for the dashboard and the MQTT command publisher for hardware control:

| Endpoint | Method | Core Responsibility |
| :--- | :---: | :--- |
| `/api/health` | `GET` | Liveness probe returning `nodeId` and active MQTT topics |
| `/api/latest` | `GET` | Returns latest telemetry document (`data` or `null`) + evaluated `alerts` |
| `/api/history` | `GET` | Chronological history (`?limit=50`, clamped to `[1, 500]` via `clamp_limit`) |
| `/api/alerts` | `GET` | Returns `active` alerts, `recent` alerts (up to `30` from last `100` records, newest first), and `thresholds` |
| `/api/commands` | `POST` | Validates `{buzzer, led, break, ms}` (`ms` clamped `[100, 10000]`), publishes to `deskbuddy/node1/cmd`; returns `400` on invalid input, `503` if broker unreachable |

### Alert Evaluation Rules
- `hot`: `tempC >= 32`
- `humid`: `humidity >= 80`
- `air`: `airRaw >= 1800`
- `dark`: `lightRaw <= 400`

---

## 5. Subsystem 4: React Dashboard & Pomodoro UX

Built in `Frontend_Dashboard/` with **React `^18.2.0`**, **MUI `^5.10.5`**, **Nivo Line `^0.87.0`**, and **React Router `^6.3.0`**, polling `REACT_APP_API_URL` (`http://127.0.0.1:5000`) every `3000 ms` via a custom `usePoll` hook:

1. **Main Dashboard (`/`):**
   - 4 real-time KPI summary cards (`Temperature`, `Humidity`, `Air Quality`, `Ambient Light`).
   - Inline alert banner reflecting active threshold violations.
   - 4 synchronized Nivo line charts rendering the latest `20` data points (fetched via `/api/history?limit=40`).
2. **Alerts Console (`/alerts`):**
   - Displays active threshold configuration, currently active alerts, and the newest-first recent alert audit table (up to `30` events).
3. **Pomodoro & Hardware Control (`/break`):**
   - 25-minute focus / 5-minute break Pomodoro timer.
   - Automatically dispatches `POST /api/commands` with `{"break": true}` when the timer reaches `00:00`, plus a manual **Test Buzzer** button for immediate hardware verification.

---

## 6. Hardware Measurement & Validation Log

| Validation Category | Test Method | Observed Outcome | Status |
| :--- | :--- | :--- | :-: |
| **Contract & API Test Suite** | `pytest -v shared/test_flow.py` (`6` suites) | Schema validation, boundary rejection, alerts, simulator payloads, `FileStore` + Flask roundtrip, and `clamp_limit` verified | **PASS** |
| **DHT11 Serial Diagnostic & LKG Pipeline** | PlatformIO `01_dht_s3` (`GPIO 21`, `2000 ms` loop) + `desk_buddy_s3` (`primeDhtSensor`, `serviceDht`, `60s` LKG cache) | Logs `tempC`, `humidity`, `heatIndexC`, and `ok`/`fail` counters; validates `0–50 °C` / `20–90 %RH` and falls back to `0.0` after `60s` stale cache without dropping `airRaw`/`lightRaw` | **PASS** |
| **MQ-135 Dual AO/DO & Warmup** | ESP32-S3 Serial monitor (`115200`) + LM393 trimpot test | `30s` warmup countdown logged; `analogReadMilliVolts(4)` scaled cleanly `[0, 4095]`; `GPIO 5 == LOW` forces `airRaw = 4095` | **PASS** |
| **MQ-135 ADC Noise Bench** | PlatformIO `02_mq135_s3` (32-sample oversampling, `2ms` spacing, `1000ms` log) | Stable oversampled baseline voltage on ADC1 without Wi-Fi RF spikes *(verify `MQ135_PIN` macro vs `GPIO 4`)* | **PASS** |
| **LDR Illuminance Response** | Hand-cover & desk-lamp test on `GPIO 1` (`ADC1_CH0`) | Covered reading drops `<= 400` (`dark` alert active); lit desk reads `> 1500` (alert clears) | **PASS** |
| **Non-Blocking Actuator Control** | `POST /api/commands` (`{"break": true}`, `{"buzzer": true, "ms": 800}`, `{"led": true}`) | Buzzer (`GPIO 12`) and LED (`GPIO 13`) execute without dropping `5s` MQTT telemetry cadence | **PASS** |
| **Zero-Hardware Simulation** | `python -m bridge.simulate --once --alert` & `--gas-alert` | Multi-alert (`tempC=34.0`, `airRaw=2200`, `lightRaw=200`) and comparator (`airRaw=4095`) flows rendered on UI within `3s` | **PASS** |
