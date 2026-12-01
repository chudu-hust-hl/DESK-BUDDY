🌐 **Language:** **English** | [Tiếng Việt](../vi/01-getting-started.md)

[← Documentation Hub](../README.md)

# 01 — Getting Started

> Get the complete **Desk Buddy** stack running locally in under 5 minutes using the built-in simulator, then connect your **ESP32-S3 DevKitC-1** hardware node.

---

## 1. Prerequisites

| Tool / Component | Minimum Version | Purpose |
| :--- | :--- | :--- |
| **Python** | `3.10+` | Ingestion bridge (`bridge/subscriber.py`), Flask API (`backend/app.py`), simulator, and `pytest` |
| **Node.js & npm** | Node `18+` / npm `9+` | React 18 + MUI 5 + Nivo dashboard (`Frontend_Dashboard/`) |
| **Mosquitto MQTT Broker** | `2.0+` | Local MQTT message bus on TCP port `1883` |
| **PlatformIO CLI / VS Code Extension** | `6.1+` | Optional — required only when flashing **ESP32-S3 DevKitC-1** firmware |
| **MongoDB** *(Optional)* | `6.0+` | Optional — leave `MONGO_URI` unset to use built-in `FileStore` (`data/telemetry.jsonl`) |

Install Mosquitto if not already present:
```bash
# macOS (Homebrew)
brew install mosquitto

# Ubuntu / Debian
sudo apt-get update && sudo apt-get install -y mosquitto mosquitto-clients
```

---

## 2. Repository & Python Environment Setup

1. Clone the repository and enter the workspace:
   ```bash
   git clone <repository-url> DESK-BUDDY
   cd DESK-BUDDY
   ```

2. Create and activate an isolated Python virtual environment, then install dependencies:
   ```bash
   python3 -m venv .venv
   source .venv/bin/activate
   pip install -r requirements.txt
   ```

3. Install frontend dashboard packages:
   ```bash
   cd Frontend_Dashboard
   npm install
   cd ..
   ```

4. *(Optional)* Configure storage mode:
   - **Default (Zero-Config):** Leave `MONGO_URI` unset. Telemetry is persisted to `data/telemetry.jsonl` (auto-trimmed to the latest `2000` records).
   - **MongoDB Mode:** Export `MONGO_URI="mongodb://127.0.0.1:27017"` before starting the bridge and API.

---

## 3. Running with the Built-In Simulator (No Hardware Required)

You can exercise every backend, storage, alert, and dashboard feature without physical sensors by running four lightweight terminals.

### Terminal 1 — Start MQTT Broker (`:1883`)
```bash
mosquitto -p 1883 -v
```

### Terminal 2 — Start MQTT Ingestion Bridge
```bash
source .venv/bin/activate
python -m bridge.subscriber
```
The bridge subscribes to `deskbuddy/node1/telemetry`, validates incoming frames via `shared/telemetry.py`, injects ISO-8601 UTC `receivedAt`, and writes to `FileStore` or `MongoStore`.

### Terminal 3 — Start Flask REST API (`:5000`)
```bash
source .venv/bin/activate
python -m backend.app
```

### Terminal 4 — Start Telemetry Simulator & React Dashboard (`:3000`)
In one terminal, stream nominal telemetry every 5 seconds:
```bash
source .venv/bin/activate
python -m bridge.simulate
```
In another terminal, start the React dashboard:
```bash
cd Frontend_Dashboard
npm start
```

Open `http://127.0.0.1:3000`. The dashboard polls `http://127.0.0.1:5000` every `3000 ms` (`usePoll`) and renders live KPI cards and Nivo trend charts.

To trigger immediate threshold alerts on the dashboard, run a single-shot alert frame:
```bash
python -m bridge.simulate --once --alert
# Or trigger the MQ-135 hardware comparator ceiling (airRaw = 4095):
python -m bridge.simulate --once --gas-alert
```

---

## 4. Connecting Real ESP32-S3 Hardware

When you are ready to replace the simulator with physical **ESP32-S3 DevKitC-1** hardware:

1. **Wire Sensors & Actuators:** Connect DHT11 (`GPIO 21`), MQ-135 AO (`GPIO 4`), MQ-135 DO (`GPIO 5`), LDR (`GPIO 1`), Active Buzzer (`GPIO 12`), and Status LED (`GPIO 13`) as specified in [02 — Hardware & PlatformIO](./02-hardware-and-platformio.md).
2. **Create Local Credentials File:** Copy the template and populate your 2.4 GHz Wi-Fi SSID, password, and host machine's LAN IP running Mosquitto:
   ```bash
   cp firmware/desk_buddy/secrets.example.h firmware/desk_buddy/secrets.h
   ```
   > **Note:** `firmware/desk_buddy/secrets.h` is git-ignored. Never commit real credentials.
3. **Ensure Mosquitto Accepts LAN Connections:** When connecting from an external ESP32-S3 on the same Wi-Fi network, launch Mosquitto with a listener config allowing LAN traffic (`listener 1883 0.0.0.0` and `allow_anonymous true` for local lab networks).
4. **Flash Firmware (`desk_buddy_s3`):**
   ```bash
   pio run -e desk_buddy_s3 -t upload
   pio device monitor -b 115200
   ```
5. **Observe Startup Sequence on Serial (`115200` baud):**
   - `1s` USB CDC wait + `2s` pre-network settle, followed by `primeDhtSensor()` (up to `3` attempts spaced `1200 ms` apart on `GPIO 21`).
   - Wi-Fi `WIFI_STA` association and NTP sync (`pool.ntp.org`, `time.nist.gov`).
   - MQTT connection as `deskbuddy-node1` subscribing to `deskbuddy/node1/cmd` (Buzzer `GPIO 12` and LED `GPIO 13` remain strictly MQTT command-driven).
   - `30s` MQ-135 heater warmup countdown (`MQ135_WARMUP_MS = 30000`) while publishing telemetry every `5000 ms` (with `serviceDht()` sampling every `2500 ms`, `60s` LKG cache, and `0.0` stale fallback).

---

## 5. Verifying the End-to-End Pipeline

Run the automated verification suite (`6` pytest test groups) and live endpoint checks:

```bash
# 1. Automated contract, alert, storage, and Flask API tests
source .venv/bin/activate
pytest -v shared/test_flow.py

# 2. Check API health and active MQTT topics
curl -s http://127.0.0.1:5000/api/health

# 3. Verify latest persisted telemetry and active alerts
curl -s http://127.0.0.1:5000/api/latest

# 4. Send a downstream actuator command to ESP32-S3 (800 ms buzzer pulse)
curl -s -X POST http://127.0.0.1:5000/api/commands \
  -H "Content-Type: application/json" \
  -d '{"buzzer": true, "ms": 800}'
```

**Expected Result:**
- `pytest` passes all `6` test suites with `0` failures.
- `/api/health` returns `{"ok": true, "nodeId": "node1", ...}`.
- `/api/latest` returns a non-null `data` payload with `receivedAt` and computed `alerts`.
- `POST /api/commands` returns `{"ok": true, "topic": "deskbuddy/node1/cmd", ...}` and triggers the physical buzzer on `GPIO 12` (when ESP32-S3 is online).
