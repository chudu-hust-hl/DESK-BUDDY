import contextlib
import io
import os
import tempfile
from pathlib import Path
from types import SimpleNamespace

import pytest

ROOT = Path(__file__).resolve().parent.parent
os.environ["MONGO_URI"] = ""
os.environ["DATA_FILE"] = str(Path(tempfile.mkdtemp()) / "telemetry.jsonl")

from shared.store import FileStore, open_store
from shared.telemetry import CONTRACT, alerts_for, clamp_limit, normalize
from bridge.subscriber import handle
from bridge.simulate import sample

import backend.app as api


def test_contract_pins_and_schema():
    """Verify hardware pinout contract and payload schemas."""
    # DHT11 GPIO 27 verification
    assert CONTRACT["pins"]["dht11Data"]["gpio"] == 27
    assert CONTRACT["pins"]["dht11Data"]["bus"] == "digital"
    assert "GPIO 27" in CONTRACT["pins"]["dht11Data"]["note"]

    # MQ-135 GPIO 4 verification (ADC2 contention & DO digital threshold trigger)
    assert CONTRACT["pins"]["mq135"]["gpio"] == 4
    assert "ADC2" in CONTRACT["pins"]["mq135"]["bus"]
    assert "digital" in CONTRACT["pins"]["mq135"]["bus"]
    assert "ADC2" in CONTRACT["pins"]["mq135"]["note"]
    assert "DO" in CONTRACT["pins"]["mq135"]["note"]
    assert "Wi-Fi" in CONTRACT["pins"]["mq135"]["note"]
    assert CONTRACT["pins"]["mq135Ao"]["gpio"] == 4
    assert CONTRACT["pins"]["mq135Ao"]["bus"] == "ADC2"

    # Other peripherals pinout
    assert CONTRACT["pins"]["ldrAo"]["gpio"] == 35
    assert CONTRACT["pins"]["ldrAo"]["bus"] == "ADC1"
    assert CONTRACT["pins"]["buzzer"]["gpio"] == 25
    assert CONTRACT["pins"]["led"]["gpio"] == 26

    # Payload contract keys
    expected_payload_keys = {"nodeId", "ts", "tempC", "humidity", "airRaw", "lightRaw"}
    assert set(CONTRACT["payload"].keys()) == expected_payload_keys

    # Threshold configuration keys
    expected_thresholds = {"tempHighC": 32, "humidityHigh": 80, "airHighRaw": 1800, "lightLowRaw": 400}
    for k, v in expected_thresholds.items():
        assert CONTRACT["thresholds"][k] == v


def test_normalize_valid_and_boundaries():
    """Verify payload normalization, valid bounds, and digital threshold triggers."""
    # Valid analog reading
    good = normalize(
        {"nodeId": "node1", "ts": 1710000000, "tempC": 27.4, "humidity": 61, "airRaw": 412, "lightRaw": 1800}
    )
    assert good is not None
    assert good["tempC"] == 27.4
    assert good["airRaw"] == 412

    # MQ-135 digital threshold trigger (active-low comparator output mapped to 4095)
    digital_triggered = normalize(
        {"nodeId": "node1", "ts": 1710000001, "tempC": 25.0, "humidity": 50.0, "airRaw": 4095, "lightRaw": 1500}
    )
    assert digital_triggered is not None
    assert digital_triggered["airRaw"] == 4095

    # MQ-135 digital clean state (normal clean air comparator output mapped to 0)
    digital_clean = normalize(
        {"nodeId": "node1", "ts": 1710000002, "tempC": 25.0, "humidity": 50.0, "airRaw": 0, "lightRaw": 1500}
    )
    assert digital_clean is not None
    assert digital_clean["airRaw"] == 0

    # Sensor boundaries (temperature -40 to 80 C, humidity 0 to 100%, ADC 0 to 4095)
    assert normalize({"nodeId": "n1", "ts": 1, "tempC": -40.0, "humidity": 0.0, "airRaw": 0, "lightRaw": 0}) is not None
    assert normalize({"nodeId": "n1", "ts": 1, "tempC": 80.0, "humidity": 100.0, "airRaw": 4095, "lightRaw": 4095}) is not None

    # Rejection of out-of-bound airRaw
    assert normalize({"nodeId": "n1", "ts": 1, "tempC": 25, "humidity": 50, "airRaw": -1, "lightRaw": 1000}) is None
    assert normalize({"nodeId": "n1", "ts": 1, "tempC": 25, "humidity": 50, "airRaw": 4096, "lightRaw": 1000}) is None

    # Rejection of out-of-bound tempC and humidity
    assert normalize({"nodeId": "n1", "ts": 1, "tempC": -40.1, "humidity": 50, "airRaw": 500, "lightRaw": 1000}) is None
    assert normalize({"nodeId": "n1", "ts": 1, "tempC": 80.1, "humidity": 50, "airRaw": 500, "lightRaw": 1000}) is None
    assert normalize({"nodeId": "n1", "ts": 1, "tempC": 25, "humidity": -0.1, "airRaw": 500, "lightRaw": 1000}) is None
    assert normalize({"nodeId": "n1", "ts": 1, "tempC": 25, "humidity": 100.1, "airRaw": 500, "lightRaw": 1000}) is None

    # Rejection of malformed / missing payloads
    assert normalize(None) is None
    assert normalize({}) is None
    assert normalize("not a dict") is None
    assert normalize({"nodeId": "", "ts": 1, "tempC": 25, "humidity": 50, "airRaw": 500, "lightRaw": 1000}) is None
    assert normalize({"nodeId": "   ", "ts": 1, "tempC": 25, "humidity": 50, "airRaw": 500, "lightRaw": 1000}) is None
    assert normalize({"tempC": 27}) is None


