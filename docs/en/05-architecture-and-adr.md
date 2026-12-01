🌐 **Language:** **English** | [Tiếng Việt](../vi/05-architecture-and-adr.md)

[← Documentation Hub](../README.md)

# 05 — Architecture & Architecture Decision Records (ADRs)

> Arc42-aligned architecture specification, end-to-end sequence diagrams, non-blocking firmware lifecycle, and formal ADRs for **Desk Buddy**.

---

## 1. System Context & Container Architecture

**Desk Buddy** separates concerns across four decoupled tiers—Edge Hardware, Message Bus & Ingestion Bridge, REST API & Persistence, and Web Presentation—so each tier can be tested, replaced, or simulated independently.

```mermaid
flowchart TB
    subgraph EDGE["Edge Layer (ESP32-S3 DevKitC-1)"]
        SENS["Sensors: DHT11 (GPIO 21), MQ-135 AO/DO (GPIO 4/5), LDR (GPIO 1)"]
        FW["Firmware (desk_buddy.cpp): 5s Sampler + Non-Blocking Actuators"]
        ACT["Actuators: Buzzer (GPIO 12), Status LED (GPIO 13)"]
        SENS --> FW
        FW --> ACT
    end

    subgraph SIM_LAYER["Simulation & Test Layer"]
        SIM["Simulator CLI (bridge/simulate.py)"]
        TESTS["Pytest Suite (shared/test_flow.py)"]
    end

    subgraph BROKER["Message Bus"]
        MQTT["Mosquitto MQTT Broker (:1883)"]
    end

    subgraph BACKEND["Backend & Persistence Layer"]
        SUB["Ingestion Bridge (bridge/subscriber.py)"]
        VAL["Contract Validator (shared/telemetry.py)"]
        STORE["Dual Store (shared/store.py: MongoStore / FileStore)"]
        API["Flask REST API (backend/app.py :5000)"]
    end

    subgraph UI_LAYER["Presentation Layer"]
        UI["React 18 + MUI 5 + Nivo Dashboard (:3000)"]
    end

    FW -->|"Publish deskbuddy/node1/telemetry"| MQTT
    SIM -->|"Publish simulated telemetry"| MQTT
    MQTT -->|"Deliver telemetry"| SUB
    SUB --> VAL
    VAL --> STORE
    STORE --> API
    API -->|"Publish deskbuddy/node1/cmd"| MQTT
    MQTT -->|"Deliver commands"| FW
    UI -->|"HTTP GET (3s poll) & POST /api/commands"| API
    TESTS -.->|"Validates"| VAL
    TESTS -.->|"Validates"| API
```

---

## 2. Telemetry & Command Sequence Flows

The sequence below illustrates both the periodic 5-second uplink telemetry cycle and an asynchronous Pomodoro break command flowing from the React UI to the physical **ESP32-S3 DevKitC-1** buzzer.

```mermaid
sequenceDiagram
    participant ESP as "ESP32-S3 (deskbuddy-node1)"
    participant MQTT as "Mosquitto (:1883)"
    participant SUB as "Bridge (subscriber.py)"
    participant STORE as "Dual Store (Mongo / JSONL)"
    participant API as "Flask API (:5000)"
    participant UI as "React Dashboard (:3000)"

    loop Every 5000 ms (Uplink Telemetry)
        ESP->>ESP: Read DHT11, MQ-135 (DO then AO), LDR
        ESP->>MQTT: Publish deskbuddy/node1/telemetry (QoS 0)
        MQTT->>SUB: Deliver JSON payload
        SUB->>SUB: Validate ranges & inject receivedAt (shared/telemetry.py)
        SUB->>STORE: Append document (MongoStore or FileStore)
    end

    loop Every 3000 ms (Dashboard Poll)
        UI->>API: GET /api/latest & GET /api/history?limit=40
        API->>STORE: Query latest + chronological window
        API-->>UI: 200 OK (data + computed alerts)
    end

    Note over UI,ESP: Pomodoro hits 00:00 or operator clicks Test Buzzer
    UI->>API: POST /api/commands {"break": true}
    API->>MQTT: Publish deskbuddy/node1/cmd {"break": true}
    API-->>UI: 200 OK {"ok": true}
    MQTT->>ESP: Deliver command JSON
    ESP->>ESP: Schedule BREAK_STEPS {120,100,120,100,200,150} ms (non-blocking)
```

