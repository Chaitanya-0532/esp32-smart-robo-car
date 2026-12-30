#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

// ==========================================
// 1. WIFI STA CREDENTIALS (2.4 GHz)
// ==========================================
const char* DEFAULT_SSID = "YOUR_HOTSPOT_SSID";
const char* DEFAULT_PASS = "YOUR_HOTSPOT_PASSWORD";

// ==========================================
// 2. PIN DEFINITIONS (MATCHING ROVER)
// ==========================================
#define ENA_PIN      14
#define IN1_PIN      27
#define IN2_PIN      26
#define IN3_PIN      25
#define IN4_PIN      33
#define ENB_PIN      32

#define IR_LEFT_PIN  34   // Input-only pin (no internal pull-up)
#define IR_RIGHT_PIN 39   // Input-only pin (no internal pull-up)

// ==========================================
// 3. CALIBRATION & RUNTIME GLOBALS
// ==========================================
WebServer server(80);
Preferences prefs;

String ssidStr;
String passStr;

// Persisted Line-Following Calibration Values
int irActiveVal   = 1;     // 1 = HIGH on line, 0 = LOW on line
int leftDirSign   = 1;     // 1 = normal, -1 = inverted
int rightDirSign  = 1;     // 1 = normal, -1 = inverted
int leftTrimPct   = 0;     // -30% to +30%
int rightTrimPct  = 0;     // -30% to +30%
int minStartPWM   = 110;   // 60 to 170
int baseCruisePWM = 145;   // 80 to 230
int lineTurnPct   = 120;   // 60% to 180% steering authority

bool lineRunEnabled = false;
unsigned long lastLogMs = 0;

// ESP32 Arduino Core 3.x LEDC PWM
const int PWM_FREQ = 5000;
const int PWM_RES  = 8;

// ==========================================
// 4. NVS FLASH LOAD / SAVE
// ==========================================
void loadCfg() {
  prefs.begin("line_cal", false);
  ssidStr       = prefs.getString("ssid", DEFAULT_SSID);
  passStr       = prefs.getString("pass", DEFAULT_PASS);
  irActiveVal   = prefs.getInt("irAct", 1);
  leftDirSign   = prefs.getInt("lDir", 1);
  rightDirSign  = prefs.getInt("rDir", 1);
  leftTrimPct   = prefs.getInt("lTrim", 0);
  rightTrimPct  = prefs.getInt("rTrim", 0);
  minStartPWM   = prefs.getInt("minPwm", 110);
  baseCruisePWM = prefs.getInt("basePwm", 145);
  lineTurnPct   = prefs.getInt("turnPct", 120);
}

void saveCfg() {
  prefs.putString("ssid", ssidStr);
  prefs.putString("pass", passStr);
  prefs.putInt("irAct", irActiveVal);
  prefs.putInt("lDir", leftDirSign);
  prefs.putInt("rDir", rightDirSign);
  prefs.putInt("lTrim", leftTrimPct);
  prefs.putInt("rTrim", rightTrimPct);
  prefs.putInt("minPwm", minStartPWM);
  prefs.putInt("basePwm", baseCruisePWM);
  prefs.putInt("turnPct", lineTurnPct);
}

// ==========================================
// 5. MOTOR DRIVE ENGINE
// ==========================================
int applySideCal(int cmd, int dirSign, int trimPct) {
  if (abs(cmd) < 4) return 0;
  int sign = (cmd >= 0) ? 1 : -1;
  int mag  = constrain(abs(cmd), 0, 255);
  if (mag > 0 && mag < minStartPWM) mag = minStartPWM;

  float scaled = mag * (1.0f + (trimPct / 100.0f));
  int outMag = constrain((int)scaled, 0, 255);
  return sign * dirSign * outMag;
}

