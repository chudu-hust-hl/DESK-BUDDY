🌐 **Language:** **English** | [Tiếng Việt](../vi/03-demo-and-operations-runbook.md)

[← Documentation Hub](../README.md)

# 03 — Demo & Operations Runbook

> Step-by-step pre-flight checklist, 5-minute live demonstration script, failure-mode fallback playbook, and operational secrets hygiene for **Desk Buddy** (**ESP32-S3 DevKitC-1**).

---

## 1. Pre-Demo Readiness Checklist

Execute this checklist **15 minutes before** any live evaluation or stakeholder demo:

- [ ] **Power & Hardware (ESP32-S3 DevKitC-1):** Board connected via USB-C data cable; DHT11 (`GPIO 21`), MQ-135 AO/DO (`GPIO 4`/`GPIO 5`), LDR (`GPIO 1`), Buzzer (`GPIO 12`), and LED (`GPIO 13`) firmly seated.
- [ ] **MQ-135 Pre-Warm:** Power the ESP32-S3 at least 1–2 minutes ahead so the `30s` `MQ135_WARMUP_MS` window finishes and readings stabilize below `airRaw = 1800` in clean air.
- [ ] **Network & Broker:** Host laptop and ESP32-S3 connected to the same 2.4 GHz Wi-Fi hotspot; Mosquitto listening on `0.0.0.0:1883`.
- [ ] **Services Running (4 Panes):**
  1. `mosquitto -p 1883` (or with LAN listener config)
  2. `python -m bridge.subscriber` (confirming `FileStore` or `MongoStore` writes)
  3. `python -m backend.app` (`:5000`)
  4. `npm start` inside `Frontend_Dashboard/` (`:3000`)
- [ ] **Smoke Verification:** `curl -s http://127.0.0.1:5000/api/health` returns `{"ok": true, ...}` and `pytest -v shared/test_flow.py` passes all 6 suites.
- [ ] **Browser Tabs Pre-Opened:** `http://127.0.0.1:3000/` (Dashboard), `/alerts`, and `/break`.

---

## 2. 5-Minute Live Demonstration Script

| Time | Segment | Operator Action | Expected Audience Observation |
| :-: | :--- | :--- | :--- |
| **0:00–0:45** | **1. Hardware & Live Telemetry** | Show the wired **ESP32-S3 DevKitC-1** node and open `http://127.0.0.1:3000/`. Point out the Serial monitor (`115200`) publishing every `5s`. | 4 KPI cards (`tempC`, `humidity`, `airRaw`, `lightRaw`) and 4 Nivo line charts update automatically every `3s`. |
| **0:45–1:45** | **2. Physical Sensor Stimulus** | Cover the LDR (`GPIO 1`) with a hand for 6 seconds; lightly breathe near the DHT11 (`GPIO 21`) or bring a safe VOC source near MQ-135 (`GPIO 4`). | `lightRaw` drops `<= 400`, immediately triggering the `dark` inline alert on `/` and logging an event on `/alerts`. |
| **1:45–2:45** | **3. Alert History & Thresholds** | Navigate to `/alerts`. Review the active alerts panel, threshold rules (`>=32°C`, `>=80%`, `>=1800`, `<=400`), and recent alert history (up to 30 events). | Audience sees deterministic rule evaluation and persistent auditability backed by `data/telemetry.jsonl` or MongoDB. |
| **2:45–3:45** | **4. Bidirectional Control & Pomodoro** | Navigate to `/break` (25 min focus / 5 min break timer). Click **Test Buzzer** (or send `POST /api/commands` with `{"break": true}`). | ESP32-S3 executes the non-blocking 3-beep cadence (`{120, 100, 120, 100, 200, 150}` ms) on `GPIO 12` without interrupting the 5s telemetry cadence. |
| **3:45–4:30** | **5. Comparator Override & Resilience** | Run `python -m bridge.simulate --once --gas-alert` (or trip MQ-135 `DO` on `GPIO 5`). | `airRaw` jumps to `4095` and triggers an immediate `air` alert, demonstrating hardware comparator failover. Note: Buzzer (`GPIO 12`) and LED (`GPIO 13`) remain strictly MQTT command-driven (`deskbuddy/node1/cmd`); `hot`/`humid` alerts are evaluated in the backend/dashboard. |
| **4:30–5:00** | **6. Automated Test Proof** | Run `pytest -v shared/test_flow.py` in terminal. | All `6` test suites pass cleanly in under 2 seconds. |

