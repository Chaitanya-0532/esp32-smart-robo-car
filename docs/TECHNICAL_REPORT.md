# Technical Architecture & Engineering Documentation — 4WD ESP32 Smart Robo Car

---

## 1. System Overview & What the Rover Does

The **Smart Robo Car** is a 4WD differential-drive autonomous robotic platform powered by an **ESP32 DevKit V1**, an **L298N Dual H-Bridge Motor Driver**, **dual digital infrared (IR) line-tracking sensors (`GPIO 34, 39`)**, and a **3×18650 Li-Ion battery pack**, mounted on a clear acrylic chassis carrying an **`HC-SR04` ultrasonic sensor**, an **`MG90S/SG90` pan servo**, and an **`MPU-6050` 6-axis IMU (`GY-521`)** for multi-sensor hardware expansion.

### Real-Time Execution Pipeline (`smart_robo_car.ino`)

1. **Boot & NVS Parameter Restore (`setup()` + `loadCfg()`)**:
   - Opens USB `Serial` at **115,200 baud** and loads 10 persisted configuration entries (`ssid`, `pass`, `irAct`, `lDir`, `rDir`, `lTrim`, `rTrim`, `minPwm`, `basePwm`, `turnPct`) from NVS Flash under the `"line_cal"` namespace.
   - Initializes motor direction pins (`IN1–IN4`) and attaches **5 kHz, 8-bit LEDC PWM** channels via ESP32 Arduino Core 3.x `ledcAttach()` on `ENA_PIN (14)` and `ENB_PIN (32)`, holding all wheels safely stopped (`stopRoverMotors()`).
   - Connects in `WIFI_STA` mode to the configured 2.4 GHz network and serves the embedded `CAL_HTML` calibration web application on HTTP port **80**.
2. **Differential Line-Following Control Loop (`stepLineFollower()`)**:
   - Samples `IR_LEFT_PIN (34)` and `IR_RIGHT_PIN (39)` every loop cycle (~10 ms) against `irActiveVal` (`1` = HIGH on black line, `0` = LOW on black line).
   - Evaluates the 4 digital track states (`STRAIGHT`, `TURN LEFT`, `TURN RIGHT`, `BOTH ON LINE (STOP)`).
3. **In-Software Motor Calibration Engine (`applySideCal()`)**:
   - Compensates hardware deadbands (`minStartPWM`), asymmetric gearbox friction (`leftTrimPct`, `rightTrimPct`), and swapped motor wiring (`leftDirSign`, `rightDirSign`) dynamically in software.
4. **Live Web Calibration UI & Serial Tuning**:
   - Provides browser controls (`/run`, `/test`, `/cfg`, `/save`, `/status` polled every `150 ms`) and Serial commands (`go`, `stop`, `ir`, `base`, `turn`, `ltrim`, `rtrim`) with `200 ms` diagnostic telemetry.

---

## 2. Engineering Objectives

1. **Wireless, Zero-Reflash Calibration**: Eliminate repeated USB firmware uploads when adjusting speed, steering aggressiveness, motor balance, or sensor polarity across varying battery voltages and track lighting.
2. **Persistent Calibration Across Power Cycles**: Store all tuned drive parameters inside ESP32 NVS Flash (`Preferences`).
3. **Clean Mixed-Voltage Hardware Integration**: Isolate `3.3 V` ESP32 logic and I²C buses from the high-current `L298N` motor stage and protect `3.3 V` GPIO inputs with a resistive divider (`1 kΩ / 2 kΩ`) when reading `5 V` `HC-SR04` echo signals.
4. **Safe Autonomous Navigation**: Force safe motor cutoff on boot, stop immediately when both IR sensors cross a stop bar (`1, 1`), and provide one-tap emergency stop buttons in both browser UI and Serial CLI.

---

## 3. System Schematics & Control Architecture

### Complete Electronic Circuit Schematic

![Circuit Diagram](../hardware/circuit-diagram.png)

### Wiring & Power Architecture

![Wiring Architecture](../hardware/wiring-architecture.png)

### Firmware Control Loop Flowchart

![Control Flowchart](../hardware/control-flowchart.png)

---

## 4. Sensors, Actuators & Hardware Subsystems

### 4.1 ESP32 DevKit V1 Controller

![ESP32 DevKit V1 Reference](../hardware/esp32-board.jpg)

- Handles real-time `5 kHz` dual-channel LEDC PWM, digital IR polling (`GPIO 34, 39` input-only pins), 2.4 GHz `WebServer` UI serving (`PROGMEM`), NVS Flash persistence (`Preferences`), and `115,200` baud telemetry.

### 4.2 Dual Digital IR Line Sensors (`GPIO 34` & `GPIO 39`)

![IR Sensor Reference](../hardware/ir-sensor.png)