void driveSide(int inA, int inB, int pwmPin, int signedPwm) {
  if (signedPwm > 0) {
    digitalWrite(inA, HIGH);
    digitalWrite(inB, LOW);
    ledcWrite(pwmPin, signedPwm);
  } else if (signedPwm < 0) {
    digitalWrite(inA, LOW);
    digitalWrite(inB, HIGH);
    ledcWrite(pwmPin, abs(signedPwm));
  } else {
    digitalWrite(inA, LOW);
    digitalWrite(inB, LOW);
    ledcWrite(pwmPin, 0);
  }
}

void setRoverMotors(int leftCmd, int rightCmd, int &actualL, int &actualR) {
  actualL = applySideCal(leftCmd,  leftDirSign,  leftTrimPct);
  actualR = applySideCal(rightCmd, rightDirSign, rightTrimPct);
  driveSide(IN1_PIN, IN2_PIN, ENA_PIN, actualL);
  driveSide(IN3_PIN, IN4_PIN, ENB_PIN, actualR);
}

void stopRoverMotors() {
  digitalWrite(IN1_PIN, LOW);
  digitalWrite(IN2_PIN, LOW);
  ledcWrite(ENA_PIN, 0);
  digitalWrite(IN3_PIN, LOW);
  digitalWrite(IN4_PIN, LOW);
  ledcWrite(ENB_PIN, 0);
}

// ==========================================
// 6. LINE FOLLOWING STEP
// ==========================================
void stepLineFollower(int &actL, int &actR, int &onL, int &onR, String &stateName) {
  int rawL = digitalRead(IR_LEFT_PIN);
  int rawR = digitalRead(IR_RIGHT_PIN);
  onL = (rawL == irActiveVal) ? 1 : 0;
  onR = (rawR == irActiveVal) ? 1 : 0;

  if (!lineRunEnabled) {
    stopRoverMotors();
    actL = 0;
    actR = 0;
    stateName = "IDLE (STOPPED)";
    return;
  }

  float turnScale = lineTurnPct / 100.0f;
  int fwdPwm  = constrain(baseCruisePWM, minStartPWM, 255);
  int turnPwm = constrain((int)(baseCruisePWM * 0.95f * turnScale), minStartPWM, 255);
  int pivotPwm = constrain((int)(turnPwm * 0.65f), minStartPWM, 255);

  if (onL == 0 && onR == 0) {
    setRoverMotors(fwdPwm, fwdPwm, actL, actR);
    stateName = "STRAIGHT";
  } else if (onL == 1 && onR == 0) {
    // Line under Left sensor -> steer Left (Left slows/reverses, Right drives forward)
    setRoverMotors(-pivotPwm, turnPwm, actL, actR);
    stateName = "TURN LEFT";
  } else if (onL == 0 && onR == 1) {
    // Line under Right sensor -> steer Right (Left drives forward, Right slows/reverses)
    setRoverMotors(turnPwm, -pivotPwm, actL, actR);
    stateName = "TURN RIGHT";
  } else {
    stopRoverMotors();
    actL = 0;
    actR = 0;
    stateName = "BOTH ON LINE (STOP)";
  }
}

