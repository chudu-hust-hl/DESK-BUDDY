🌐 **Language:** **English** | [Tiếng Việt](../vi/07-presentation-guide.md)

[← Documentation Hub](../README.md)

# 07 — Presentation & Defense Guide

> Structured 8-minute presentation outline, slide-by-slide speaker notes, technical Q&A defense matrix, and live handoff checklist for **Desk Buddy** (**ESP32-S3 DevKitC-1**).

The progress deck is [docs/progress.tex](../progress.tex). The final defense deck is [docs/final-presentation.tex](../final-presentation.tex), on the same template. When a pin, threshold, or DHT11 window changes, update both files with this guide. Numbers come from `firmware/desk_buddy/config.h` and `shared/contract.json`:

- Board: **ESP32-S3 DevKitC-1**. DHT11 `GPIO 21`, MQ-135 AO `GPIO 4`, DO `GPIO 5`, LDR `GPIO 1`, buzzer `GPIO 12`, LED `GPIO 13`.
- A valid DHT11 sample is `0–50 °C` and `20–90 %RH`. Outside that window the node keeps the last good sample for `60s`, then publishes `0.0`. The bridge still accepts `humidity` in `[0, 100]`, so `0.0` is stored.
- Alerts: hot `≥ 32`, humid `≥ 80`, air `≥ 1800`, dark `≤ 400`.
- The `[env:02_mq135_s3]` bench averages `32` samples on `GPIO 8`. The node does not use that pin.

---

## 1. Presentation Structure & Timing (8 Minutes)

| Slide | Topic | Target Duration | Primary Visual / Artifact |
| :-: | :--- | :-: | :--- |
| **1** | Problem Statement & Desk Buddy Vision | `0:45` | Title slide + workspace pain points (heat, stuffy air, eye strain, burnout) |
| **2** | End-to-End System Architecture | `1:00` | 4-tier architecture diagram (ESP32-S3 → Mosquitto → Bridge/Store → Flask → React) |
| **3** | Edge Hardware Design (ESP32-S3 DevKitC-1) | `1:15` | Pinout table (`GPIO 21/4/5/1/12/13`), ADC1 rationale, dual MQ-135 AO/DO |
| **4** | Software Stack, Data Contract & Dual Storage | `1:00` | MQTT topics, validation bounds, `MongoStore` vs `FileStore` (`2000` rolling lines) |
| **5** | Live Demonstration (Sensors, Alerts & Pomodoro) | `2:30` | Live React UI (`/`, `/alerts`, `/break`) + physical ESP32-S3 buzzer cue |
| **6** | Verification, Testing & Engineering Trade-Offs | `1:00` | `pytest` 6-suite pass output + non-blocking actuator & resilience highlights |
| **7** | Roadmap & Conclusion | `0:30` | Multi-node scaling, TLS broker hardening, summary takeaways |

---

## 2. Slide-by-Slide Speaker Notes

### Slide 1 — Problem Statement & Vision (`0:45`)
- **Key Message:** Students and engineers spend hours at desks with poor ventilation, dim lighting, and no structured break cues—hurting focus and comfort.
- **Talking Point:** Desk Buddy combines real-time microclimate sensing with physical Pomodoro cues so workspace health is visible and actionable without intrusive phone apps.

### Slide 2 — End-to-End System Architecture (`1:00`)
- **Key Message:** Clean 4-layer decoupling: Edge (**ESP32-S3**), Message Bus (**Mosquitto MQTT :1883**), Ingestion & REST API (**Python/Flask :5000**), and Presentation (**React 18 + Nivo :3000**).
- **Talking Point:** Telemetry flows upward every `5s` on `deskbuddy/node1/telemetry`; actuator commands flow downward on-demand via `deskbuddy/node1/cmd`.

### Slide 3 — Edge Hardware Design (`1:15`)
- **Key Message:** Purpose-built on **ESP32-S3 DevKitC-1** (`desk_buddy_s3`) with zero Wi-Fi/ADC contention.
- **Talking Points:**
  - Analog sensors sit strictly on **ADC1**: `MQ-135 AO` on `GPIO 4` (`ADC1_CH3`) and `LDR` on `GPIO 1` (`ADC1_CH0`).
  - `MQ-135` combines a `30s` heater warmup (`MQ135_WARMUP_MS=30000`), factory-calibrated `analogReadMilliVolts(4)`, and an instant active-LOW hardware comparator override on `GPIO 5` (`airRaw = 4095`).
  - `DHT11` (`GPIO 21`) uses `primeDhtSensor()` on boot, a non-blocking `2500 ms` `serviceDht()` sampler (`0–50 °C` / `20–90 %RH`), a `60s` LKG cache, and `0.0` stale fallback so `airRaw`/`lightRaw` never drop; Buzzer (`GPIO 12`) and LED (`GPIO 13`) remain strictly MQTT command-driven via the non-blocking `millis()` state machine (`hot`/`humid` alerts are evaluated in the backend/dashboard).

