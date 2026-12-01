🌐 **Language:** **English** | [Tiếng Việt](../vi/04-api-and-mqtt-reference.md)

[← Documentation Hub](../README.md)

# 04 — API & MQTT Reference

> Authoritative contract specification for **Desk Buddy** MQTT topics, telemetry validation rules, dual persistence, alert thresholds, Flask REST API endpoints, simulator CLI, and environment variables.

---

## 1. MQTT Messaging Contract

| Direction | Topic | QoS | Retain | Cadence / Trigger | Producer → Consumer |
| :--- | :--- | :-: | :-: | :--- | :--- |
| **Uplink (Telemetry)** | `deskbuddy/node1/telemetry` | `0` | `false` | Every `5000 ms` (`PUBLISH_MS`) | ESP32-S3 (`deskbuddy-node1`) or Simulator → `bridge/subscriber.py` |
| **Downlink (Command)** | `deskbuddy/node1/cmd` | `0` | `false` | On-demand via REST API / UI | `backend/app.py` → ESP32-S3 (`deskbuddy-node1`) |

### Telemetry Payload Schema (`deskbuddy/node1/telemetry`)
```json
{
  "nodeId": "node1",
  "ts": 1735689600,
  "tempC": 27.4,
  "humidity": 58.2,
  "airRaw": 640,
  "lightRaw": 2150
}
```

| Field | Type | Unit / Scale | Description |
| :--- | :--- | :--- | :--- |
| `nodeId` | `string` | — | Non-empty device identifier (default `"node1"`) |
| `ts` | `integer` | Seconds | Unix UTC timestamp from NTP (`pool.ntp.org` / `time.nist.gov`), or fallback uptime `millis()/1000` when `time < 1700000000` |
| `tempC` | `float` | `°C` (1 decimal) | Ambient temperature from DHT11 (`GPIO 21`; `60s` LKG cache or `0.0` stale fallback so `airRaw`/`lightRaw` never drop) |
| `humidity` | `float` | `%RH` (1 decimal) | Relative humidity from DHT11 (`GPIO 21`; `60s` LKG cache or `0.0` stale fallback) |
| `airRaw` | `integer` | `0–4095` | Uncalibrated relative MQ-135 ADC index (`GPIO 4`, higher = worse air; `4095` on `GPIO 5` DO LOW override) |
| `lightRaw` | `integer` | `0–4095` | 12-bit LDR ADC reading (`GPIO 1`, higher = brighter) |

### Command Payload Schema (`deskbuddy/node1/cmd`)
```json
{
  "buzzer": true,
  "ms": 800,
  "led": true,
  "break": false
}
```
At least one action key (`buzzer`, `led`, or `break`) is required. `ms` is optional (default `800`, clamped to `[100, 10000]` ms).

---

## 2. Payload Validation & Storage Persistence

### Validation Rules (`shared/telemetry.py`)
Every incoming telemetry message is normalized and validated before storage. Invalid payloads are rejected and logged without crashing the subscriber:

| Field | Valid Condition | On Failure |
| :--- | :--- | :--- |
| `nodeId` | Non-blank string | Reject frame |
| `ts` | Valid numeric timestamp | Reject frame |
| `tempC` | `-40.0 <= tempC <= 80.0` | Reject frame |
| `humidity` | `0.0 <= humidity <= 100.0` | Reject frame |
| `airRaw` | `0 <= airRaw <= 4095` | Reject frame |
| `lightRaw` | `0 <= lightRaw <= 4095` | Reject frame |

Upon acceptance, `shared/telemetry.py` injects `"receivedAt"` as an ISO-8601 UTC timestamp string (e.g., `"2026-12-01T06:30:00+00:00"`).

### Dual Storage Backends (`shared/store.py`)

| Backend | Activation Condition | Configuration & Retention |
| :--- | :--- | :--- |
| **`MongoStore`** | `MONGO_URI` is set (non-empty) | Connects to `MONGO_DB` (`sensor`) / `MONGO_COLLECTION` (`telemetry`), `serverSelectionTimeoutMS=4000`, creates index on `ts` |
| **`FileStore`** | `MONGO_URI` is unset / empty | Appends JSON lines to `DATA_FILE` (`data/telemetry.jsonl`); automatically trims to the latest **`2000`** records |

---

## 3. Alert Thresholds & Event Schema

Alerts are evaluated deterministically on validated telemetry records:

| Alert Key | Metric | Trigger Condition | Meaning |
| :--- | :--- | :--- | :--- |
| **`hot`** | `tempC` | `tempC >= 32` | Workspace temperature too high |
| **`humid`** | `humidity` | `humidity >= 80` | Workspace humidity too high |
| **`air`** | `airRaw` | `airRaw >= 1800` | Elevated VOC/gas level or MQ-135 `DO` comparator override (`4095`) |
| **`dark`** | `lightRaw` | `lightRaw <= 400` | Insufficient desk lighting |

Each alert entry returned by `/api/latest` and `/api/alerts` includes its rule key, metric value, threshold, and message/timestamp context for direct rendering in the React dashboard.

---

## 4. Flask REST API Reference

Base URL: `http://127.0.0.1:5000` (`backend/app.py`, CORS enabled for React dashboard on `:3000`).

### 4.1 GET /api/health

