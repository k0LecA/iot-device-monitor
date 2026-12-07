# MQTT Telemetry Monitor

A C application that receives MQTT telemetry, parses JSON, displays sensor readings, detects abnormal values and publishes temperature alerts. A Python simulator generates data for three IoT devices.

## Dependencies

Arch Linux:

```bash
sudo pacman -S gcc make mosquitto cjson python python-pip
```

Ubuntu/Debian:

```bash
sudo apt install build-essential mosquitto mosquitto-clients libmosquitto-dev libcjson-dev python3 python3-venv
```

## Setup and usage

Start the MQTT broker:

```bash
sudo systemctl enable --now mosquitto
```

Build and run the application:

```bash
make
./main -H localhost -P 1883 -o telemetry.log
```

Arguments:

- `-H` – broker hostname (default: localhost).
- `-P` – broker port (default: 1883).
- `-o` – log file.
- `-h` – help.

Run the simulator in a separate terminal:

```bash
python3 -m venv venv
source venv/bin/activate
pip install 'paho-mqtt>=2,<3'
python mqtt_simulator.py
```

Press Ctrl+C to stop the application.

Remove the compiled executable:

```bash
make clean
```

## MQTT topics

- Telemetry: `iot/devices/+/telemetry`
- Alerts: `iot/devices/+/alert`

Example telemetry:

```json
{
  "device_id": "sensor_01",
  "temperature": 31.5,
  "humidity": 55,
  "battery": 85,
  "timestamp": 1735689600
}
```

Warning thresholds:

- Temperature > 30°C
- Humidity > 80%
- Battery < 20%

Monitor published alerts:

```bash
mosquitto_sub -t 'iot/devices/+/alert' -v
```

## Testing

Tested manually on CachyOS Linux.

| Test | Result |
|---|---|
| Broker connection | Passed |
| Multiple IoT devices | Passed |
| JSON parsing | Passed |
| High temperature detection | Passed |
| High humidity detection | Passed |
| Low battery detection | Passed |
| MQTT alert publishing | Partial |
| Malformed JSON handling | Failed |
| Automatic reconnection | Passed |
| Graceful shutdown | Passed |

## Known limitations

- Invalid JSON may cause a crash.
- Running without `-o` may cause a crash.

## Project files

- `main.c` – MQTT monitoring application.
- `Makefile` – build configuration.
- `mqtt_simulator.py` – IoT device simulator.
- `README.md` – documentation.