// ==========================================
// 7. WEB CALIBRATION & LIVE TEST UI
// ==========================================
const char CAL_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Line Follower Calibration</title>
<style>
  * { box-sizing: border-box; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; }
  body { margin: 0; padding: 16px; background: #f2f5fa; color: #111827; }
  .wrap { max-width: 760px; margin: 0 auto; display: grid; gap: 14px; }
  .card { background: #fff; border-radius: 18px; padding: 16px; box-shadow: 0 6px 20px rgba(15,23,42,0.06); }
  h2 { margin: 0 0 12px 0; font-size: 1rem; color: #374151; }
  .row { display: flex; justify-content: space-between; font-size: 0.85rem; margin: 10px 0 4px 0; }
  input[type=range] { width: 100%; accent-color: #007aff; }
  .btns { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; margin-top: 10px; }
  button { padding: 11px; border: none; border-radius: 12px; font-weight: 700; cursor: pointer; font-size: 0.88rem; }
  .go { background: #16a34a; color: #fff; }
  .stop { background: #dc2626; color: #fff; }
  .save { background: #007aff; color: #fff; }
  .pulse { background: #ea580c; color: #fff; }
  .chips { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 8px; margin-top: 10px; }
  .chip { background: #f3f4f6; border-radius: 12px; padding: 10px; text-align: center; font-weight: 700; font-size: 0.82rem; }
  .on { background: #007aff; color: #fff; }
  .choice { display: flex; gap: 8px; margin-bottom: 8px; }
  .choice button { background: #e5e7eb; color: #111827; flex: 1; }
  .choice button.active { background: #16a34a; color: #fff; }
</style>
</head>
<body>
<div class="wrap">
  <div class="card">
    <h2>Line Run Control & Live IR Readout</h2>
    <div class="btns">
      <button class="go" onclick="cmd('/run?en=1')">START LINE RUN</button>
      <button class="stop" onclick="cmd('/run?en=0')">STOP MOTORS</button>
    </div>
    <div class="btns">
      <button class="pulse" onclick="cmd('/test?dir=left')">Test Left Turn (350ms)</button>
      <button class="pulse" onclick="cmd('/test?dir=right')">Test Right Turn (350ms)</button>
    </div>
    <div class="chips">
      <div class="chip" id="cL">IR LEFT: --</div>
      <div class="chip" id="cR">IR RIGHT: --</div>
      <div class="chip" id="cSt">STATE: --</div>
    </div>
    <p id="pwmOut" style="font-size:0.82rem;color:#4b5563;margin-top:10px;">PWM L: 0 | PWM R: 0</p>
  </div>

  <div class="card">
    <h2>Calibration Parameters</h2>
    <div class="row"><span>IR Output Over Black Line</span></div>
    <div class="choice">
      <button id="ir1" onclick="setIr(1)">HIGH (1)</button>
      <button id="ir0" onclick="setIr(0)">LOW (0)</button>
    </div>
    <div class="row"><span>Left Polarity</span><span>Right Polarity</span></div>
    <div class="choice">
      <button id="ld1" onclick="setLd(1)">L +</button>
      <button id="ldn" onclick="setLd(-1)">L -</button>
      <button id="rd1" onclick="setRd(1)">R +</button>
      <button id="rdn" onclick="setRd(-1)">R -</button>
    </div>

    <div class="row"><span>Base Cruise PWM</span><strong id="vBase">145</strong></div>
    <input type="range" id="sBase" min="80" max="230" value="145" oninput="upd()">

    <div class="row"><span>Min Start PWM (Deadband)</span><strong id="vMin">110</strong></div>
    <input type="range" id="sMin" min="60" max="170" value="110" oninput="upd()">

    <div class="row"><span>Line Turn Gain</span><strong id="vTurn">120%</strong></div>
    <input type="range" id="sTurn" min="60" max="180" step="5" value="120" oninput="upd()">

    <div class="row"><span>Left Trim</span><strong id="vLT">0%</strong></div>
    <input type="range" id="sLT" min="-30" max="30" value="0" oninput="upd()">

    <div class="row"><span>Right Trim</span><strong id="vRT">0%</strong></div>
    <input type="range" id="sRT" min="-30" max="30" value="0" oninput="upd()">

    <button class="save" style="width:100%;margin-top:12px;" onclick="saveAll()">Save Calibration to Flash</button>
    <p id="msg" style="font-size:0.82rem;color:#2563eb;margin-top:8px;"></p>
  </div>
</div>
<script>
  let irAct = 1, lDir = 1, rDir = 1;
  function cmd(u) { fetch(u); }
  function setIr(v) { irAct = v; document.getElementById('ir1').classList.toggle('active', v===1); document.getElementById('ir0').classList.toggle('active', v===0); }
  function setLd(v) { lDir = v; document.getElementById('ld1').classList.toggle('active', v===1); document.getElementById('ldn').classList.toggle('active', v===-1); }
  function setRd(v) { rDir = v; document.getElementById('rd1').classList.toggle('active', v===1); document.getElementById('rdn').classList.toggle('active', v===-1); }
  function upd() {
    document.getElementById('vBase').innerText = sBase.value;
    document.getElementById('vMin').innerText  = sMin.value;
    document.getElementById('vTurn').innerText = sTurn.value + '%';
    document.getElementById('vLT').innerText   = sLT.value + '%';
    document.getElementById('vRT').innerText   = sRT.value + '%';
  }
  function saveAll() {
    const p = new URLSearchParams({
      irAct, lDir, rDir,
      basePwm: sBase.value, minPwm: sMin.value, turnPct: sTurn.value,
      lTrim: sLT.value, rTrim: sRT.value
    });
    fetch('/save', { method:'POST', body:p }).then(r=>r.text()).then(t=> msg.innerText = t);
  }
  fetch('/cfg').then(r=>r.json()).then(c=>{
    setIr(c.irAct); setLd(c.lDir); setRd(c.rDir);
    sBase.value = c.basePwm; sMin.value = c.minPwm; sTurn.value = c.turnPct;
    sLT.value = c.lTrim; sRT.value = c.rTrim; upd();
  });
  setInterval(()=>{
    fetch('/status').then(r=>r.json()).then(d=>{
      cL.innerText = 'IR LEFT: ' + d.irL + ' (raw ' + d.rawL + ')';
      cR.innerText = 'IR RIGHT: ' + d.irR + ' (raw ' + d.rawR + ')';
      cL.classList.toggle('on', d.irL === 1);
      cR.classList.toggle('on', d.irR === 1);
      cSt.innerText = d.state;
      pwmOut.innerText = `PWM L: ${d.pwmL} | PWM R: ${d.pwmR}`;
    }).catch(()=>{});
  }, 150);
</script>
</body>
</html>
)rawliteral";

// ==========================================
// 8. SERIAL COMMAND HELPER (115200 BAUD)
// ==========================================
void handleSerialCommands() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;

  if (line == "go") {
    lineRunEnabled = true;
    Serial.println("Line run ENABLED");
  } else if (line == "stop") {
    lineRunEnabled = false;
    stopRoverMotors();
    Serial.println("Line run STOPPED");
  } else if (line == "ir") {
    irActiveVal = (irActiveVal == 1) ? 0 : 1;
    saveCfg();
    Serial.printf("IR active on line set to: %d\n", irActiveVal);
  } else if (line.startsWith("base ")) {
    baseCruisePWM = constrain(line.substring(5).toInt(), 80, 230);
    saveCfg();
    Serial.printf("Base PWM: %d\n", baseCruisePWM);
  } else if (line.startsWith("turn ")) {
    lineTurnPct = constrain(line.substring(5).toInt(), 60, 180);
    saveCfg();
    Serial.printf("Line turn gain: %d%%\n", lineTurnPct);
  } else if (line.startsWith("ltrim ")) {
    leftTrimPct = constrain(line.substring(6).toInt(), -30, 30);
    saveCfg();
    Serial.printf("Left trim: %d%%\n", leftTrimPct);
  } else if (line.startsWith("rtrim ")) {
    rightTrimPct = constrain(line.substring(6).toInt(), -30, 30);
    saveCfg();
    Serial.printf("Right trim: %d%%\n", rightTrimPct);
  } else {
    Serial.println("Commands: go | stop | ir | base <80..230> | turn <60..180> | ltrim <-30..30> | rtrim <-30..30>");
  }
}

void setup() {
  Serial.begin(115200);
  loadCfg();

  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);
  pinMode(IN3_PIN, OUTPUT);
  pinMode(IN4_PIN, OUTPUT);
  ledcAttach(ENA_PIN, PWM_FREQ, PWM_RES);
  ledcAttach(ENB_PIN, PWM_FREQ, PWM_RES);
  stopRoverMotors();

  pinMode(IR_LEFT_PIN, INPUT);
  pinMode(IR_RIGHT_PIN, INPUT);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssidStr.c_str(), passStr.c_str());
  Serial.printf("Connecting to %s", ssidStr.c_str());
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println("\nLine Cal UI: http://" + WiFi.localIP().toString());

  server.on("/", []() { server.send(200, "text/html", CAL_HTML); });
  server.on("/run", []() {
    if (server.hasArg("en")) {
      lineRunEnabled = (server.arg("en").toInt() == 1);
      if (!lineRunEnabled) stopRoverMotors();
    }
    server.send(200, "text/plain", "OK");
  });
  server.on("/test", []() {
    lineRunEnabled = false;
    int aL = 0, aR = 0;
    String d = server.arg("dir");
    int spd = constrain((int)(baseCruisePWM * (lineTurnPct / 100.0f)), minStartPWM, 255);
    if (d == "left") setRoverMotors(-spd, spd, aL, aR);
    else if (d == "right") setRoverMotors(spd, -spd, aL, aR);
    delay(350);
    stopRoverMotors();
    server.send(200, "text/plain", "OK");
  });
  server.on("/cfg", []() {
    String j = "{";
    j += "\"irAct\":" + String(irActiveVal) + ",";
    j += "\"lDir\":" + String(leftDirSign) + ",";
    j += "\"rDir\":" + String(rightDirSign) + ",";
    j += "\"basePwm\":" + String(baseCruisePWM) + ",";
    j += "\"minPwm\":" + String(minStartPWM) + ",";
    j += "\"turnPct\":" + String(lineTurnPct) + ",";
    j += "\"lTrim\":" + String(leftTrimPct) + ",";
    j += "\"rTrim\":" + String(rightTrimPct);
    j += "}";
    server.send(200, "application/json", j);
  });
  server.on("/save", HTTP_POST, []() {
    if (server.hasArg("irAct"))   irActiveVal   = (server.arg("irAct").toInt() == 0) ? 0 : 1;
    if (server.hasArg("lDir"))    leftDirSign   = (server.arg("lDir").toInt() < 0) ? -1 : 1;
    if (server.hasArg("rDir"))    rightDirSign  = (server.arg("rDir").toInt() < 0) ? -1 : 1;
    if (server.hasArg("basePwm")) baseCruisePWM = constrain(server.arg("basePwm").toInt(), 80, 230);
    if (server.hasArg("minPwm"))  minStartPWM   = constrain(server.arg("minPwm").toInt(), 60, 170);
    if (server.hasArg("turnPct")) lineTurnPct   = constrain(server.arg("turnPct").toInt(), 60, 180);
    if (server.hasArg("lTrim"))   leftTrimPct   = constrain(server.arg("lTrim").toInt(), -30, 30);
    if (server.hasArg("rTrim"))   rightTrimPct  = constrain(server.arg("rTrim").toInt(), -30, 30);
    saveCfg();
    server.send(200, "text/plain", "Saved to NVS flash!");
  });
  server.on("/status", []() {
    int rawL = digitalRead(IR_LEFT_PIN);
    int rawR = digitalRead(IR_RIGHT_PIN);
    int onL  = (rawL == irActiveVal) ? 1 : 0;
    int onR  = (rawR == irActiveVal) ? 1 : 0;
    int actL = 0, actR = 0;
    String st;
    stepLineFollower(actL, actR, onL, onR, st);

    String j = "{";
    j += "\"irL\":" + String(onL) + ",";
    j += "\"irR\":" + String(onR) + ",";
    j += "\"rawL\":" + String(rawL) + ",";
    j += "\"rawR\":" + String(rawR) + ",";
    j += "\"pwmL\":" + String(actL) + ",";
    j += "\"pwmR\":" + String(actR) + ",";
    j += "\"state\":\"" + st + "\"";
    j += "}";
    server.send(200, "application/json", j);
  });
  server.begin();
}

void loop() {
  server.handleClient();
  handleSerialCommands();

  int actL = 0, actR = 0, onL = 0, onR = 0;
  String st;
  stepLineFollower(actL, actR, onL, onR, st);

  if (millis() - lastLogMs >= 200) {
    lastLogMs = millis();
    Serial.printf("L:%d R:%d | %s | PWM L:%d R:%d\n", onL, onR, st.c_str(), actL, actR);
  }
  delay(10);
}