---

## 3. Offline & Failure-Mode Playbook

| Failure Scenario | Symptom | Immediate Recovery Action |
| :--- | :--- | :--- |
| **Venue Wi-Fi blocks client-to-client traffic** | ESP32-S3 cannot reach laptop Mosquitto (`rc=-2`) | Switch laptop and ESP32-S3 to a personal 2.4 GHz mobile hotspot and update `secrets.h` (or fall back immediately to `python -m bridge.simulate`). |
| **Hardware sensor damaged / unplugged during setup** | DHT11 falls back to `0.0` (after `60s` LKG cache expiry) or ADC reads flat | Note that `desk_buddy_s3` keeps streaming `airRaw` and `lightRaw` even if DHT11 is offline; run `pio run -e 01_dht_s3 -t upload` for isolated DHT11 Serial diagnostics, or launch `python -m bridge.simulate` for live nominal streaming plus `--alert` / `--gas-alert` for alert demos. |
| **MongoDB service down or slow** | `MongoStore` hits `4000 ms` `serverSelectionTimeoutMS` | Unset `MONGO_URI` (`unset MONGO_URI`) and restart `bridge.subscriber` + `backend.app` to run on zero-dependency `FileStore` (`data/telemetry.jsonl`). |
| **Mosquitto broker unavailable** | `POST /api/commands` returns HTTP `503`; simulator cannot publish | Restart `mosquitto -p 1883`. Note: `bridge/simulate.py` automatically falls back to printing JSON payloads to `stdout` when the broker is unreachable. |
| **Frontend shows stale data** | Charts frozen > 10s | Verify `REACT_APP_API_URL` (`http://127.0.0.1:5000`), check `/api/latest` via `curl`, and confirm `bridge.subscriber` is running. |

---

## 4. Operational Security & Secrets Hygiene

1. **Firmware Credentials Isolation:**
   - Keep real Wi-Fi SSID/password and broker IPs strictly inside `firmware/desk_buddy/secrets.h` (ignored by `.gitignore`).
   - Only `firmware/desk_buddy/secrets.example.h` with placeholder values may be tracked in Git.
2. **Environment Variables Over Hardcoding:**
   - Never hardcode `MONGO_URI` credentials into `backend/app.py` or `shared/store.py`; inject them via runtime environment variables.
3. **Local Lab Broker Scope:**
   - Anonymous MQTT (`allow_anonymous true`) is acceptable only on isolated lab/hotspot networks. For shared or internet-facing brokers, enable Mosquitto username/password authentication and TLS (`:8883`).
4. **Input & Command Bounding:**
   - `shared/telemetry.py` drops out-of-range sensor frames before storage.
   - `backend/app.py` validates command payloads and clamps buzzer pulse duration `ms` to `[100, 10000]` to prevent runaway actuator activation.

---

## 5. Verification Commands

Copy-paste health and smoke checks for pre-demo validation:

```bash
# 1. Automated unit & integration tests (6 suites)
pytest -v shared/test_flow.py

# 2. REST API liveness & topic inspection
curl -s http://127.0.0.1:5000/api/health
curl -s http://127.0.0.1:5000/api/latest
curl -s "http://127.0.0.1:5000/api/history?limit=5"
curl -s http://127.0.0.1:5000/api/alerts

# 3. Downstream actuator command tests
curl -s -X POST http://127.0.0.1:5000/api/commands \
  -H "Content-Type: application/json" \
  -d '{"led": true}'

curl -s -X POST http://127.0.0.1:5000/api/commands \
  -H "Content-Type: application/json" \
  -d '{"break": true}'

# 4. Simulator one-shot scenarios
python -m bridge.simulate --once
python -m bridge.simulate --once --alert
python -m bridge.simulate --once --gas-alert
```
