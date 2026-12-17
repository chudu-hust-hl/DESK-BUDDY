# Project Memory — DESK-BUDDY

## Confirmed Documentation Conventions (2026-12-01)
- **Bilingual Standard:** 1:1 mirrored English (`README.md`, `docs/en/*`) and Vietnamese (`README.vi.md`, `docs/vi/*`) documentation following Diátaxis + Arc42 + ADR + Keep a Changelog.
- **Legacy Docs Policy (1A):** Legacy root-level files inside `docs/` (`BAO_CAO.md`, `DEMO.md`, `PLATFORMIO_GUIDE.md`, `dan-y.md`) are maintained as lightweight bilingual redirect stubs to preserve link compatibility.
- **Active Hardware Platform (ESP32-S3 Only):** All active documentation targets **ESP32-S3 DevKitC-1** exclusively (`DHT11=GPIO 21`, `MQ-135 AO=GPIO 4 [ADC1_CH3]`, `MQ-135 DO=GPIO 5`, `LDR AO=GPIO 1 [ADC1_CH0]`, `Buzzer=GPIO 12`, `LED=GPIO 13`, `MQ135_WARMUP_MS=30000`, `platformio.ini` envs `desk_buddy_s3` and `02_mq135_s3`). Migration away from Classic ESP32 is recorded only as historical context in `ADR-001` and `CHANGELOG.md`.
- **Presentation Source:** `docs/progress.tex` is the current beamer deck (ESP32-S3 pins, DHT11 `0–50 °C` / `20–90 %RH`). Keep it aligned with `docs/{en,vi}/07-presentation-guide.md` and `firmware/desk_buddy/config.h`.
