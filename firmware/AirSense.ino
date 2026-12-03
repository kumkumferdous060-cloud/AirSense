#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>
#include <math.h>

// ---------------- PIN CONFIGURATION ----------------
#define SHARP_LED_PIN 25
#define SHARP_VO_PIN 39
#define MQ135_PIN 36
#define DHT_PIN 17
#define DHT_TYPE DHT22

// ---------------- WIFI ACCESS POINT ----------------
const char* ssid = "AirQualityResearch";
const char* password = "CHANGE_THIS_PASSWORD";

// ---------------- OBJECTS ----------------
DHT dht(DHT_PIN, DHT_TYPE);
WebServer server(80);

// ---------------- EXPERIMENT SETTINGS ----------------
const int BASELINE_SAMPLES = 20;
const float PERSISTENCE_RATIO = 1.20f;
const int REQUIRED_READINGS = 3;

// Experimental thresholds only; NOT safety or regulatory limits.
const float FIXED_DUST_THRESHOLD = 0.30f;
const float FIXED_MQ_THRESHOLD = 1.80f;

// Exploratory humidity adjustment; NOT a validated physical correction.
const float HUMIDITY_COEFFICIENT = 0.005f;
const float MAX_HUMIDITY_ADJUSTMENT = 0.30f;

// ---------------- SENSOR VALUES ----------------
float temperature = NAN;
float humidity = NAN;
float dustVoltage = 0.0f;
float mqVoltage = 0.0f;

// ---------------- BASELINE ----------------
int baselineCount = 0;
float dustSum = 0;
float mqSum = 0;
float tempSum = 0;
float humiditySum = 0;

float baselineDust = 0;
float baselineMQ = 0;
float baselineTemp = 0;
float baselineHumidity = 0;
bool baselineReady = false;

// ---------------- ALERT STATE ----------------
int adaptiveStreak = 0;
int humidityStreak = 0;

bool fixedAlert = false;
bool adaptiveAlert = false;
bool humidityAlert = false;

unsigned long fixedAlertSamples = 0;
unsigned long adaptiveAlertSamples = 0;
unsigned long humidityAlertSamples = 0;

unsigned long lastSensorRead = 0;
const unsigned long SENSOR_INTERVAL = 2500;

