#include "mainserver.h"
#include "clock_pomodoro.h"
#include "espnow_receiver.h"
#include "ota_updater.h"

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#ifndef FIRMWARE_TITLE
#define FIRMWARE_TITLE "SmartDeskClock"
#endif

#include <WiFi.h>
#include <WebServer.h>
#include <time.h>

bool g_isAPMode = true;
static WebServer server(80);

static String sta_ssid     = WIFI_SSID;
static String sta_password = WIFI_PASSWORD;
static bool   connecting   = false;
static unsigned long connect_start_ms = 0;

static String buildMainPage() {
    char clockStr[16];
    getFormattedTime(clockStr, sizeof(clockStr));

    uint8_t pomo_m = g_clockState.pomo_remaining_sec / 60;
    uint8_t pomo_s = g_clockState.pomo_remaining_sec % 60;
    char pomoStr[16];
    snprintf(pomoStr, sizeof(pomoStr), "%02u:%02u", pomo_m, pomo_s);

    char alarmStr[16];
    snprintf(alarmStr, sizeof(alarmStr), "%02d:%02d", g_clockState.alarm_hour, g_clockState.alarm_minute);

    return R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Smart Desk Clock - YoloUNO ESP32-S3 (T07)</title>
  <style>
    * { box-sizing: border-box; }
    body {
      font-family: "Segoe UI", Roboto, Arial, sans-serif;
      background: #0f172a;
      color: #f8fafc;
      margin: 0;
      padding: 20px;
      display: flex;
      flex-direction: column;
      align-items: center;
      min-height: 100vh;
    }
    .card {
      background: linear-gradient(145deg, #1e293b, #0f172a);
      border: 1px solid #334155;
      border-radius: 20px;
      padding: 24px;
      width: 100%;
      max-width: 460px;
      box-shadow: 0 10px 30px rgba(0,0,0,0.45);
    }
    .header {
      text-align: center;
      border-bottom: 1px solid #334155;
      padding-bottom: 14px;
      margin-bottom: 16px;
    }
    .badge {
      display: inline-block;
      background: #0284c7;
      color: #fff;
      font-size: 0.78rem;
      padding: 4px 10px;
      border-radius: 99px;
      font-weight: 600;
    }
    .clock-box {
      display: flex;
      justify-content: space-around;
      background: #090d16;
      border: 1px solid #1e293b;
      border-radius: 14px;
      padding: 14px;
      margin-bottom: 16px;
      text-align: center;
    }
    .clock-val {
      font-size: 1.75rem;
      font-weight: 700;
      color: #38bdf8;
      font-family: monospace;
    }
    .pomo-val {
      font-size: 1.75rem;
      font-weight: 700;
      color: #4ade80;
      font-family: monospace;
    }
    .label {
      font-size: 0.8rem;
      color: #94a3b8;
      margin-bottom: 4px;
    }
    .grid {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 10px;
      margin-bottom: 16px;
    }
    .metric {
      background: #1e293b;
      padding: 12px;
      border-radius: 12px;
      text-align: center;
      border: 1px solid #334155;
    }
    .metric span {
      display: block;
      font-size: 1.35rem;
      font-weight: 700;
      color: #2dd4bf;
      margin-top: 4px;
    }
    .btn-row {
      display: flex;
      gap: 10px;
      margin-bottom: 12px;
      flex-wrap: wrap;
    }
    button {
      flex: 1;
      background: #0ea5e9;
      color: #fff;
      font-weight: 600;
      border: none;
      border-radius: 12px;
      padding: 11px 14px;
      cursor: pointer;
      font-size: 0.95rem;
      transition: transform 0.15s, background 0.2s;
    }
    button:hover { background: #0284c7; transform: translateY(-1px); }
    button.green { background: #10b981; }
    button.green:hover { background: #059669; }
    button.amber { background: #f59e0b; color: #000; }
    button.secondary { background: #334155; }
    .alarm-box {
      background: #1e293b;
      padding: 12px;
      border-radius: 12px;
      margin-bottom: 14px;
      display: flex;
      flex-wrap: wrap;
      align-items: center;
      justify-content: space-between;
      gap: 8px;
    }
    input[type="time"] {
      background: #0f172a;
      color: #fff;
      border: 1px solid #475569;
      border-radius: 8px;
      padding: 7px 10px;
      font-size: 1rem;
    }
    .footer {
      font-size: 0.8rem;
      color: #94a3b8;
      text-align: center;
      margin-top: 8px;
    }
  </style>
</head>
<body>
  <div class="card">
    <div class="header">
      <span class="badge">YoloUNO ESP32-S3 &bull; FW v)rawliteral" + String(FIRMWARE_VERSION) + R"rawliteral(</span>
      <h2 style="margin:10px 0 4px 0;">⏰ Smart Desk Clock</h2>
      <div id="srcTag" style="font-size:0.82rem;color:#94a3b8;">Checking DHT20 sensor...</div>
    </div>

    <div class="clock-box">
      <div>
        <div class="label">SYSTEM TIME (NTP)</div>
        <div class="clock-val" id="clock">)rawliteral" + String(clockStr) + R"rawliteral(</div>
      </div>
      <div>
        <div class="label">POMODORO (<span id="pomoState">IDLE</span>)</div>
        <div class="pomo-val" id="pomo">)rawliteral" + String(pomoStr) + R"rawliteral(</div>
      </div>
    </div>

    <div class="grid">
      <div class="metric">🌡️ Temperature (DHT20)<span id="temp">)rawliteral" + String(g_latestSensorData.temperature, 1) + R"rawliteral( &deg;C</span></div>
      <div class="metric">💧 Humidity (DHT20)<span id="hum">)rawliteral" + String(g_latestSensorData.humidity, 1) + R"rawliteral( %</span></div>
      <div class="metric">☀️ Desk Light<span id="lux">)rawliteral" + String(g_latestSensorData.light_lux, 0) + R"rawliteral( lux</span></div>
      <div class="metric">🪑 User Presence<span id="pres">)rawliteral" + String(g_latestSensorData.presence ? "Present" : "Empty") + R"rawliteral(</span></div>
    </div>

    <div class="btn-row">
      <button onclick="toggleTarget('lamp')">💡 Desk Lamp: <span id="lampTxt">)rawliteral" + String(g_clockState.lamp_state ? "ON" : "OFF") + R"rawliteral(</span></button>
      <button class="green" onclick="toggleTarget('pomo')">🍅 Toggle Pomodoro</button>
    </div>

    <div class="btn-row">
      <button class="amber" onclick="setLampColor(255,220,180)">Warm (Study)</button>
      <button class="green" onclick="setLampColor(0,255,100)">Green (Break)</button>
      <button class="secondary" onclick="setLampColor(0,180,255)">Cool Blue</button>
    </div>

    <div class="alarm-box">
      <div>
        <div class="label">ALARM (<span id="alarmTxt">)rawliteral" + String(g_clockState.alarm_enabled ? ("ON " + String(alarmStr)) : "OFF") + R"rawliteral(</span>)</div>
        <input type="time" id="alarmTime" value=")rawliteral" + String(alarmStr) + R"rawliteral(">
      </div>
      <div style="display:flex;gap:6px;">
        <button style="flex:0 0 auto;padding:10px 12px;" onclick="saveAlarm()">🔔 Save</button>
        <button class="secondary" style="flex:0 0 auto;padding:10px 12px;" onclick="disableAlarm()">🔕 Off</button>
      </div>
    </div>

    <button class="secondary" style="width:100%;" onclick="window.location='/settings'">⚙️ Wi-Fi Setup &amp; OTA Update (T14)</button>
    <div class="footer" id="netInfo">MAC: )rawliteral" + WiFi.macAddress() + R"rawliteral(</div>
  </div>

  <script>
    function toggleTarget(t) {
      fetch('/toggle?target=' + t)
        .then(r => r.json())
        .then(updateUI);
    }
    function setLampColor(r, g, b) {
      fetch(`/lamp-color?r=${r}&g=${g}&b=${b}`)
        .then(r => r.json())
        .then(updateUI);
    }
    function saveAlarm() {
      const val = document.getElementById('alarmTime').value || '07:00';
      const parts = val.split(':');
      fetch(`/set-alarm?hour=${parts[0]}&min=${parts[1]}&enabled=1`)
        .then(r => r.json())
        .then(updateUI);
    }
    function disableAlarm() {
      fetch('/set-alarm?enabled=0')
        .then(r => r.json())
        .then(updateUI);
    }
    function updateUI(d) {
      if (!d) return;
      document.getElementById('clock').innerText = d.clock;
      document.getElementById('pomo').innerText = d.pomo;
      document.getElementById('pomoState').innerText = d.pomo_state;
      document.getElementById('temp').innerHTML = d.temp.toFixed(1) + ' &deg;C';
      document.getElementById('hum').innerText = d.hum.toFixed(1) + ' %';
      document.getElementById('lux').innerText = d.lux.toFixed(0) + ' lux';
      document.getElementById('pres').innerText = d.presence ? 'Present' : 'Empty';
      document.getElementById('lampTxt').innerText = d.lamp ? 'ON' : 'OFF';
      document.getElementById('alarmTxt').innerText = d.alarm_enabled ? ('ON ' + d.alarm) : 'OFF';
      document.getElementById('srcTag').innerText = d.sensor_src;
    }
    setInterval(() => {
      fetch('/sensors').then(r => r.json()).then(updateUI).catch(()=>{});
    }, 2000);
  </script>
</body>
</html>
)rawliteral";
}

static String buildSettingsPage() {
    String staIp = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP().toString() : "Disconnected";
    return R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Wi-Fi &amp; OTA Settings - Smart Desk Clock</title>
  <style>
    * { box-sizing: border-box; }
    body {
      font-family: "Segoe UI", Arial, sans-serif;
      background: #0f172a;
      color: #f8fafc;
      margin: 0;
      padding: 20px;
      display: flex;
      flex-direction: column;
      align-items: center;
    }
    .card {
      background: #1e293b;
      border: 1px solid #334155;
      border-radius: 20px;
      padding: 24px;
      width: 100%;
      max-width: 440px;
    }
    input {
      width: 100%;
      padding: 10px 12px;
      border-radius: 10px;
      border: 1px solid #475569;
      background: #0f172a;
      color: #fff;
      margin-bottom: 12px;
    }
    button {
      background: #0ea5e9;
      color: #fff;
      border: none;
      border-radius: 10px;
      padding: 10px 16px;
      font-weight: 600;
      cursor: pointer;
      width: 100%;
      margin-bottom: 10px;
    }
    button.ota { background: #8b5cf6; }
    button.back { background: #475569; }
    .status { font-size: 0.88rem; color: #38bdf8; margin: 8px 0; }
  </style>
</head>
<body>
  <div class="card">
    <h2>⚙️ Wi-Fi Configuration (STA Mode)</h2>
    <div class="status">STA IP: )rawliteral" + staIp + R"rawliteral( | AP IP: )rawliteral" + WiFi.softAPIP().toString() + R"rawliteral(</div>
    <form id="wifiForm">
      <input id="ssid" type="text" placeholder="Wi-Fi Network Name (SSID)" value=")rawliteral" + sta_ssid + R"rawliteral(" required>
      <input id="pass" type="password" placeholder="Wi-Fi Password">
      <button type="submit">📶 Connect Wi-Fi &amp; Sync NTP</button>
    </form>

    <hr style="border-color:#334155;margin:18px 0;">
    <h3>🚀 OTA Firmware Update (T14)</h3>
    <div class="status">Current Firmware: )rawliteral" + String(FIRMWARE_TITLE) + " v" + String(FIRMWARE_VERSION) + R"rawliteral(</div>
    <button class="ota" onclick="triggerCoreIotOta()">☁️ Check &amp; Update from CoreIOT (T14)</button>
    <input id="otaUrl" type="text" placeholder="Optional: Direct .bin URL (HTTP / HTTPS)">
    <button class="secondary" onclick="triggerCustomOta()">⬇️ Flash from Custom URL</button>

    <div id="msg" class="status"></div>
    <button class="back" onclick="window.location='/'">⬅️ Back to Dashboard</button>
  </div>

  <script>
    document.getElementById('wifiForm').onsubmit = function(e) {
      e.preventDefault();
      const s = encodeURIComponent(document.getElementById('ssid').value);
      const p = encodeURIComponent(document.getElementById('pass').value);
      document.getElementById('msg').innerText = 'Connecting to Wi-Fi...';
      fetch(`/connect?ssid=${s}&pass=${p}`).then(r => r.text()).then(t => {
        document.getElementById('msg').innerText = t;
      });
    };
    function triggerCoreIotOta() {
      document.getElementById('msg').innerText = 'Checking CoreIOT for OTA firmware update...';
      fetch('/ota').then(r => r.text()).then(t => {
        document.getElementById('msg').innerText = t;
      });
    }
    function triggerCustomOta() {
      const raw = document.getElementById('otaUrl').value.trim();
      if (!raw) {
        document.getElementById('msg').innerText = 'Enter a direct .bin URL first, or click Check & Update from CoreIOT.';
        return;
      }
      document.getElementById('msg').innerText = 'Starting OTA firmware update...';
      fetch(`/ota?url=${encodeURIComponent(raw)}`).then(r => r.text()).then(t => {
        document.getElementById('msg').innerText = t;
      });
    }
  </script>
</body>
</html>
)rawliteral";
}

static String buildSensorsJson() {
    char clockStr[16];
    getFormattedTime(clockStr, sizeof(clockStr));

    uint8_t pomo_m = g_clockState.pomo_remaining_sec / 60;
    uint8_t pomo_s = g_clockState.pomo_remaining_sec % 60;
    char pomoStr[16];
    snprintf(pomoStr, sizeof(pomoStr), "%02u:%02u", pomo_m, pomo_s);

    char alarmStr[16];
    snprintf(alarmStr, sizeof(alarmStr), "%02d:%02d", g_clockState.alarm_hour, g_clockState.alarm_minute);

    const char *pomoStateStr = (g_clockState.pomo_state == POMO_FOCUS_RUNNING) ? "FOCUS" :
                               (g_clockState.pomo_state == POMO_BREAK_RUNNING) ? "BREAK" : "IDLE";

    String sensorSrc = (g_receivedPacketCount > 0)
        ? ("ESP-NOW Node 2 (Packet #" + String(g_receivedPacketCount) + ")")
        : (g_hasLocalDHT20 ? "Local DHT20 on I2C Bus (0x38)" : "DHT20 Not Detected (Default Values)");

    String json = "{";
    json += "\"fw\":\"" + String(FIRMWARE_VERSION) + "\",";
    json += "\"clock\":\"" + String(clockStr) + "\",";
    json += "\"pomo\":\"" + String(pomoStr) + "\",";
    json += "\"pomo_state\":\"" + String(pomoStateStr) + "\",";
    json += "\"temp\":" + String(g_latestSensorData.temperature, 1) + ",";
    json += "\"hum\":" + String(g_latestSensorData.humidity, 1) + ",";
    json += "\"lux\":" + String(g_latestSensorData.light_lux, 0) + ",";
    json += "\"presence\":" + String(g_latestSensorData.presence ? 1 : 0) + ",";
    json += "\"lamp\":" + String(g_clockState.lamp_state ? 1 : 0) + ",";
    json += "\"alarm\":\"" + String(alarmStr) + "\",";
    json += "\"alarm_enabled\":" + String(g_clockState.alarm_enabled ? 1 : 0) + ",";
    json += "\"sensor_src\":\"" + sensorSrc + "\"";
    json += "}";
    return json;
}

static void handleRoot() {
    server.send(200, "text/html", buildMainPage());
}

static void handleSensors() {
    server.send(200, "application/json", buildSensorsJson());
}

static void handleToggle() {
    String target = server.arg("target");
    if (target == "lamp") {
        setDeskLamp(!g_clockState.lamp_state, g_clockState.lamp_r, g_clockState.lamp_g, g_clockState.lamp_b);
        triggerBuzzerBeep(60);
        Serial.printf("[WebServer T07] Desk Lamp toggled -> %s\n", g_clockState.lamp_state ? "ON" : "OFF");
    } else if (target == "pomo") {
        togglePomodoroSession();
    }
    server.send(200, "application/json", buildSensorsJson());
}

static void handleLampColor() {
    uint8_t r = (uint8_t)server.arg("r").toInt();
    uint8_t g = (uint8_t)server.arg("g").toInt();
    uint8_t b = (uint8_t)server.arg("b").toInt();
    setDeskLamp(true, r, g, b);
    triggerBuzzerBeep(60);
    Serial.printf("[WebServer T07] Desk Lamp RGB set to (%u, %u, %u)\n", r, g, b);
    server.send(200, "application/json", buildSensorsJson());
}

static void handleSetAlarm() {
    if (server.hasArg("hour")) g_clockState.alarm_hour = server.arg("hour").toInt() % 24;
    if (server.hasArg("min"))  g_clockState.alarm_minute = server.arg("min").toInt() % 60;
    if (server.hasArg("toggle")) {
        g_clockState.alarm_enabled = !g_clockState.alarm_enabled;
    } else if (server.hasArg("enabled")) {
        g_clockState.alarm_enabled = (server.arg("enabled").toInt() != 0);
    }
    g_clockState.alarm_ringing = false;
    if (!g_clockState.alarm_enabled) {
        noTone(BUZZER_PIN);
    }
    triggerBuzzerBeep(60);
    Serial.printf("[WebServer T07] Alarm updated -> %02d:%02d (%s)\n",
                  g_clockState.alarm_hour,
                  g_clockState.alarm_minute,
                  g_clockState.alarm_enabled ? "ENABLED" : "DISABLED");
    server.send(200, "application/json", buildSensorsJson());
}

static void handleSettings() {
    server.send(200, "text/html", buildSettingsPage());
}

static void startStaConnection() {
    if (sta_ssid.length() == 0 || sta_ssid == "YOUR_WIFI_SSID") return;
    WiFi.disconnect(false);
    delay(100);
    WiFi.mode(WIFI_AP_STA);
    if (sta_password.length() == 0 || sta_password == "YOUR_WIFI_PASSWORD") {
        WiFi.begin(sta_ssid.c_str());
    } else {
        WiFi.begin(sta_ssid.c_str(), sta_password.c_str());
    }
    connecting = true;
    connect_start_ms = millis();
    Serial.printf("[Wi-Fi] Connecting to STA SSID: %s ...\n", sta_ssid.c_str());
}

static void handleConnect() {
    sta_ssid     = server.arg("ssid");
    sta_password = server.arg("pass");
    server.send(200, "text/plain", "Connecting to Wi-Fi '" + sta_ssid + "'... Check Serial Monitor for LAN IP.");
    startStaConnection();
}

static void handleOta() {
    String url = server.arg("url");
    url.trim();
    if (url.length() == 0) {
        server.send(200, "text/plain", "Checking CoreIOT for OTA firmware update... Watch Serial Monitor.");
    } else {
        server.send(200, "text/plain", "Starting OTA firmware update from: " + url);
    }
    delay(200);
    performOTAUpdate(url);
}

void initOnDeviceWebServer() {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_SSID, AP_PASSWORD);

    Serial.println("------------------------------------------------------");
    Serial.printf("[WebServer T07] Access Point SSID : %s (Password: %s)\n", AP_SSID, AP_PASSWORD);
    Serial.printf("[WebServer T07] Open in Browser   : http://%s/\n", WiFi.softAPIP().toString().c_str());
    Serial.println("------------------------------------------------------");

    if (String(WIFI_SSID) != "YOUR_WIFI_SSID" && strlen(WIFI_SSID) > 0) {
        startStaConnection();
    }

    server.on("/", HTTP_GET, handleRoot);
    server.on("/sensors", HTTP_GET, handleSensors);
    server.on("/toggle", HTTP_GET, handleToggle);
    server.on("/lamp-color", HTTP_GET, handleLampColor);
    server.on("/set-alarm", HTTP_GET, handleSetAlarm);
    server.on("/settings", HTTP_GET, handleSettings);
    server.on("/connect", HTTP_GET, handleConnect);
    server.on("/ota", HTTP_GET, handleOta);
    server.begin();
}

static void taskWebServer(void *pvParameters) {
    for (;;) {
        server.handleClient();

        if (connecting) {
            if (WiFi.status() == WL_CONNECTED) {
                connecting = false;
                g_isAPMode = false;
                configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, NTP_SERVER);
                Serial.println("======================================================");
                Serial.printf("[Wi-Fi STA] Connected! Local LAN IP: http://%s/ (Channel: %d)\n", WiFi.localIP().toString().c_str(), (int)WiFi.channel());
                Serial.println("[NTP Clock] Synchronizing real-time clock with pool.ntp.org (GMT+7)...");
                Serial.println("======================================================");
                reportCoreIotFwState("UPDATED");
            } else if (millis() - connect_start_ms > 18000) {
                connecting = false;
                g_isAPMode = true;
                Serial.println("[Wi-Fi STA] Connection timeout (18s). AP Mode remains active at http://192.168.4.1/");
            }
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void startWebServerTask() {
    xTaskCreatePinnedToCore(
        taskWebServer,
        "WebServerT07",
        8192,
        NULL,
        1,
        NULL,
        1
    );
}