def test_alert_thresholds_logic():
    """Verify alert code generation across all sensor thresholds including MQ-135 DO."""
    thresholds = CONTRACT["thresholds"]

    # 1. MQ-135 digital alert trigger (airRaw = 4095)
    doc_air_triggered = {"tempC": 25.0, "humidity": 50.0, "airRaw": 4095, "lightRaw": 1000}
    alerts = alerts_for(doc_air_triggered)
    assert len(alerts) == 1
    assert alerts[0]["code"] == "air"
    assert alerts[0]["field"] == "airRaw"
    assert alerts[0]["value"] == 4095
    assert alerts[0]["threshold"] == thresholds["airHighRaw"]

    # 2. MQ-135 digital clean state (airRaw = 0)
    doc_air_clean = {"tempC": 25.0, "humidity": 50.0, "airRaw": 0, "lightRaw": 1000}
    assert alerts_for(doc_air_clean) == []

    # 3. MQ-135 analog boundary (threshold = 1800)
    assert any(a["code"] == "air" for a in alerts_for({"tempC": 25, "humidity": 50, "airRaw": 1800, "lightRaw": 1000}))
    assert not any(a["code"] == "air" for a in alerts_for({"tempC": 25, "humidity": 50, "airRaw": 1799, "lightRaw": 1000}))

    # 4. DHT11 temperature boundary (threshold = 32 C)
    assert any(a["code"] == "hot" for a in alerts_for({"tempC": 32.0, "humidity": 50, "airRaw": 500, "lightRaw": 1000}))
    assert not any(a["code"] == "hot" for a in alerts_for({"tempC": 31.9, "humidity": 50, "airRaw": 500, "lightRaw": 1000}))

    # 5. DHT11 humidity boundary (threshold = 80%)
    assert any(a["code"] == "humid" for a in alerts_for({"tempC": 25, "humidity": 80.0, "airRaw": 500, "lightRaw": 1000}))
    assert not any(a["code"] == "humid" for a in alerts_for({"tempC": 25, "humidity": 79.9, "airRaw": 500, "lightRaw": 1000}))

    # 6. LDR light boundary (threshold = 400)
    assert any(a["code"] == "dark" for a in alerts_for({"tempC": 25, "humidity": 50, "airRaw": 500, "lightRaw": 400}))
    assert not any(a["code"] == "dark" for a in alerts_for({"tempC": 25, "humidity": 50, "airRaw": 500, "lightRaw": 401}))

    # 7. Simultaneous triggers (all 4 alerts active)
    all_triggered = alerts_for({"tempC": 34.0, "humidity": 85.0, "airRaw": 4095, "lightRaw": 200})
    assert {a["code"] for a in all_triggered} == {"hot", "humid", "air", "dark"}

    # 8. Empty / None document
    assert alerts_for(None) == []
    assert alerts_for({}) == []