- Uses an IR emitter LED + photodiode + `LM393` comparator with potentiometer sensitivity trim.
- Mapped to ESP32 input-only pins `34` and `39` (note: input-only pins have no internal pull-up; the LM393 module actively drives `DO`).

| Left IR (`onL`) | Right IR (`onR`) | Condition | State Name | Left Output | Right Output |
| :---: | :---: | :--- | :--- | :---: | :---: |
| `0` | `0` | Track centered between sensors | `STRAIGHT` | `+fwdPwm` | `+fwdPwm` |
| `1` | `0` | Track detected under Left IR | `TURN LEFT` | `-pivotPwm` | `+turnPwm` |
| `0` | `1` | Track detected under Right IR | `TURN RIGHT` | `+turnPwm` | `-pivotPwm` |
| `1` | `1` | Cross-line / stop marker | `BOTH ON LINE (STOP)` | `0` | `0` |

### 4.3 L298N Dual H-Bridge Motor Driver

![L298N Motor Driver Reference](../hardware/l298n-driver.png)

- Drives Left (`OUT1/OUT2`) and Right (`OUT3/OUT4`) BO geared motor pairs from the `3×18650` battery rail (`7.4 V–11.1 V` nominal).
- `ENA (GPIO 14)` and `ENB (GPIO 32)` jumper caps are removed so ESP32 PWM modulates motor speed cleanly.

### 4.4 Mounted Expansion Hardware (`MPU-6050`, `HC-SR04`, `MG90S/SG90` Servo)

![Gyroscope, Ultrasonic and Servo Reference](../hardware/extra-sensors-servo.png)

Mounted physically on the acrylic rover chassis (visible in [`media/top-view.jpg`](../media/top-view.jpg) and [`media/side-view.jpg`](../media/side-view.jpg)) on non-conflicting GPIOs for integrated multi-sensor navigation:
- **`MPU-6050` (`GY-521`, I²C `SDA 21 / SCL 22`)**: 6-axis IMU for heading rate, yaw angle tracking, and impact/tilt detection.
- **`HC-SR04` Ultrasonic (`TRIG 5 / ECHO 18` via `1 kΩ / 2 kΩ` divider)**: 40 kHz distance ranging (`2 cm – 400 cm`, `Distance = (t_echo_us × 0.0343) / 2`).
- **`MG90S/SG90` Pan Servo (`PWM 19` or `13`)**: 50 Hz servo panning the ultrasonic sensor left/center/right for obstacle clearance checks.

### 4.5 Chassis, BO Motors & Power Stage

![Chassis, Motors & Power Reference](../hardware/chassis-motors-power.png)

---

## 5. Calibration Math & Web / NVS API Reference

### NVS Flash Keys (`"line_cal"`)

| Key | Variable | Default | UI Range | Description |
| :--- | :--- | :---: | :---: | :--- |
| `irAct` | `irActiveVal` | `1` | `0` or `1` | Active sensor logic over black line (`HIGH` vs `LOW`) |
| `lDir` / `rDir` | `leftDirSign` / `rightDirSign` | `1` / `1` | `-1` or `1` | Software direction polarity multiplier |
| `lTrim` / `rTrim` | `leftTrimPct` / `rightTrimPct` | `0%` | `-30%..+30%` | Differential motor balance trim |
| `minPwm` | `minStartPWM` | `110` | `60..170` | Deadband lift floor overcoming static friction |
| `basePwm` | `baseCruisePWM` | `145` | `80..230` | Forward cruising PWM duty cycle |
| `turnPct` | `lineTurnPct` | `120%` | `60%..180%` | Differential turn gain multiplier |

### Calibration & Steering Equations

- **`applySideCal(cmd, dirSign, trimPct)`**:
  - `abs(cmd) < 4` → `0`
  - `mag = constrain(abs(cmd), 0, 255)`; if `mag > 0 && mag < minStartPWM`, `mag = minStartPWM`
  - `out = sign(cmd) × dirSign × constrain(int(mag × (1.0 + trimPct / 100.0)), 0, 255)`
- **`stepLineFollower()`**:
  - `fwdPwm = constrain(baseCruisePWM, minStartPWM, 255)`
  - `turnPwm = constrain(int(baseCruisePWM × 0.95 × (lineTurnPct / 100.0)), minStartPWM, 255)`
  - `pivotPwm = constrain(int(turnPwm × 0.65), minStartPWM, 255)`

### HTTP Endpoints & Serial Commands

- **HTTP Endpoints**: `GET /` (Calibration UI), `GET /run?en=0|1`, `GET /test?dir=left|right` (`350 ms` turn test), `GET /cfg` (JSON config), `POST /save` (persist to NVS), `GET /status` (live IR/state/PWM JSON).
- **Serial CLI (`115200` baud)**: `go`, `stop`, `ir`, `base <80..230>`, `turn <60..180>`, `ltrim <-30..30>`, `rtrim <-30..30>`.
