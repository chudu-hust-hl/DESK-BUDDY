import json
import os
import random
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))

import paho.mqtt.client as mqtt

from shared.telemetry import CONTRACT


def sample(temp_c, humidity, air_raw, light_raw):
    return {
        "nodeId": CONTRACT["nodeId"],
        "ts": int(time.time()),
        "tempC": round(temp_c, 1),
        "humidity": round(humidity, 1),
        "airRaw": int(air_raw),
        "lightRaw": int(light_raw),
    }


def main():
    host = os.environ.get("MQTT_HOST", "127.0.0.1")
    port = int(os.environ.get("MQTT_PORT", "1883"))
    topic = CONTRACT["topics"]["telemetry"]
    once = "--once" in sys.argv
    gas_alert = "--gas-alert" in sys.argv or "--digital-air" in sys.argv
    digital_clean = "--digital-clean" in sys.argv

    try:
        try:
            client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)
        except (AttributeError, TypeError):
            client = mqtt.Client()
        client.connect(host, port, 60)
        client.loop_start()
        connected = True
    except Exception as exc:
        connected = False
        print(f"Warning: MQTT broker unreachable ({exc}); running simulation in offline mode.", file=sys.stderr)

    temp_c = 27.0
    humidity = 60.0
    air_raw = 900
    light_raw = 1600
    print(f"publishing {host}:{port} {topic}")
    while True:
        temp_c = min(40, max(18, temp_c + random.uniform(-0.4, 0.4)))
        humidity = min(95, max(30, humidity + random.uniform(-1.0, 1.0)))
        air_raw = min(4095, max(200, air_raw + random.randint(-40, 40)))
        light_raw = min(4095, max(50, light_raw + random.randint(-30, 30)))
        if "--alert" in sys.argv:
            temp_c = 34.0
            air_raw = 2200
            light_raw = 200
        if gas_alert:
            # GPIO 4 digital comparator output (active-low threshold trigger mapped to 4095)
            air_raw = 4095
        elif digital_clean:
            # GPIO 4 digital comparator output normal state (no pollution detected)
            air_raw = 0
        payload = sample(temp_c, humidity, air_raw, light_raw)
        if connected:
            client.publish(topic, json.dumps(payload))
        print(json.dumps(payload))
        if once:
            if connected:
                time.sleep(0.2)
                client.loop_stop()
                client.disconnect()
            return
        time.sleep(CONTRACT["intervalSeconds"])


if __name__ == "__main__":
    main()