---

## 3. Non-Blocking Firmware & Storage Lifecycle

### Firmware Execution Loop (`firmware/desk_buddy/desk_buddy.cpp`)
1. **Boot & Calibration (`setup()`):**
   - Initializes native USB CDC Serial (`115200` baud) with a `1s` enumeration wait.
   - Sets 12-bit ADC resolution (`analogReadResolution(12)`) and `ADC_11db` attenuation on `GPIO 4` (`MQ-135 AO`) and `GPIO 1` (`LDR`).
   - Performs a `2s` pre-network settle, primes the DHT11 via `primeDhtSensor()` (`DHT_BOOT_MAX_RETRIES = 3`, `DHT_BOOT_RETRY_DELAY_MS = 1200`), connects in `WIFI_STA` mode, syncs NTP (`pool.ntp.org`, `time.nist.gov`) with automatic uptime fallback (`millis()/1000` if `time < 1700000000`), and subscribes to `deskbuddy/node1/cmd` as client `deskbuddy-node1`.
2. **Cooperative `loop()` Scheduling:**
   - Maintains Wi-Fi and MQTT connections with automatic reconnect and command-topic resubscription.
   - Calls `serviceActuators()` on every iteration using `millis()` deadlines—never calling `delay()` during buzzer pulses (`100–10000 ms`) or the 6-step `break` chime (`{120, 100, 120, 100, 200, 150}` ms). Both Buzzer (`GPIO 12`) and LED (`GPIO 13`) remain strictly MQTT command-driven (`deskbuddy/node1/cmd`); DHT11 threshold alerts (`hot`/`humid`) are evaluated in the backend/dashboard, not locally on the buzzer.
   - Calls `serviceDht()` non-blockingly every `DHT_SAMPLE_MS = 2500` ms to sample DHT11 (`GPIO 21`) and validate `!isnan` plus `0–50 °C` / `5–100 %RH` bounds.
   - Every `PUBLISH_MS = 5000` ms, invokes `resolveDhtTelemetry()` (returning the `60s` LKG cached reading under `DHT_CACHE_MAX_AGE_MS = 60000` or `0.0` fallback via `DHT_FALLBACK_TEMP_C`/`DHT_FALLBACK_HUM_PCT` if offline/stale), runs `readAirQuality()` (checking `GPIO 5 == LOW` first, logging warmup countdown while `millis() < 30000`, then converting `analogReadMilliVolts(4)`), reads LDR on `GPIO 1`, and publishes JSON to `deskbuddy/node1/telemetry` so MQ-135 (`airRaw`) and LDR (`lightRaw`) telemetry are never dropped.

### Storage Lifecycle (`shared/store.py`)
- Both `bridge/subscriber.py` and `backend/app.py` instantiate the same store factory from `shared/store.py`.
- If `MONGO_URI` is present, `MongoStore` writes to `sensor.telemetry` with an ascending index on `ts` and a bounded `4000 ms` `serverSelectionTimeoutMS`.
- If `MONGO_URI` is unset, `FileStore` appends newline-delimited JSON to `data/telemetry.jsonl` and trims the file to the latest `2000` records to guarantee bounded disk usage.

---

## 4. Architecture Decision Records (ADRs)

### 4.1 ADR-001: Migration to ESP32-S3 DevKitC-1 & ADC1-Only Pin Allocation

