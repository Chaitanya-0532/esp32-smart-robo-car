# 4WD ESP32 Smart Robo Car

![4WD ESP32 Smart Robo Car Front View](media/front-view.jpg)

A 4WD autonomous **ESP32 Smart Robo Car** built with **Wi-Fi Web Calibration**, **Non-Volatile NVS Flash persistence (`Preferences`)**, **differential L298N PWM motor control**, **dual digital IR line-tracking sensors**, and a **Serial tuning CLI**, mounted on a multi-sensor robotics platform with `HC-SR04` ultrasonic ranging, `MG90S` servo scanning, and `MPU-6050` inertial sensing.

---

## Hardware Build Showcase

| Front Elevation | Top-Down Layout | Side Profile |
| :---: | :---: | :---: |
| ![Front View](media/front-view.jpg) | ![Top View](media/top-view.jpg) | ![Side View](media/side-view.jpg) |

---

## Features & Capabilities

- **Autonomous Differential Line Following (`stepLineFollower()`)**
  - Reads Left (`GPIO 34`) and Right (`GPIO 39`) IR line sensors every loop cycle (`~10 ms`).
  - Supports **STRAIGHT**, **TURN LEFT**, **TURN RIGHT**, and **BOTH ON LINE (STOP)** cross-line safety halt.
- **Software Motor Calibration (`applySideCal()`)**
  - **Deadband Lift (`minStartPWM`)**: Lifts nonzero commands to `60–170` (`110` default) so BO motors never stall at low duty cycles.
  - **Left/Right Trim (`leftTrimPct`, `rightTrimPct`)**: Balances wheel speed asymmetry (`-30%` to `+30%`).
  - **Software Polarity Flip (`leftDirSign`, `rightDirSign`)**: Inverts left/right motor direction without swapping terminal wires.
  - **Turn Authority (`lineTurnPct`)**: Scales differential turning speed and reverse pivot torque (`60%–180%`, `120%` default).
- **Embedded Wi-Fi Calibration Dashboard (`CAL_HTML`)**
  - Hosted on ESP32 port `80` (`WIFI_STA` mode), providing **START/STOP**, **350 ms Left/Right pulse tests**, live `150 ms` IR/state/PWM readout, calibration sliders, and **Save Calibration to Flash** (`"line_cal"` NVS namespace).
- **USB Serial CLI (`115200` baud)**
  - Live commands: `go`, `stop`, `ir`, `base <80..230>`, `turn <60..180>`, `ltrim <-30..30>`, `rtrim <-30..30>`, with `200 ms` telemetry logging.

---

## Hardware & Pin Mapping

### Active Pins in `firmware/smart_robo_car/smart_robo_car.ino`

| Component | Module Pin | ESP32 GPIO | Role |
| :--- | :--- | :---: | :--- |
| **L298N Left Motor** | `ENA` / `IN1` / `IN2` | `14` / `27` / `26` | `5 kHz` 8-bit LEDC PWM + Left Direction |
| **L298N Right Motor** | `ENB` / `IN3` / `IN4` | `32` / `25` / `33` | `5 kHz` 8-bit LEDC PWM + Right Direction |
| **Left IR Sensor** | `DO` | `34` | Input-only digital line detection (`irActiveVal` configurable) |
| **Right IR Sensor** | `DO` | `39` | Input-only digital line detection (`irActiveVal` configurable) |

### Auxiliary Hardware Mounted on the Chassis (Ready for Firmware Extension)

| Component | Module Pin | Recommended ESP32 GPIO | Notes |
| :--- | :--- | :---: | :--- |
| **MPU-6050 IMU (`GY-521`)** | `SDA` / `SCL` | `21` / `22` | `3.3 V` I²C bus (`0x68`) for yaw rate & tilt feedback |
| **HC-SR04 Ultrasonic** | `TRIG` / `ECHO` | `5` / `18` | Use a `1 kΩ / 2 kΩ` voltage divider on `ECHO` (`5 V → 3.3 V`) |
| **MG90S / SG90 Pan Servo** | `SIG` | `13` or `19` | Powered from `5 V` rail + common `GND` |
| **Battery & Switch** | `3× 18650 Li-Ion` + Rocker SW | L298N `+12V` & `GND` | Dedicated mobile power stage with common ground |

---

## System Diagrams & Full Technical Documentation

| Electronic Circuit Schematic | Control Loop Flowchart |
| :---: | :---: |
| ![Circuit Diagram](hardware/circuit-diagram.png) | ![Control Flowchart](hardware/control-flowchart.png) |

For the full GitHub engineering guide—covering sensor physics, L298N operation, labeled hardware photos, NVS key mapping, and motor calibration formulas—read **[docs/TECHNICAL_REPORT.md](docs/TECHNICAL_REPORT.md)**.

---

## Repository Structure

```text
esp32-smart-robo-car/
├── README.md
├── LICENSE
├── .gitignore
├── .github/workflows/
│   └── compile.yml                    # Automated Arduino ESP32 CI build check
├── firmware/
│   └── smart_robo_car/
│       └── smart_robo_car.ino         # Main ESP32 Wi-Fi + NVS + L298N firmware
├── docs/
│   └── TECHNICAL_REPORT.md            # GitHub Markdown engineering architecture report
├── hardware/
│   ├── circuit-diagram.png            # Complete schematic with 1k/2k divider
│   ├── wiring-architecture.png        # Subsystem wiring map
│   ├── control-flowchart.png          # Runtime state & Web/Serial loop
│   ├── esp32-board.jpg                # Labeled ESP32 DevKit V1 reference
│   ├── l298n-driver.png               # Labeled L298N H-bridge reference
│   ├── ir-sensor.png                  # Labeled LM393 IR sensor reference
│   ├── extra-sensors-servo.png        # Labeled MPU-6050, HC-SR04 & Servo diagram
│   └── chassis-motors-power.png       # Labeled BO motors, wheels & battery pack
└── media/
    ├── front-view.jpg                 # Front prototype build photo
    ├── top-view.jpg                   # Top-down hardware build photo
    └── side-view.jpg                  # Side profile build photo
```

---

## Getting Started (Arduino IDE)

1. Install **ESP32 by Espressif Systems (`Arduino-ESP32` Core 3.x)** via Arduino Boards Manager (`setup()` uses Core 3.x `ledcAttach(pin, freq, res)`).
2. Open [`firmware/smart_robo_car/smart_robo_car.ino`](firmware/smart_robo_car/smart_robo_car.ino) and replace `DEFAULT_SSID` / `DEFAULT_PASS` with your 2.4 GHz Wi-Fi hotspot credentials *(do not commit personal hotspot passwords to public forks)*.
3. Select board **`ESP32 Dev Module`**, remove the `ENA`/`ENB` 5V jumpers on the L298N, and upload at `115200` baud.
4. Open Serial Monitor (`115200` baud) to view the printed IP address (`http://<ESP32_IP>`) and calibrate speed, deadband, trim, and IR polarity directly from your phone or laptop browser.

---

## License

Released under the [MIT License](LICENSE).