// ---------------- WEBSITE ----------------
const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>AirSense Research Dashboard</title>
<style>
* { box-sizing:border-box; }
body {
  margin:0; font-family:Arial,sans-serif;
  background:#f3f6fa; color:#172438;
}
header { background:#102c43; color:white; padding:24px; }
header h1 { margin:0 0 7px; }
header p { margin:0; color:#cbd8e4; font-size:14px; }
main { max-width:1100px; margin:auto; padding:22px; }
.section-title { margin:28px 0 14px; }
.grid {
  display:grid;
  grid-template-columns:repeat(auto-fit,minmax(210px,1fr));
  gap:14px;
}
.card {
  background:white; padding:20px; border-radius:13px;
  box-shadow:0 3px 14px #152c4210;
}
.card h3 { margin:0 0 12px; font-size:14px; color:#64748b; }
.value { font-size:30px; font-weight:bold; overflow-wrap:anywhere; }
.unit { font-size:14px; color:#64748b; }
.status {
  display:inline-block; padding:7px 11px; border-radius:20px;
  font-size:12px; font-weight:bold;
  background:#e8f2ec; color:#23734b;
}
.status.alert { background:#fff0e9; color:#b84b20; }
.method { border-left:4px solid #6687a6; }
.method.active { border-left-color:#d36c39; }
.method p { color:#64748b; font-size:13px; line-height:1.5; }
.counter { font-size:24px; font-weight:bold; }
.panel {
  background:white; border-radius:13px; padding:20px;
  margin-top:16px; box-shadow:0 3px 14px #152c4210;
}
canvas { width:100%; height:220px; }
button {
  border:0; background:#176b58; color:white; padding:12px 17px;
  border-radius:8px; font-weight:bold; cursor:pointer; margin:5px 5px 5px 0;
}
button:hover { background:#105440; }
table { width:100%; border-collapse:collapse; font-size:13px; }
th,td { padding:10px; text-align:left; border-bottom:1px solid #e5eaf0; }
.table-wrap { overflow-x:auto; }
.note {
  background:#fff8e8; border:1px solid #f0dfb5; padding:14px;
  border-radius:10px; color:#705525; font-size:13px; line-height:1.6;
}
footer { text-align:center; padding:25px; color:#718096; font-size:12px; }
@media(max-width:550px) {
  main { padding:13px; }
  .value { font-size:25px; }
}
</style>
</head>
<body>
<header>
  <h1>AirSense</h1>
  <p>Humidity-Aware Indoor Environmental Monitoring &amp; Research</p>
</header>

<main>
  <h2 class="section-title">Live Sensor Monitoring</h2>
  <div class="grid">
    <div class="card">
      <h3>Temperature</h3>
      <div class="value" id="temp">--</div><div class="unit">°C</div>
    </div>
    <div class="card">
      <h3>Relative Humidity</h3>
      <div class="value" id="hum">--</div><div class="unit">%</div>
    </div>
    <div class="card">
      <h3>Sharp Dust Sensor Signal</h3>
      <div class="value" id="dust">--</div><div class="unit">V</div>
    </div>
    <div class="card">
      <h3>MQ-135 Sensor Signal</h3>
      <div class="value" id="mq">--</div>
      <div class="unit">V at ESP32 ADC input</div>
    </div>
  </div>

  <div class="panel">
    <h3>System Status</h3>
    <span class="status" id="connection">Connecting...</span>
    <p id="baseline">Waiting for baseline...</p>
  </div>

  <h2 class="section-title">Research: Detection Method Comparison</h2>
  <div class="grid">
    <div class="card method" id="methodA">
      <h3>Method A — Fixed Threshold</h3>
      <p>Uses predefined experimental sensor-signal thresholds.</p>
      <span class="status" id="statusA">Waiting</span>
      <p>Alert-positive samples</p><div class="counter" id="countA">0</div>
    </div>
    <div class="card method" id="methodB">
      <h3>Method B — Baseline + Persistence</h3>
      <p>Uses baseline deviation and three consecutive readings.</p>
      <span class="status" id="statusB">Waiting</span>
      <p>Alert-positive samples</p><div class="counter" id="countB">0</div>
    </div>
    <div class="card method" id="methodC">
      <h3>Method C — Humidity-Aware</h3>
      <p>Uses baseline, persistence and an exploratory humidity-context adjustment.</p>
      <span class="status" id="statusC">Waiting</span>
      <p>Alert-positive samples</p><div class="counter" id="countC">0</div>
    </div>
  </div>

  <h2 class="section-title">Live Sensor Trends</h2>
  <div class="panel">
    <canvas id="chart" width="900" height="220"></canvas>
    <p class="unit">Dust and MQ-135 signals are independently normalized for visual comparison. They do not share a physical unit.</p>
  </div>

  <h2 class="section-title">Experimental Research Results</h2>
  <div class="panel">
    <h3>Comparison Across Three Experimental Conditions</h3>
    <p class="unit">Preliminary offline analysis. Percentages represent alert-positive samples, not accuracy.</p>
    <div class="table-wrap">
      <table>
        <thead>
          <tr>
            <th>Experiment</th><th>Readings</th><th>Method A</th><th>Method B</th><th>Method C</th>
          </tr>
        </thead>
        <tbody>
          <tr><td>Dataset 1 — Stable</td><td>110</td><td>0%</td><td>0%</td><td>0%</td></tr>
          <tr><td>Dataset 2 — Ventilation</td><td>500</td><td>11%</td><td>37.2%</td><td>37.2%</td></tr>
          <tr><td>Dataset 3 — Humidity increase</td><td>500</td><td>0.2%</td><td>1.8%</td><td>1.6%</td></tr>
        </tbody>
      </table>
    </div>
    <p class="unit">Dataset 2 contains retained historical readings that overlap with Dataset 1. Interpret the datasets with this overlap in mind.</p>
  </div>

  <div class="panel">
    <h3>Detection Methodology</h3>
    <p><b>Method A — Fixed Threshold</b><br>Dust signal ≥ 0.30 V or MQ-135 signal ≥ 1.80 V.</p>
    <p><b>Method B — Baseline and Persistence</b><br>Detects a sensor signal at least 20% above its baseline for three consecutive readings.</p>
    <p><b>Method C — Humidity-Aware Detection</b><br>Adds an exploratory adjustment based on the absolute difference between current humidity and baseline humidity. The threshold becomes more demanding as the difference increases.</p>
  </div>

  <h2 class="section-title">Experimental Data</h2>
  <div class="panel">
    <p id="sampleCount">0 readings recorded in this browser session.</p>
    <button onclick="downloadCSV()">Download CSV</button>
    <button onclick="clearHistory()">Clear Browser History</button>
    <div class="table-wrap">
      <table>
        <thead>
          <tr><th>Time</th><th>Temp</th><th>RH</th><th>Dust V</th><th>MQ V</th><th>A</th><th>B</th><th>C</th></tr>
        </thead>
        <tbody id="history"></tbody>
      </table>
    </div>
  </div>

  <h2 class="section-title">Research Notes and Limitations</h2>
  <div class="note">
    These are experimental sensor signals, not calibrated PM2.5 or gas concentrations and not an official AQI. Alert thresholds are experimental parameters, not certified air-safety limits.
    <br><br>
    The humidity-aware method uses an exploratory adjustment. Its performance must be evaluated experimentally; it is not assumed to be more accurate.
    <br><br>
    No independent reference instrument or verified ground-truth labels were used. Therefore, alert-positive samples cannot be interpreted as verified true positives, false positives, or detection accuracy.
    <br><br>
    Browser history is temporary and is cleared when the page session is lost or the history is manually cleared. Download CSV to retain a copy.
  </div>
</main>

<footer>AirSense Research Prototype | ESP32 Offline Dashboard</footer>

<script>
const $ = id => document.getElementById(id);
let historyData = [];
let dustHistory = [];
let mqHistory = [];

function setStatus(id, active) {
  const el = $(id);
  el.textContent = active ? "Alert active" : "No alert";
  el.className = active ? "status alert" : "status";
  el.parentElement.classList.toggle("active", active);
}

function drawChart() {
  const canvas = $("chart");
  const ctx = canvas.getContext("2d");
  const w = canvas.width;
  const h = canvas.height;
  ctx.clearRect(0, 0, w, h);

  ctx.strokeStyle = "#e5eaf0";
  for (let i = 1; i < 5; i++) {
    const y = i * h / 5;
    ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke();
  }

  function plot(data, color) {
    if (data.length < 2) return;
    const min = Math.min(...data);
    const max = Math.max(...data);
    const range = max - min || 0.01;
    ctx.strokeStyle = color;
    ctx.lineWidth = 2.5;
    ctx.beginPath();
    data.forEach((v, i) => {
      const x = i * w / (data.length - 1);
      const y = h - 15 - ((v - min) / range) * (h - 30);
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    });
    ctx.stroke();
  }
  plot(dustHistory, "#199b76");
  plot(mqHistory, "#397ed1");
}

function addHistory(d) {
  const now = new Date().toLocaleTimeString();
  historyData.push({
    time: now,
    temp: d.temperature,
    humidity: d.humidity,
    dust: d.dust,
    mq: d.mq,
    A: d.fixedAlert,
    B: d.adaptiveAlert,
    C: d.humidityAlert
  });

  if (historyData.length > 500) historyData.shift();
  dustHistory.push(Number(d.dust));
  mqHistory.push(Number(d.mq));
  if (dustHistory.length > 80) dustHistory.shift();
  if (mqHistory.length > 80) mqHistory.shift();

  $("sampleCount").textContent =
    historyData.length + " readings recorded in this browser session.";

  $("history").innerHTML = historyData.slice(-8).reverse().map(r =>
    `<tr>
      <td>${r.time}</td>
      <td>${r.temp == null ? "--" : Number(r.temp).toFixed(1)}</td>
      <td>${r.humidity == null ? "--" : Number(r.humidity).toFixed(1)}</td>
      <td>${Number(r.dust).toFixed(3)}</td>
      <td>${Number(r.mq).toFixed(3)}</td>
      <td>${r.A ? "YES" : "NO"}</td>
      <td>${r.B ? "YES" : "NO"}</td>
      <td>${r.C ? "YES" : "NO"}</td>
    </tr>`
  ).join("");
  drawChart();
}

function downloadCSV() {
  if (!historyData.length) {
    alert("No readings recorded yet.");
    return;
  }
  const columns = ["time", "temp", "humidity", "dust", "mq", "A", "B", "C"];
  const rows = [columns.join(",")];
  historyData.forEach(r => {
    rows.push(columns.map(k => {
      const value = r[k] ?? "";
      return typeof value === "string" && value.includes(",")
        ? '"' + value.replace(/"/g, '""') + '"'
        : value;
    }).join(","));
  });

  const blob = new Blob([rows.join("\n")], {type: "text/csv;charset=utf-8;"});
  const url = URL.createObjectURL(blob);
  const a = document.createElement("a");
  a.href = url;
  a.download = "AirSense_Research_Data.csv";
  document.body.appendChild(a);
  a.click();
  a.remove();
  URL.revokeObjectURL(url);
}

function clearHistory() {
  if (!confirm("Clear the readings stored in this browser session? Download a CSV first if you need them.")) return;
  historyData = [];
  dustHistory = [];
  mqHistory = [];
  $("history").innerHTML = "";
  $("sampleCount").textContent = "0 readings recorded in this browser session.";
  drawChart();
}

async function updateDashboard() {
  try {
    const response = await fetch("/data");
    if (!response.ok) throw new Error("Server unavailable");
    const d = await response.json();

    $("connection").textContent = "ESP32 connected";
    $("connection").className = "status";

    $("temp").textContent = d.temperature == null ? "--" : Number(d.temperature).toFixed(1);
    $("hum").textContent = d.humidity == null ? "--" : Number(d.humidity).toFixed(1);
    $("dust").textContent = Number(d.dust).toFixed(3);
    $("mq").textContent = Number(d.mq).toFixed(3);

    $("baseline").textContent = d.baselineReady
      ? "Baseline READY | Dust: " + Number(d.baselineDust).toFixed(3) +
        " V | MQ-135: " + Number(d.baselineMQ).toFixed(3) + " V"
      : "Collecting baseline: " + d.baselineCount + "/20 readings";

    setStatus("statusA", d.fixedAlert);
    setStatus("statusB", d.adaptiveAlert);
    setStatus("statusC", d.humidityAlert);

    $("countA").textContent = d.fixedCount;
    $("countB").textContent = d.adaptiveCount;
    $("countC").textContent = d.humidityCount;
    addHistory(d);
  } catch (error) {
    $("connection").textContent = "Connection lost";
    $("connection").className = "status alert";
  }
}

updateDashboard();
setInterval(updateDashboard, 2500);
</script>
</body>
</html>
)rawliteral";

// ---------------- SHARP SENSOR ----------------
float readDustSensor() {
  long total = 0;
  for (int i = 0; i < 10; i++) {
    digitalWrite(SHARP_LED_PIN, LOW);
    delayMicroseconds(280);
    int raw = analogRead(SHARP_VO_PIN);
    delayMicroseconds(40);
    digitalWrite(SHARP_LED_PIN, HIGH);
    delayMicroseconds(9680);
    total += raw;
  }
  float averageRaw = total / 10.0f;
  return (averageRaw / 4095.0f) * 3.3f;
}

// ---------------- MQ135 SENSOR ----------------
float readMQSensor() {
  long total = 0;
  for (int i = 0; i < 10; i++) {
    total += analogReadMilliVolts(MQ135_PIN);
    delay(2);
  }
  return (total / 10.0f) / 1000.0f;
}

// ---------------- BASELINE ----------------
void updateBaseline() {
  if (baselineReady) return;

  if (isfinite(temperature) && isfinite(humidity)) {
    dustSum += dustVoltage;
    mqSum += mqVoltage;
    tempSum += temperature;
    humiditySum += humidity;
    baselineCount++;

    if (baselineCount >= BASELINE_SAMPLES) {
      baselineDust = dustSum / baselineCount;
      baselineMQ = mqSum / baselineCount;
      baselineTemp = tempSum / baselineCount;
      baselineHumidity = humiditySum / baselineCount;
      baselineReady = true;
      Serial.println("BASELINE READY");
    }
  }
}

// ---------------- DETECTION METHODS ----------------
void evaluateMethods() {
  fixedAlert = false;
  adaptiveAlert = false;
  humidityAlert = false;

  if (!baselineReady) return;
  if (!isfinite(humidity)) return;

  // METHOD A: Fixed experimental thresholds
  fixedAlert =
    dustVoltage >= FIXED_DUST_THRESHOLD ||
    mqVoltage >= FIXED_MQ_THRESHOLD;
  if (fixedAlert) fixedAlertSamples++;

  // METHOD B: Baseline + persistence
  bool adaptiveCandidate =
    dustVoltage >= baselineDust * PERSISTENCE_RATIO ||
    mqVoltage >= baselineMQ * PERSISTENCE_RATIO;

  if (adaptiveCandidate) adaptiveStreak++;
  else adaptiveStreak = 0;

  adaptiveAlert = adaptiveStreak >= REQUIRED_READINGS;
  if (adaptiveAlert) adaptiveAlertSamples++;

  // METHOD C: Baseline + persistence + humidity context
  float humidityDifference = fabs(humidity - baselineHumidity);
  float adjustment = HUMIDITY_COEFFICIENT * humidityDifference;
  adjustment = min(adjustment, MAX_HUMIDITY_ADJUSTMENT);

  float humidityAwareMultiplier = PERSISTENCE_RATIO + adjustment;

  bool humidityCandidate =
    dustVoltage >= baselineDust * humidityAwareMultiplier ||
    mqVoltage >= baselineMQ * humidityAwareMultiplier;

  if (humidityCandidate) humidityStreak++;
  else humidityStreak = 0;

  humidityAlert = humidityStreak >= REQUIRED_READINGS;
  if (humidityAlert) humidityAlertSamples++;
}

// ---------------- JSON DATA ----------------
void handleData() {
  String json = "{";

  json += "\"temperature\":";
  json += isfinite(temperature) ? String(temperature, 1) : "null";

  json += ",\"humidity\":";
  json += isfinite(humidity) ? String(humidity, 1) : "null";

  json += ",\"dust\":" + String(dustVoltage, 3);
  json += ",\"mq\":" + String(mqVoltage, 3);

  json += ",\"baselineReady\":";
  json += baselineReady ? "true" : "false";

  json += ",\"baselineCount\":" + String(baselineCount);
  json += ",\"baselineDust\":" + String(baselineDust, 3);
  json += ",\"baselineMQ\":" + String(baselineMQ, 3);

  json += ",\"fixedAlert\":";
  json += fixedAlert ? "true" : "false";

  json += ",\"adaptiveAlert\":";
  json += adaptiveAlert ? "true" : "false";

  json += ",\"humidityAlert\":";
  json += humidityAlert ? "true" : "false";

  json += ",\"fixedCount\":" + String(fixedAlertSamples);
  json += ",\"adaptiveCount\":" + String(adaptiveAlertSamples);
  json += ",\"humidityCount\":" + String(humidityAlertSamples);

  json += "}";
  server.send(200, "application/json", json);
}

// ---------------- SENSOR UPDATE ----------------
void updateSensors() {
  temperature = dht.readTemperature();
  humidity = dht.readHumidity();

  dustVoltage = readDustSensor();
  mqVoltage = readMQSensor();

  updateBaseline();
  evaluateMethods();

  Serial.print("Temp: ");
  Serial.print(temperature);
  Serial.print(" C | Humidity: ");
  Serial.print(humidity);
  Serial.print(" % | Dust: ");
  Serial.print(dustVoltage, 3);
  Serial.print(" V | MQ135: ");
  Serial.print(mqVoltage, 3);
  Serial.print(" V | Baseline: ");
  Serial.println(baselineReady ? "READY" : "COLLECTING");
}

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(115200);

  pinMode(SHARP_LED_PIN, OUTPUT);
  digitalWrite(SHARP_LED_PIN, HIGH);

  analogReadResolution(12);
  analogSetPinAttenuation(SHARP_VO_PIN, ADC_11db);
  analogSetPinAttenuation(MQ135_PIN, ADC_11db);

  dht.begin();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, password);

  Serial.println();
  Serial.println("AirSense Research Starting...");
  Serial.print("Wi-Fi: ");
  Serial.println(ssid);
  Serial.print("Dashboard: http://");
  Serial.println(WiFi.softAPIP());

  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html", webpage);
  });

  server.on("/data", HTTP_GET, handleData);
  server.begin();

  Serial.println("Web server started.");
}

// ---------------- LOOP ----------------
void loop() {
  server.handleClient();

  if (millis() - lastSensorRead >= SENSOR_INTERVAL) {
    lastSensorRead = millis();
    updateSensors();
  }
}
