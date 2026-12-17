# Desk Buddy — Bilingual Documentation Hub

🌐 **Root Overviews:** [English (`README.md`)](../README.md) | [Tiếng Việt (`README.vi.md`)](../README.vi.md)

Welcome to the central documentation portal for **Desk Buddy** (ESP32-S3 DevKitC-1 IoT workspace monitor & Pomodoro companion). Every document below is maintained with **strict 1:1 structural parity** between English (`docs/en/`) and Vietnamese (`docs/vi/`).

---

## Documentation Architecture (Diátaxis + Arc42 / ADR)

This documentation suite follows the **Diátaxis** framework combined with **Arc42 / ADR** engineering records so every audience—new developers, hardware engineers, demo operators, and reviewers—finds the exact artifact they need:

| Quadrant / Layer | Purpose | Documents |
| :--- | :--- | :--- |
| **Tutorials** *(Learning-oriented)* | Get the full stack running end-to-end in under 5 minutes | `01-getting-started.md` |
| **How-To Guides** *(Task-oriented)* | Wire ESP32-S3 hardware, flash firmware, and execute live demos | `02-hardware-and-platformio.md`, `03-demo-and-operations-runbook.md` |
| **Reference** *(Information-oriented)* | Exact MQTT topics, JSON schemas, REST endpoints, CLI flags, env vars | `04-api-and-mqtt-reference.md` |
| **Explanation & Arc42/ADR** *(Understanding-oriented)* | Architecture diagrams, sequence flows, and formal trade-off ADRs | `05-architecture-and-adr.md` |
| **Academic & Delivery** *(Reporting & Defense)* | Formal subsystem technical report and 8-minute presentation defense guide | `06-project-report.md`, `07-presentation-guide.md` |

---

## Complete Bilingual Index

| # | Category | English (`docs/en/`) | Tiếng Việt (`docs/vi/`) | Scope |
| :-: | :--- | :--- | :--- | :--- |
| **01** | Tutorial | [01 — Getting Started](./en/01-getting-started.md) | [01 — Bắt đầu nhanh](./vi/01-getting-started.md) | Prerequisites, Python venv, simulator mode, ESP32-S3 setup & end-to-end verification |
| **02** | How-To | [02 — Hardware & PlatformIO](./en/02-hardware-and-platformio.md) | [02 — Phần cứng & PlatformIO](./vi/02-hardware-and-platformio.md) | ESP32-S3 DevKitC-1 BOM, pinout, MQ-135 30s warmup/AO+DO calibration, flashing & troubleshooting |
| **03** | Runbook | [03 — Demo & Operations Runbook](./en/03-demo-and-operations-runbook.md) | [03 — Kịch bản Demo & Vận hành](./vi/03-demo-and-operations-runbook.md) | Pre-demo checklist, 5-minute live demo script, offline fallback playbook & secrets hygiene |
| **04** | Reference | [04 — API & MQTT Reference](./en/04-api-and-mqtt-reference.md) | [04 — Tài liệu API & MQTT](./vi/04-api-and-mqtt-reference.md) | MQTT topics, validation bounds, dual storage, alert thresholds, 5 Flask endpoints & CLI |
| **05** | Architecture | [05 — Architecture & ADRs](./en/05-architecture-and-adr.md) | [05 — Kiến trúc & ADR](./vi/05-architecture-and-adr.md) | Context/container diagrams, sequence flows, non-blocking firmware lifecycle & ADR-001..003 |
| **06** | Report | [06 — Project Technical Report](./en/06-project-report.md) | [06 — Báo cáo kỹ thuật](./vi/06-project-report.md) | Executive summary, 4-subsystem engineering breakdown & hardware validation log |
| **07** | Defense | [07 — Presentation Guide](./en/07-presentation-guide.md) | [07 — Hướng dẫn thuyết trình](./vi/07-presentation-guide.md) | 8-minute presentation pacing, slide-by-slide speaker notes & Q&A defense matrix |

---

## Additional Repository Artifacts

- **Release History:** [CHANGELOG.md](../CHANGELOG.md) (Keep a Changelog 1.1.0: Gen 1 → Gen 2 → Gen 3 ESP32-S3)
- **AI / RAG Discovery Index:** [llms.txt](../llms.txt)
- **Beamer decks:** [docs/progress.tex](./progress.tex) *(design-and-build talk)* and [docs/final-presentation.tex](./final-presentation.tex) *(final defense)*. Keep pins and thresholds aligned with `firmware/desk_buddy/config.h` and the presentation guide.