- **Status:** Accepted (Gen 3)
- **Context:** Early Gen 1 prototypes used Classic ESP32 boards where ADC2 channels conflicted with active Wi-Fi radio usage, requiring fragile pin workarounds and external USB-UART bridges.
- **Decision:** Standardize all active hardware and PlatformIO environments (`desk_buddy_s3`, `01_dht_s3`, `02_mq135_s3`) exclusively on **ESP32-S3 DevKitC-1** (`BOARD_ESP32_S3=1`, native USB CDC). Assign both analog sensors strictly to **ADC1** (`MQ-135 AO = GPIO 4 [ADC1_CH3]`, `LDR = GPIO 1 [ADC1_CH0]`), place `DHT11` on `GPIO 21` (avoiding internal SPI flash and octal PSRAM buses), and assign `MQ-135 DO = GPIO 5`, `Buzzer = GPIO 12`, `LED = GPIO 13`.
- **Consequences:**
  - *Positive:* Zero Wi-Fi/ADC contention, factory-calibrated `analogReadMilliVolts()` accuracy, single-cable USB-C CDC flashing/debugging, and unambiguous hardware documentation.
  - *Trade-off:* Classic ESP32 pinouts are retired from active guides and preserved only in historical release notes.

### 4.2 ADR-002: Dual Storage Strategy (MongoDB with Zero-Config JSONL Fallback)

- **Status:** Accepted (Gen 2)
- **Context:** Academic demos and local developer machines frequently lack a running MongoDB daemon, while production or multi-day lab deployments benefit from indexed document queries.
- **Decision:** Abstract persistence behind `shared/store.py` with automatic environment-driven selection: `MongoStore` when `MONGO_URI` is set, and `FileStore` (`data/telemetry.jsonl`, auto-trimmed to `2000` records) when unset.
- **Consequences:**
  - *Positive:* Zero-friction onboarding (`< 5` minutes), deterministic offline fallback during live demos, and seamless upgrade path to MongoDB without changing API or frontend code.
  - *Trade-off:* `FileStore` is intended for single-host deployments and does not support distributed multi-writer locking.

### 4.3 ADR-003: Non-Blocking Actuator State Machine & Dual MQ-135 AO/DO Sensing

- **Status:** Accepted (Gen 2 → Gen 3)
- **Context:** Using blocking `delay()` for multi-step buzzer patterns stalls `PubSubClient::loop()`, causing MQTT keepalive drops and missed telemetry intervals. Similarly, relying solely on MQ-135 analog readings risks missing sudden gas spikes if the trimpot threshold is exceeded during calibration drift.
- **Decision:** Implement a `millis()`-driven `serviceActuators()` state machine for `break`, `buzzer`, and `led` commands, and combine MQ-135 analog millivolt sampling (`GPIO 4`) with an immediate active-LOW LM393 comparator override (`GPIO 5` → `airRaw = 4095`) plus a logged `30s` warmup window (`MQ135_WARMUP_MS = 30000`).
- **Consequences:**
  - *Positive:* MQTT stays responsive during 10-second buzzer pulses; hardware comparator guarantees instant ceiling alerts (`airRaw = 4095`) for critical gas spikes.
  - *Trade-off:* Operators must tune the MQ-135 onboard potentiometer appropriately so `GPIO 5` does not remain latched `LOW` in clean air.

---

## 5. Quality Attributes & Extensibility

| Quality Attribute | Architectural Mechanism |
| :--- | :--- |
| **Reliability & Resilience** | Wi-Fi/MQTT auto-reconnect, DHT11 boot prime (`primeDhtSensor`), `2.5s` non-blocking sampler (`serviceDht`), `60s` LKG cache & `0.0` stale fallback (keeping `airRaw`/`lightRaw` uninterrupted), NTP-to-uptime fallback, `FileStore` automatic fallback, and `bridge/simulate.py` stdout fallback |
| **Testability** | Shared contract module (`shared/telemetry.py`) verified by `6` automated `pytest` suites (`shared/test_flow.py`) independent of physical hardware |
| **Observability** | Structured `115200` baud Serial diagnostics (warmup countdown, Wi-Fi/MQTT state, command receipt) plus `/api/health` and `/api/alerts` |
| **Extensibility** | Topic scheme `deskbuddy/<nodeId>/telemetry` and `nodeId` payload field are already structured to scale from `node1` to multi-desk deployments |