Check API liveness and active MQTT topic bindings.

- **Response (`200 OK`):**
  ```json
  {
    "ok": true,
    "nodeId": "node1",
    "topics": {
      "telemetry": "deskbuddy/node1/telemetry",
      "cmd": "deskbuddy/node1/cmd"
    }
  }
  ```

### 4.2 GET /api/latest

Fetch the most recent persisted telemetry document and its currently active alerts.

- **Response (`200 OK`):**
  ```json
  {
    "data": {
      "nodeId": "node1",
      "ts": 1735689600,
      "tempC": 27.4,
      "humidity": 58.2,
      "airRaw": 640,
      "lightRaw": 2150,
      "receivedAt": "2026-12-01T06:30:00+00:00"
    },
    "alerts": []
  }
  ```
- When no records exist yet, `"data"` is `null` and `"alerts"` is `[]`.

### 4.3 GET /api/history

Retrieve historical telemetry records in chronological order (oldest → newest) for charting.

- **Query Parameters:**
  | Parameter | Type | Default | Constraints |
  | :--- | :--- | :-: | :--- |
  | `limit` | `integer` | `50` | Clamped via `clamp_limit` to `[1, 500]` |
- **Example:** `GET /api/history?limit=40` *(used by the React dashboard, which plots the latest 20 points)*
- **Response (`200 OK`):**
  ```json
  {
    "data": [
      { "nodeId": "node1", "ts": 1735689595, "tempC": 27.3, "humidity": 58.0, "airRaw": 635, "lightRaw": 2140, "receivedAt": "..." },
      { "nodeId": "node1", "ts": 1735689600, "tempC": 27.4, "humidity": 58.2, "airRaw": 640, "lightRaw": 2150, "receivedAt": "..." }
    ]
  }
  ```

### 4.4 GET /api/alerts

Retrieve currently active alerts, recent alert history (up to `30` events scanned from the latest `100` telemetry records, newest first), and configured thresholds.

- **Response (`200 OK`):**
  ```json
  {
    "active": [],
    "recent": [],
    "thresholds": {
      "hot": 32,
      "humid": 80,
      "air": 1800,
      "dark": 400
    }
  }
  ```

### 4.5 POST /api/commands

Publish a downstream actuator command to `deskbuddy/node1/cmd`.

- **Request Body (`application/json`):**
  | Field | Type | Required | Constraints / Behavior |
  | :--- | :--- | :-: | :--- |
  | `buzzer` | `boolean` | Optional* | Strictly MQTT command-driven: pulses `GPIO 12` for `ms` milliseconds |
  | `led` | `boolean` | Optional* | Strictly MQTT command-driven: sets `GPIO 13` `HIGH` (`true`) or `LOW` (`false`) |
  | `break` | `boolean` | Optional* | Triggers non-blocking 3-beep Pomodoro break pattern (`{120, 100, 120, 100, 200, 150}` ms) |
  | `ms` | `integer` | Optional | Buzzer pulse duration, default `800`, clamped `[100, 10000]` |
  *\*At least one of `buzzer`, `led`, or `break` must be supplied.*
- **Status Codes:**
  - `200 OK`: `{"ok": true, "topic": "deskbuddy/node1/cmd", "command": {"buzzer": true, "ms": 800}}`
  - `400 Bad Request`: Missing/invalid JSON or unsupported command fields
  - `503 Service Unavailable`: MQTT broker unreachable

---

## 5. Simulator CLI Reference

Run `python -m bridge.simulate [FLAGS]` to publish synthetic telemetry without physical hardware. If the MQTT broker is unreachable, the simulator automatically falls back to printing generated JSON frames to `stdout`.

| Flag | Behavior / Payload Override |
| :--- | :--- |
| *(no flags)* | Continuous publishing every `5s` with nominal desk microclimate values |
| `--once` | Publish a single telemetry frame and exit |
| `--alert` | Injects multi-alert values: `tempC = 34.0`, `airRaw = 2200`, `lightRaw = 200` |
| `--gas-alert` / `--digital-air` | Simulates MQ-135 `DO` comparator trigger: `airRaw = 4095` |
| `--digital-clean` | Simulates clean digital air floor: `airRaw = 0` |

---

## 6. Environment Variables Reference

| Variable | Default | Used By | Description |
| :--- | :--- | :--- | :--- |
| `MQTT_HOST` | `127.0.0.1` | `bridge/subscriber.py`, `bridge/simulate.py`, `backend/app.py` | MQTT broker hostname or IP address |
| `MQTT_PORT` | `1883` | `bridge/subscriber.py`, `bridge/simulate.py`, `backend/app.py` | MQTT broker TCP port |
| `MONGO_URI` | *(empty)* | `shared/store.py` | MongoDB URI; when unset, `FileStore` is selected automatically |
| `MONGO_DB` | `sensor` | `shared/store.py` | Target MongoDB database name |
| `MONGO_COLLECTION` | `telemetry` | `shared/store.py` | Target MongoDB collection name (indexed on `ts`) |
| `DATA_FILE` | `data/telemetry.jsonl` | `shared/store.py` | File path for rolling JSONL storage (max `2000` lines) |
| `REACT_APP_API_URL` | `http://127.0.0.1:5000` | `Frontend_Dashboard/` | Base URL used by React `usePoll` and command actions |
