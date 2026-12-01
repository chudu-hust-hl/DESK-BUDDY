# Bilingual Enterprise Documentation Refactoring (`DESK-BUDDY`)

## Goal
Refactor and upgrade all project documentation into 1:1 mirrored **English** (`README.md`, `docs/en/*`) and **Vietnamese** (`README.vi.md`, `docs/vi/*`) enterprise-grade suites following **Diátaxis + Arc42 + ADR + Keep a Changelog**, aligned exclusively to the **ESP32-S3 DevKitC-1** hardware platform and live backend/MQTT/frontend contracts.

## Confirmed Architectural Decisions
- **1A (Entrypoints & Legacy Docs):** Root `README.md` in English + `README.vi.md` in Vietnamese; legacy `docs/{BAO_CAO,DEMO,PLATFORMIO_GUIDE,dan-y}.md` converted to clean bilingual redirect stubs.
- **2 (ESP32-S3 Only):** Document **ESP32-S3 DevKitC-1** exclusively as the active hardware platform (`DHT11=GPIO 21`, `MQ-135 AO=GPIO 4 [ADC1_CH3]`, `MQ-135 DO=GPIO 5`, `LDR=GPIO 1 [ADC1_CH0]`, `Buzzer=GPIO 12`, `LED=GPIO 13`, `MQ135_WARMUP_MS=30000`, `platformio.ini` envs `desk_buddy_s3` & `02_mq135_s3`); mention Classic ESP32 migration only as historical context in `ADR-001` and `CHANGELOG.md`.
- **3A (Presentation Source):** Preserve `docs/progress.tex` untouched as a historical snapshot; deliver updated EN/VI speaker scripts in `docs/{en,vi}/07-presentation-guide.md`.

## Tasks
- [x] **Phase 0:** Checkout isolated branch `feat/docs-bilingual-enterprise-20261201` and create `docs-bilingual-refactor.md`.
- [x] **Phase 0.5:** Initialize `.agents/` context scaffold (`MEMORY.md`, `project-overview.md`).
- [x] **Phase 1 (`explorer-agent`):** Extract ground-truth fact sheet across `firmware/`, `shared/`, `bridge/`, `backend/`, and `Frontend_Dashboard/` into `<ArtifactDir>/scratch/fact_sheet.md`.
- [x] **Phase 2A (`documentation-writer` Worker A):** Author English enterprise suite (`README.md`, `CHANGELOG.md`, `llms.txt`, `docs/README.md`, `docs/en/01..07-*.md`).
- [x] **Phase 2B (`documentation-writer` Worker B):** Author Vietnamese enterprise suite (`README.vi.md`, `docs/vi/01..07-*.md`) and convert legacy `docs/{BAO_CAO,DEMO,PLATFORMIO_GUIDE,dan-y}.md` to bilingual redirect stubs.
- [x] **Phase 3 (`qa-automation-engineer`):** Run automated bilingual parity/link/ESP32-S3-drift validator, `verify-deliverable.sh` (`120s` timeout), and `pytest shared/test_flow.py`.
- [x] **Phase 4 (`orchestrator`):** Record Execution & Resilience Metrics, mark Phase X complete, commit on feature branch, and stop for Human Merge Gate.

## Phase X: Verification Checklist
- [x] 100% file and heading parity between `docs/en/*` and `docs/vi/*` (8/8 pairs exact `H1/H2/H3`)
- [x] Zero broken relative Markdown links (99/99 relative links verified)
- [x] Zero stale Classic ESP32 pinouts presented as current wiring (19/19 active docs verified)
- [x] All `.md` and `.txt` deliverables pass `verify-deliverable.sh` (`120s` timeout)
- [x] `pytest shared/test_flow.py` passes with 0 regressions (6/6 passed in 0.14s)

## ✅ PHASE X COMPLETE
- Bilingual Parity & Link QA: ✅ 8/8 Gates Pass (0 defects)
- Deliverable Integrity (`verify-deliverable.sh`): ✅ 24/24 Pass
- Regression Tests (`pytest shared/test_flow.py`): ✅ 6/6 Pass
- Date: 2026-12-01
