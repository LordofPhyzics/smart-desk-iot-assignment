#include "mainserver.h"
#include "clock_pomodoro.h"
#include "espnow_receiver.h"
#include "ota_updater.h"
#include "web_ui.h"

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#ifndef FIRMWARE_TITLE
#define FIRMWARE_TITLE "SmartDeskClock"
#endif

#include <ArduinoJson.h>
#include <WiFi.h>
#include <WebServer.h>
#include <math.h>
#include <time.h>

bool g_isAPMode = true;
static WebServer server(80);

static String sta_ssid     = WIFI_SSID;
static String sta_password = WIFI_PASSWORD;
static bool   connecting   = false;
static unsigned long connect_start_ms = 0;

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
    uint32_t pomoTotal = (g_clockState.pomo_state == POMO_BREAK_RUNNING) ? (5 * 60) : (25 * 60);

    String sensorSrc = (g_receivedPacketCount > 0)
        ? ("ESP-NOW Node 2 (Packet #" + String(g_receivedPacketCount) + ")")
        : (g_hasLocalDHT20 ? "Local DHT20 on I2C Bus (0x38)" : "DHT20 Not Detected (Default Values)");

    bool staConnected = (WiFi.status() == WL_CONNECTED);
    String safeSsid = (sta_ssid == "YOUR_WIFI_SSID") ? "" : sta_ssid;

    JsonDocument doc;
    doc["fw"]            = FIRMWARE_VERSION;
    doc["fw_title"]      = FIRMWARE_TITLE;
    doc["clock"]         = clockStr;
    doc["pomo"]          = pomoStr;
    doc["pomo_sec"]      = g_clockState.pomo_remaining_sec;
    doc["pomo_total"]    = pomoTotal;
    doc["pomo_state"]    = pomoStateStr;
    doc["temp"]          = roundf(g_latestSensorData.temperature * 10.0f) / 10.0f;
    doc["hum"]           = roundf(g_latestSensorData.humidity * 10.0f) / 10.0f;
    doc["lux"]           = roundf(g_latestSensorData.light_lux);
    doc["presence"]      = g_latestSensorData.presence ? 1 : 0;
    doc["sit_minutes"]   = g_clockState.sit_minutes;
    doc["lamp"]          = g_clockState.lamp_state ? 1 : 0;
    doc["lamp_r"]        = g_clockState.lamp_r;
    doc["lamp_g"]        = g_clockState.lamp_g;
    doc["lamp_b"]        = g_clockState.lamp_b;
    doc["buzzer_muted"]  = g_clockState.buzzer_muted ? 1 : 0;
    doc["alarm"]         = alarmStr;
    doc["alarm_enabled"] = g_clockState.alarm_enabled ? 1 : 0;
    doc["alarm_ringing"] = g_clockState.alarm_ringing ? 1 : 0;
    doc["sensor_src"]    = sensorSrc;
    doc["mac"]           = WiFi.macAddress();
    doc["ap_ip"]         = WiFi.softAPIP().toString();
    doc["sta_ip"]        = staConnected ? WiFi.localIP().toString() : "Disconnected";
    doc["sta_connected"] = staConnected ? 1 : 0;
    doc["sta_ssid"]      = safeSsid;
    doc["wifi_ch"]       = (int)WiFi.channel();
    doc["ota_status"]    = g_lastOtaStatus;

    String json;
    serializeJson(doc, json);
    return json;
}

static void handleRoot() {
    server.send_P(200, "text/html; charset=utf-8", DASHBOARD_HTML);
}

static void handleSettings() {
    server.send_P(200, "text/html; charset=utf-8", SETTINGS_HTML);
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

static void handleResetPomo() {
    resetPomodoroSession();
    Serial.println("[WebServer T07] Pomodoro reset -> 25:00 Focus");
    server.send(200, "application/json", buildSensorsJson());
}

static void handleLampColor() {
    uint8_t r = (uint8_t)constrain(server.arg("r").toInt(), 0, 255);
    uint8_t g = (uint8_t)constrain(server.arg("g").toInt(), 0, 255);
    uint8_t b = (uint8_t)constrain(server.arg("b").toInt(), 0, 255);
    setDeskLamp(true, r, g, b);
    triggerBuzzerBeep(60);
    Serial.printf("[WebServer T07] Desk Lamp RGB set to (%u, %u, %u)\n", r, g, b);
    server.send(200, "application/json", buildSensorsJson());
}

static void handleMute() {
    bool muted = server.hasArg("state") ? (server.arg("state").toInt() != 0) : !g_clockState.buzzer_muted;
    g_clockState.buzzer_muted = muted;
    if (muted) {
        g_clockState.alarm_ringing = false;
        stopBuzzer();
    } else {
        triggerBuzzerBeep(60);
    }
    Serial.printf("[WebServer T07] Buzzer -> %s\n", muted ? "MUTED" : "ACTIVE");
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
        stopBuzzer();
    } else {
        triggerBuzzerBeep(60);
    }
    Serial.printf("[WebServer T07] Alarm updated -> %02d:%02d (%s)\n",
                  g_clockState.alarm_hour,
                  g_clockState.alarm_minute,
                  g_clockState.alarm_enabled ? "ENABLED" : "DISABLED");
    server.send(200, "application/json", buildSensorsJson());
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
    server.on("/reset-pomo", HTTP_GET, handleResetPomo);
    server.on("/lamp-color", HTTP_GET, handleLampColor);
    server.on("/mute", HTTP_GET, handleMute);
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
