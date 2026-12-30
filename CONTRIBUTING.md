# Contributing to 4WD ESP32 Smart Robo Car

Thanks for helping improve this open-source ESP32 robotics platform!

## Great Ways to Contribute

1. **Multi-Sensor Firmware Modules**
   - `HC-SR04` obstacle detection + `MG90S` servo scanning routines (`GPIO 5, 18, 19`).
   - `MPU-6050` gyro heading stabilization or tilt-cutoff integration (`SDA 21 / SCL 22`).
2. **Wi-Fi Calibration UI Improvements**
   - Dark mode toggle, WebSocket telemetry, AP fallback portal if `WIFI_STA` fails to connect.
3. **Documentation & Wiring**
   - Board variant notes, battery sizing guides, or tested track tuning presets.

## Pull Request Checklist

1. Fork the repository and create a descriptive branch (`feat/ultrasonic-avoidance` or `fix/ap-fallback`).
2. Keep `firmware/smart_robo_car/smart_robo_car.ino` self-contained or clearly document any newly required Arduino libraries.
3. Never commit real Wi-Fi SSIDs/passwords—keep placeholder strings (`YOUR_HOTSPOT_SSID`).
4. Push cleanly and ensure the **Compile ESP32 Smart Robo Car** GitHub Actions workflow passes green.
