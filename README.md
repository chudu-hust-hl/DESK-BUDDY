🌐 **Language:** **English** | [Tiếng Việt](./README.vi.md)

# Desk Buddy

> An IoT desk-environment monitor and focus companion powered by **ESP32-S3 DevKitC-1**, MQTT, Flask REST API, dual MongoDB/JSONL persistence, and a React + Nivo real-time dashboard.

---

## 1. Overview

**Desk Buddy** continuously monitors workspace microclimate conditions—temperature, relative humidity, air quality, and ambient light—from an **ESP32-S3 DevKitC-1** edge node and streams validated telemetry every 5 seconds over MQTT to a local or cloud backend. A React dashboard visualizes live KPIs, historical trends, threshold alerts, and an integrated Pomodoro focus timer that triggers physical buzzer and LED cues on the desk hardware.

Key capabilities:
- **Real-Time Edge Sensing:** Hardened DHT11 temperature/humidity acquisition (`primeDhtSensor`, `2.5s` `serviceDht` sampler, `60s` Last-Known-Good cache, and `0.0` stale fallback so air/light telemetry never drops), MQ-135 dual analog + comparator air-quality sensing (`30s` heater warmup), and LDR ambient light level on zero-contention ADC1 channels.
- **Bidirectional MQTT Control:** Non-blocking firmware actuator state machine (`break`, `buzzer`, `led`) strictly MQTT command-driven via `deskbuddy/node1/cmd` (threshold alerts such as `hot`/`humid` are evaluated in the backend/dashboard, not locally on the buzzer).
- **Dual-Mode Persistence:** Automatic switch between MongoDB (`MONGO_URI` set) and zero-dependency rolling JSONL file storage (`data/telemetry.jsonl`, 2,000-record retention).
- **Hardware-Free Simulation:** Built-in CLI telemetry simulator (`bridge/simulate.py`) supporting nominal, alert, and hardware-comparator scenarios.

---

## 2. System Architecture

```mermaid
flowchart LR
    ESP["ESP32-S3 DevKitC-1 (DHT11, MQ-135 AO/DO, LDR, Buzzer, LED)"]
    SIM["Simulator CLI (bridge/simulate.py)"]
    MQTT["MQTT Broker (Mosquitto :1883)"]
    SUB["Ingestion Bridge (bridge/subscriber.py)"]
    STORE["Dual Storage (MongoDB or data/telemetry.jsonl)"]
    API["Flask REST API (backend/app.py :5000)"]
    UI["React Dashboard (Frontend_Dashboard :3000)"]

    ESP -->|"Publish telemetry (5s)"| MQTT
    SIM -->|"Publish simulated telemetry"| MQTT
    MQTT -->|"Subscribe deskbuddy/node1/telemetry"| SUB
    SUB -->|"Validate & persist"| STORE
    STORE -->|"Query latest, history, alerts"| API
    API -->|"Publish deskbuddy/node1/cmd"| MQTT
    MQTT -->|"Deliver commands"| ESP
    UI -->|"HTTP GET/POST (poll 3s)"| API
```

---

## 3. Hardware Summary (ESP32-S3 DevKitC-1)

All active firmware environments (`desk_buddy_s3`, `01_dht_s3`, `02_mq135_s3`) target **ESP32-S3 DevKitC-1** exclusively, keeping analog sensors on **ADC1** to avoid Wi-Fi RF contention and avoiding internal flash/PSRAM buses.

| Component | Signal / Macro | ESP32-S3 GPIO | ADC / Mode | Electrical Notes |
| :--- | :--- | :--- | :--- | :--- |
| **DHT11** | `DHTPIN` | **GPIO 21** | Digital I/O | Powered from `3V3` with `10 kΩ` pull-up to `3V3`; `2.5s` sampler, `60s` LKG cache, `0.0` fallback |
| **MQ-135 (Analog)** | `MQ135_AO_PIN` | **GPIO 4** | **ADC1_CH3** | 12-bit calibrated (`ADC_11db`), `30s` warmup (`MQ135_WARMUP_MS=30000`) |
| **MQ-135 (Digital)** | `MQ135_DO_PIN` | **GPIO 5** | Digital Input | Active-LOW LM393 comparator override (`airRaw = 4095`) |
| **LDR Module / Divider** | `LDR_PIN` | **GPIO 1** | **ADC1_CH0** | Voltage divider: `3V3 -> LDR -> GPIO 1 -> 10 kΩ -> GND` |
| **Active Buzzer** | `BUZZER_PIN` | **GPIO 12** | Digital Output | Active HIGH; strictly MQTT command-driven (`deskbuddy/node1/cmd`), non-blocking pulses (`100–10000 ms`) |
| **Status LED** | `LED_PIN` | **GPIO 13** | Digital Output | Active HIGH via `220 Ω` resistor to `GND`; strictly MQTT command-driven (`deskbuddy/node1/cmd`) |

> For full BOM, wiring diagrams, calibration math, and PlatformIO flashing steps, see [Hardware & PlatformIO Guide](./docs/en/02-hardware-and-platformio.md).

