# Project Overview — DESK-BUDDY

## Architecture Summary
Smart Desk Health & Environmental Monitoring IoT node built around an **ESP32-S3 DevKitC-1** microcontroller, MQTT telemetry/command bridge, Python Flask REST API, dual-backend storage (local JSONL / MongoDB Atlas), and a React web dashboard.

## Auto-Detected Stack & Manifests
- **Embedded Firmware (`platformio.ini`, `firmware/`):** PlatformIO (`espressif32`, `esp32-s3-devkitc-1`, Arduino framework; envs `desk_buddy_s3`, `01_dht_s3`, `02_mq135_s3`), `adafruit/DHT sensor library`, `adafruit/Adafruit Unified Sensor`, `knolleary/PubSubClient`.
- **MQTT Bridge & Simulator (`bridge/requirements.txt`, `bridge/`):** Python 3, `paho-mqtt`, `pymongo` (`subscriber.py`, `simulate.py`).
- **REST API Backend (`backend/requirements.txt`, `backend/app.py`):** Python 3, Flask, `flask-cors`, `paho-mqtt` (port `5000`).
- **Shared Contract & Tests (`shared/`):** `contract.json`, `telemetry.py`, `store.py`, `test_flow.py` (`pytest`).
- **Frontend Dashboard (`Frontend_Dashboard/package.json`, `Frontend_Dashboard/src/`):** React web application (port `3000`) polling Flask REST endpoints.