def test_bridge_simulate_sample():
    """Verify simulation helper creates conformant payloads for both digital and analog modes."""
    # Analog sample
    payload_analog = sample(temp_c=26.5, humidity=55.0, air_raw=650, light_raw=1200)
    assert normalize(payload_analog) is not None
    assert alerts_for(payload_analog) == []

    # Digital alert sample (airRaw = 4095)
    payload_gas_alert = sample(temp_c=26.5, humidity=55.0, air_raw=4095, light_raw=1200)
    normalized_alert = normalize(payload_gas_alert)
    assert normalized_alert is not None
    assert normalized_alert["airRaw"] == 4095
    assert any(a["code"] == "air" for a in alerts_for(normalized_alert))

    # Digital clean sample (airRaw = 0)
    payload_gas_clean = sample(temp_c=26.5, humidity=55.0, air_raw=0, light_raw=1200)
    normalized_clean = normalize(payload_gas_clean)
    assert normalized_clean is not None
    assert normalized_clean["airRaw"] == 0
    assert alerts_for(normalized_clean) == []


def test_store_and_api_roundtrip():
    """Verify end-to-end telemetry ingestion, storage, alerts, and Flask REST endpoints."""
    store = open_store()
    assert isinstance(store, FileStore)

    # Ingest clean telemetry
    store.insert(normalize({"nodeId": "node1", "ts": 100, "tempC": 27.0, "humidity": 50.0, "airRaw": 0, "lightRaw": 1500}))

    # Ingest full-alert telemetry (with MQ-135 digital trigger 4095)
    store.insert(normalize({"nodeId": "node1", "ts": 200, "tempC": 34.0, "humidity": 82.0, "airRaw": 4095, "lightRaw": 200}))
    api.store = store

    client = api.app.test_client()

    # /api/health
    health_res = client.get("/api/health")
    assert health_res.status_code == 200
    health_data = health_res.get_json()
    assert health_data["ok"] is True
    assert health_data["nodeId"] == CONTRACT["nodeId"]
    assert health_data["topics"] == CONTRACT["topics"]

    # /api/latest
    latest = client.get("/api/latest")
    assert latest.status_code == 200
    body = latest.get_json()
    assert body["data"]["ts"] == 200
    assert body["data"]["airRaw"] == 4095
    codes = {item["code"] for item in body["alerts"]}
    assert codes == {"hot", "humid", "air", "dark"}

    # /api/history
    history = client.get("/api/history?limit=1")
    assert history.status_code == 200
    assert history.get_json()["data"][0]["ts"] == 200

    # /api/alerts
    alerts_res = client.get("/api/alerts")
    assert alerts_res.status_code == 200
    alerts_data = alerts_res.get_json()
    assert alerts_data["active"]
    assert any(a["code"] == "air" and a["value"] == 4095 for a in alerts_data["active"])
    assert alerts_data["thresholds"]["tempHighC"] == 32
    assert alerts_data["thresholds"]["airHighRaw"] == 1800

    # /api/commands validation
    empty_cmd = client.post("/api/commands", json={})
    assert empty_cmd.status_code == 400
    assert "error" in empty_cmd.get_json()

    # MQTT Bridge subscriber handling
    printed = io.StringIO()
    message = SimpleNamespace(
        topic=CONTRACT["topics"]["telemetry"],
        payload=b'{"nodeId":"node1","ts":300,"tempC":27.0,"humidity":40.0,"airRaw":4095,"lightRaw":1000}',
    )
    with contextlib.redirect_stdout(printed):
        handle(message, store)
    assert '"airRaw": 4095' in printed.getvalue()

    saved = [row for row in store.history(10) if row["ts"] == 300]
    assert saved and saved[0]["airRaw"] == 4095


def test_clamp_limit_utility():
    """Verify clamp_limit edge cases and defaults."""
    assert clamp_limit(10) == 10
    assert clamp_limit("25") == 25
    assert clamp_limit("invalid", default=50) == 50
    assert clamp_limit(-10) == 1
    assert clamp_limit(1000, upper=500) == 500


if __name__ == "__main__":
    test_contract_pins_and_schema()
    test_normalize_valid_and_boundaries()
    test_alert_thresholds_logic()
    test_bridge_simulate_sample()
    test_store_and_api_roundtrip()
    test_clamp_limit_utility()
    print("All 6 test suites passed successfully.")
