# Changelog

All notable changes to **Desk Buddy** are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [Unreleased]

### Planned
- Multi-node topic partitioning (`deskbuddy/<nodeId>/telemetry`) and dashboard node selector.
- Optional MQTT TLS/auth broker profile for remote cloud deployments.

---

## [3.0.0] - 2026-12-01 — Gen 3: ESP32-S3 Platform & Bilingual Enterprise Documentation

### Added
- **ESP32-S3 DevKitC-1 Native Support (`platformio.ini`, `firmware/desk_buddy/`):**
  - Default PlatformIO environment `desk_buddy_s3` (`board = esp32-s3-devkitc-1`, `BOARD_ESP32_S3=1`, USB CDC enabled) and standalone MQ-135 noise bench environment `02_mq135_s3`.
  - Clean ADC1 pin allocation (`MQ-135 AO = GPIO 4 [ADC1_CH3]`, `MQ-135 DO = GPIO 5`, `LDR = GPIO 1 [ADC1_CH0]`, `DHT11 = GPIO 21`, `Buzzer = GPIO 12`, `LED = GPIO 13`).
  - Dual AO/DO MQ-135 sensing: immediate hardware comparator override (`airRaw = 4095` when `GPIO 5 == LOW`), `30s` heater warmup countdown (`MQ135_WARMUP_MS = 30000`), and factory-calibrated millivolt conversion (`analogReadMilliVolts(4)`).
- **Enterprise Bilingual Documentation Suite (`docs/en/`, `docs/vi/`):**
  - 1:1 mirrored English and Vietnamese documentation organized by Diátaxis + Arc42/ADR (`01-getting-started` through `07-presentation-guide`), central bilingual hub (`docs/README.md`), `README.md` / `README.vi.md`, `CHANGELOG.md`, and AI/RAG index (`llms.txt`).
  - Replaced legacy monolithic markdown files with clean redirect stubs while preserving `docs/progress.tex` as a historical snapshot.

### Changed
- Standardized active hardware documentation exclusively on **ESP32-S3 DevKitC-1** (documented Classic ESP32 migration rationale in `ADR-001`).
- Updated `bridge/simulate.py` CLI documentation with `--gas-alert`, `--digital-air`, `--digital-clean`, and offline stdout fallback behavior.

---

## [2.0.0] - 2026-10-15 — Gen 2: Dual Storage, Non-Blocking Actuators & React Dashboard

### Added
- **Dual Persistence Layer (`shared/store.py`):**
  - `MongoStore` (`MONGO_DB="sensor"`, `MONGO_COLLECTION="telemetry"`, `ts` index, `4000ms` server selection timeout) and automatic zero-config `FileStore` fallback (`data/telemetry.jsonl`, auto-trimmed to `2000` records).
- **Flask REST API (`backend/app.py`):**
  - Five REST endpoints (`/api/health`, `/api/latest`, `/api/history`, `/api/alerts`, `POST /api/commands`) with input validation and `503` broker-unreachable handling.
- **React + MUI + Nivo Dashboard (`Frontend_Dashboard/`):**
  - Three routes (`/`, `/alerts`, `/break`) with 3-second polling (`usePoll`), 4 KPI cards, 4 Nivo line charts, alert history view, and 25/5-minute Pomodoro timer triggering `{"break": true}`.
- **Non-Blocking Firmware State Machine (`serviceActuators()`):**
  - Asynchronous `break` (3-beep cadence `{120, 100, 120, 100, 200, 150}` ms), `buzzer` (`100–10000` ms), and `led` controls without blocking MQTT keepalives.
- **Automated Verification (`shared/test_flow.py`):**
  - Six pytest suites validating telemetry normalization, boundary rejection, threshold alerts, simulator payloads, store/API roundtrip, and `clamp_limit`.

### Changed
- Migrated from early Classic ESP32 prototypes to structured PlatformIO project layout with shared Python telemetry validation (`shared/telemetry.py`).

---

## [1.0.0] - 2026-08-01 — Gen 1: Initial Sensor & MQTT Proof of Concept

### Added
- Initial Classic ESP32 prototype reading DHT11, MQ-135, and LDR sensors and publishing raw JSON frames over MQTT.
- Basic Python MQTT subscriber logging telemetry to console and prototype UI sketches.