---

## 4. Quick Start (< 5 Minutes)

Run the entire stack locally using the built-in simulator—no physical ESP32-S3 required.

### Step 1: Clone & Install Python Dependencies
```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```

### Step 2: Start MQTT Broker (Mosquitto)
```bash
mosquitto -p 1883
```

### Step 3: Launch Ingestion Bridge, REST API, and Simulator (3 Terminals)
```bash
# Terminal 1 — MQTT Ingestion Bridge (writes to data/telemetry.jsonl by default)
source .venv/bin/activate
python -m bridge.subscriber

# Terminal 2 — Flask REST API (:5000)
source .venv/bin/activate
python -m backend.app

# Terminal 3 — Telemetry Simulator (publishes every 5s)
source .venv/bin/activate
python -m bridge.simulate
```

### Step 4: Start the React Dashboard (:3000)
```bash
cd Frontend_Dashboard
npm install
npm start
```

Open `http://127.0.0.1:3000` in your browser. To flash a physical **ESP32-S3 DevKitC-1**, copy `firmware/desk_buddy/secrets.example.h` to `firmware/desk_buddy/secrets.h`, fill in your Wi-Fi and MQTT broker IP, and run:
```bash
pio run -e desk_buddy_s3 -t upload
pio device monitor -b 115200
```

---

## 5. Configuration & Environment Variables

| Variable | Default | Component(s) | Description |
| :--- | :--- | :--- | :--- |
| `MQTT_HOST` | `127.0.0.1` | Bridge, Backend, Simulator | MQTT broker hostname or LAN IP |
| `MQTT_PORT` | `1883` | Bridge, Backend, Simulator | MQTT TCP port |
| `MONGO_URI` | *(empty)* | Bridge, Backend | MongoDB connection string; if empty, uses `FileStore` |
| `MONGO_DB` | `sensor` | Bridge, Backend | MongoDB database name |
| `MONGO_COLLECTION` | `telemetry` | Bridge, Backend | MongoDB collection name (indexed on `ts`) |
| `DATA_FILE` | `data/telemetry.jsonl` | Bridge, Backend | Rolling JSONL file path (max `2000` records) |
| `REACT_APP_API_URL` | `http://127.0.0.1:5000` | Frontend Dashboard | Base URL for Flask REST API requests |

---

## 6. Documentation Map

Browse the full bilingual documentation suite in the [Documentation Hub](./docs/README.md):

| # | Document (English) | Vietnamese Mirror | Focus |
| :-: | :--- | :--- | :--- |
| 01 | [Getting Started](./docs/en/01-getting-started.md) | [Bắt đầu nhanh](./docs/vi/01-getting-started.md) | Environment setup, simulator & hardware onboarding |
| 02 | [Hardware & PlatformIO](./docs/en/02-hardware-and-platformio.md) | [Phần cứng & PlatformIO](./docs/vi/02-hardware-and-platformio.md) | ESP32-S3 BOM, pinout, calibration, flashing & troubleshooting |
| 03 | [Demo & Operations Runbook](./docs/en/03-demo-and-operations-runbook.md) | [Kịch bản Demo & Vận hành](./docs/vi/03-demo-and-operations-runbook.md) | 5-minute live demo script, fallback playbooks & secrets hygiene |
| 04 | [API & MQTT Reference](./docs/en/04-api-and-mqtt-reference.md) | [Tài liệu API & MQTT](./docs/vi/04-api-and-mqtt-reference.md) | Topics, payload schemas, alert rules, REST endpoints & CLI |
| 05 | [Architecture & ADRs](./docs/en/05-architecture-and-adr.md) | [Kiến trúc & ADR](./docs/vi/05-architecture-and-adr.md) | System diagrams, sequences, firmware lifecycle & ADRs |
| 06 | [Project Technical Report](./docs/en/06-project-report.md) | [Báo cáo kỹ thuật](./docs/vi/06-project-report.md) | Subsystem specifications and hardware validation logs |
| 07 | [Presentation Guide](./docs/en/07-presentation-guide.md) | [Hướng dẫn thuyết trình](./docs/vi/07-presentation-guide.md) | 8-minute slide pacing, speaker notes & Q&A defense matrix |

Additional project references: [CHANGELOG.md](./CHANGELOG.md) | [llms.txt](./llms.txt)

---

## 7. Verification & Testing

Run the automated test suite (`6` pytest test groups in `shared/test_flow.py`) covering telemetry contract validation, boundary rejection, alert evaluation, simulator payloads, `FileStore` + Flask REST API roundtrip, and history limit clamping:

```bash
source .venv/bin/activate
pytest -v shared/test_flow.py
```

Verify the live API and trigger a hardware actuator cue:
```bash
curl -s http://127.0.0.1:5000/api/health
curl -s http://127.0.0.1:5000/api/latest
curl -s -X POST http://127.0.0.1:5000/api/commands \
  -H "Content-Type: application/json" \
  -d '{"buzzer": true, "ms": 800}'
```
