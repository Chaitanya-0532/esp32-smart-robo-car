<div align="center">

# 🚗 4WD ESP32 Smart Robo Car

**Zero-Reflash Wi-Fi Line Follower with Live Browser Calibration & NVS Flash Persistence**

[![Compile ESP32 Smart Robo Car](https://github.com/Chaitanya-0532/esp32-smart-robo-car/actions/workflows/compile.yml/badge.svg)](https://github.com/Chaitanya-0532/esp32-smart-robo-car/actions/workflows/compile.yml)
[![ESP32 Arduino Core 3.x](https://img.shields.io/badge/ESP32-Arduino%20Core%203.x-00979D?style=for-the-badge&logo=espressif&logoColor=white)](https://github.com/espressif/arduino-esp32)
[![Zero External Libraries](https://img.shields.io/badge/External%20Libraries-0%20Required-16a34a?style=for-the-badge)](firmware/smart_robo_car/smart_robo_car.ino)
[![License: MIT](https://img.shields.io/badge/License-MIT-2563eb?style=for-the-badge)](LICENSE)
[![GitHub Stars](https://img.shields.io/github/stars/Chaitanya-0532/esp32-smart-robo-car?style=for-the-badge)](https://github.com/Chaitanya-0532/esp32-smart-robo-car/stargazers)

Stop plugging in a USB cable 20 times just to tweak motor speeds or flip reversed wires. Tune **deadband lift**, **left/right motor trim**, **wheel polarity**, **turn gain**, and **IR sensor logic** live from your phone browser every **150 ms**—and save permanently to **ESP32 NVS Flash** with **zero third-party libraries**.

</div>

---

## Real Build & Live Browser Calibration UI

| 4WD Hardware Prototype | Embedded Live Calibration Cockpit (`150 ms` Polling) |
| :---: | :---: |
| ![4WD ESP32 Smart Robo Car Front View](media/front-view.jpg) | ![Embedded Web Calibration UI](media/web-ui-preview.png) |

| Top-Down Chassis Layout | Side 3/4 Prototype View |
| :---: | :---: |
| ![Top-Down View](media/top-view.jpg) | ![Side View](media/side-view.jpg) |

---

## Why This Repo Instead of Hardcoded Line Followers?

Cheap yellow BO gear motors and DIY IR modules rarely behave identically out of the box. This project solves the real hardware headaches purely in software:

| Common Beginner Pain | Traditional Sketch Problem | How This Repo Solves It |
| :--- | :--- | :--- |
| **Motors hum without moving at low PWM** | Fixed speed causes wheels to stall on turns | **Deadband Lift (`minStartPWM`, `60–170`)** guarantees start torque |
| **Car drifts left or right on straightaways** | One BO gearbox is faster than the other | **Left/Right Trim (`-30%..+30%`)** balances motor speeds live |
| **One wheel spins backward after wiring** | Have to unscrew & swap L298N terminals | **1-Tap `L+ / L- / R+ / R-` Polarity Flip** in Web UI |
| **Different IR boards output `HIGH` vs `LOW`** | Must rewrite `if` conditions & reflash | **1-Tap `HIGH (1)` / `LOW (0)` Toggle** (`irActiveVal`) |
| **Needs USB laptop to adjust speed on track** | Slow edit-compile-upload cycle | **Live Browser UI + `350 ms` Turn Pulse Test + NVS Flash Save** |

---

## Key Features

- **Autonomous Differential Line Following (`stepLineFollower()`):** Polls Left (`GPIO 34`) & Right (`GPIO 39`) IR sensors every `~10 ms` supporting `STRAIGHT`, `TURN LEFT`, `TURN RIGHT`, and `BOTH ON LINE (STOP)` safety halt.
- **Zero External Libraries Required:** Uses only built-in `WiFi.h`, `WebServer.h`, and `Preferences.h` on **ESP32 Arduino Core 3.x** (`ledcAttach` `5 kHz` 8-bit PWM).
- **Non-Volatile NVS Persistence (`"line_cal"`):** Calibration sliders and button toggles survive battery swaps and power reboots.
- **350 ms Directional Pulse Tests:** Test left/right differential pivots straight from `/test?dir=left` or `/test?dir=right` before starting a full line run.
- **Dual Control:** Full responsive browser UI on port `80` **plus** `115200` baud Serial CLI (`go`, `stop`, `ir`, `base`, `turn`, `ltrim`, `rtrim`) logging telemetry every `200 ms`.

---

## Hardware & Pin Mapping

### Active Pins in [`firmware/smart_robo_car/smart_robo_car.ino`](firmware/smart_robo_car/smart_robo_car.ino)

| Component | Module Pin | ESP32 GPIO | Role |
| :--- | :--- | :---: | :--- |
| **L298N Left Motors** | `ENA` / `IN1` / `IN2` | `14` / `27` / `26` | `5 kHz` 8-bit LEDC PWM + Left Direction |
| **L298N Right Motors** | `ENB` / `IN3` / `IN4` | `32` / `25` / `33` | `5 kHz` 8-bit LEDC PWM + Right Direction |
| **Left IR Sensor** | `DO` | `34` | Input-only digital line detection |
| **Right IR Sensor** | `DO` | `39` | Input-only digital line detection |

### Mounted Chassis Expansion Modules (Ready for Community PRs!)

| Component | Module Pin | Recommended GPIO | Notes |
| :--- | :--- | :---: | :--- |
| **MPU-6050 IMU (`GY-521`)** | `SDA` / `SCL` | `21` / `22` | `3.3 V` I²C (`0x68`) for gyro yaw stabilization & tilt stop |
| **HC-SR04 Ultrasonic** | `TRIG` / `ECHO` | `5` / `18` | Use a `1 kΩ / 2 kΩ` divider on `ECHO` (`5 V → 3.3 V`) |
| **MG90S / SG90 Pan Servo** | `SIG` | `19` or `13` | `5 V` rail + common `GND` for ultrasonic panning |
| **Power Pack** | `3× 18650 Li-Ion` + SW | L298N `+12V` & `GND` | Remove `ENA`/`ENB` jumper caps before PWM control |

---

## Schematics & System Diagrams

| Electronic Circuit Schematic | Control Loop Flowchart |
| :---: | :---: |
| ![Circuit Diagram](hardware/circuit-diagram.png) | ![Control Flowchart](hardware/control-flowchart.png) |

For the full sensor analysis, labeled hardware photos, NVS key table, and calibration formulas, see **[docs/TECHNICAL_REPORT.md](docs/TECHNICAL_REPORT.md)**.

---

## Quick Start in 3 Minutes

1. **Install Board Core:** In Arduino IDE Boards Manager, install **esp32 by Espressif Systems (`3.x`)**. *(No extra libraries needed!)*
2. **Add Hotspot Credentials:** Open [`firmware/smart_robo_car/smart_robo_car.ino`](firmware/smart_robo_car/smart_robo_car.ino) and set `DEFAULT_SSID` and `DEFAULT_PASS` to your 2.4 GHz hotspot.
3. **Upload & Calibrate:**
   - Remove `ENA` & `ENB` jumpers on the L298N, select **`ESP32 Dev Module`**, and upload at `115200` baud.
   - Open Serial Monitor (`115200`) to copy `http://<ESP32_IP>` and open it in your phone browser.
   - Tune `Base Cruise PWM`, `Min Start PWM`, `Line Turn Gain`, `Left/Right Trim`, and `IR Polarity`, then tap **Save Calibration to Flash**.

### Serial CLI Quick Reference (`115200` Baud)

| Command | Action | Example |
| :--- | :--- | :--- |
| `go` / `stop` | Start or stop autonomous line run | `go` |
| `ir` | Toggle `irActiveVal` (`1` ↔ `0`) and save | `ir` |
| `base <80..230>` | Set base cruise PWM and save | `base 155` |
| `turn <60..180>` | Set differential turn gain (%) and save | `turn 130` |
| `ltrim <-30..30>` | Adjust left motor speed trim (%) and save | `ltrim -5` |
| `rtrim <-30..30>` | Adjust right motor speed trim (%) and save | `rtrim 5` |

---

## Open-Source Roadmap & Contributing

Want to contribute to this rover? Check [`CONTRIBUTING.md`](CONTRIBUTING.md)—great pull requests welcome for:
- [ ] **Obstacle Avoidance Integration:** Fuse `HC-SR04` (`GPIO 5/18`) + `MG90S` servo panning (`GPIO 19`) into `stepLineFollower()`
- [ ] **MPU-6050 Gyro PID Assist:** Straight-line heading hold & tilt safety cutoff over I²C (`GPIO 21/22`)
- [ ] **Wi-Fi Provisioning UI:** Switch AP fallback mode automatically if STA hotspot isn't found in 10 seconds

---

## Contributors & Support

- If this zero-reflash calibration dashboard saved you time on your ESP32 rover, drop a **⭐ Star** so other robotics builders can find it!
- Questions or wiring help? Open an [Issue](https://github.com/Chaitanya-0532/esp32-smart-robo-car/issues) or submit a Pull Request.

Released under the [MIT License](LICENSE).
