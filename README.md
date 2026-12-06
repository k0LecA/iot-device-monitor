# iot-device-monitor

check published
mosquitto_sub -h localhost -t "iot/devices/+/alert" -v

check connection handling
sudo systemctl stop/start mosquitto