### Slide 4 — Data Contract & Dual Storage (`1:00`)
- **Key Message:** Strict validation at the ingestion boundary and zero-friction persistence.
- **Talking Points:**
  - `shared/telemetry.py` enforces physical bounds (`tempC [-40, 80]`, `humidity [0, 100]`, `airRaw/lightRaw [0, 4095]`) and injects UTC `receivedAt`.
  - `shared/store.py` uses **MongoDB** when `MONGO_URI` is configured, and automatically falls back to rolling JSONL (`data/telemetry.jsonl`, max `2000` records) when unset.

### Slide 5 — Live Demonstration (`2:30`)
- Follow the [5-Minute Live Demonstration Script](./03-demo-and-operations-runbook.md#2-5-minute-live-demonstration-script) in condensed form:
  1. Show live KPI cards + 4 Nivo charts updating on `/`.
  2. Cover the LDR (`GPIO 1`) to trigger the `dark` (`<= 400`) alert on `/` and `/alerts`.
  3. Trigger `{"break": true}` from `/break` so the panel hears the ESP32-S3 3-beep chime (`GPIO 12`).

### Slide 6 — Verification & Engineering Trade-Offs (`1:00`)
- **Key Message:** Proven through automated testing (`6` pytest suites in `shared/test_flow.py`) and the DHT11 bench (`01_dht_s3` on `GPIO 21`). The MQ-135 bench `02_mq135_s3` averages `32` samples on `GPIO 8`; the node reads AO `GPIO 4` and DO `GPIO 5`.
- **Talking Point:** Highlight the built-in CLI simulator (`bridge/simulate.py`) that enables full CI testing and offline demo resilience without touching application code.

### Slide 7 — Roadmap & Conclusion (`0:30`)
- **Key Message:** Production-ready foundation with clean extension hooks (`nodeId` topic partitioning, MQTT TLS/auth, calibrated CO₂/VOC sensor upgrades).

---

## 3. Anticipated Q&A Defense Matrix

| Reviewer Question | Concise, Evidence-Backed Answer |
| :--- | :--- |
| **Why ESP32-S3 DevKitC-1, and why `GPIO 1` / `GPIO 4` for analog sensors?** | Both `GPIO 1` (`ADC1_CH0`) and `GPIO 4` (`ADC1_CH3`) belong to **ADC1**, avoiding Wi-Fi RF contention. `DHT11` on `GPIO 21` avoids internal SPI flash and octal PSRAM pins, and native USB-C CDC simplifies flashing and diagnostics. |
| **Why is `airRaw` reported as `0–4095` instead of exact PPM?** | The MQ-135 is a broad-spectrum SnO₂ sensor whose resistance varies with ambient humidity, temperature, and individual heater burn-in. Reporting a factory-calibrated relative index (`analogReadMilliVolts(4)` scaled to `0–4095`) plus an instant LM393 `DO` override (`4095`) is honest and reliable without lab gas calibration chambers. |
| **Does the buzzer block MQTT telemetry while beeping?** | No. `serviceActuators()` uses a non-blocking `millis()` state machine for both the 6-step `break` chime (`{120, 100, 120, 100, 200, 150}` ms) and timed `buzzer` pulses (`100–10000 ms`), keeping `PubSubClient::loop()` responsive. |
| **What happens if MongoDB or Wi-Fi/NTP fails during operation?** | Three built-in fallbacks: (1) unset `MONGO_URI` switches seamlessly to rolling `FileStore` (`2000` records); (2) if NTP fails (`time < 1700000000`), firmware uses uptime `millis()/1000`; (3) if the MQTT broker is down, Flask returns HTTP `503` and `bridge/simulate.py` degrades gracefully to `stdout`. |
| **Why HTTP polling (3s) on the frontend instead of WebSockets?** | Telemetry arrives every `5s`. Polling `/api/latest` and `/api/history?limit=40` every `3s` keeps the Flask backend stateless, simplifies debugging with `curl`, and guarantees <3s visual latency with negligible overhead. |
| **How do you prevent bad sensor data from corrupting charts?** | Two layers: firmware rejects `NaN` and out-of-range DHT11 samples (`0–50 °C`, `20–90 %RH`) in `serviceDht()`, serving a `60s` LKG cache or `0.0` fallback so `airRaw`/`lightRaw` continue uninterrupted, and `shared/telemetry.py` still accepts `humidity` in `[0, 100]` (so the `0.0` fallback is stored) before writing—verified by `shared/test_flow.py`. |

---

## 4. Closing & Live Handoff Checklist

Before stepping up to present:
- [ ] ESP32-S3 powered and past the `30s` MQ-135 warmup window.
- [ ] All 4 local services running (`mosquitto`, `bridge.subscriber`, `backend.app`, `Frontend_Dashboard`).
- [ ] Terminal ready with `python -m bridge.simulate --once --gas-alert` and `pytest -v shared/test_flow.py` in command history.
- [ ] Browser zoomed to `110%` on `http://127.0.0.1:3000/` with `/alerts` and `/break` tabs pre-loaded.
- [ ] Confirm `firmware/desk_buddy/secrets.h` is NOT open on screen during screen-sharing.
