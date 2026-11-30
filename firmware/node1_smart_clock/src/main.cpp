#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoJson.h>

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#include "espnow_receiver.h"
#include "clock_pomodoro.h"
#include "mainserver.h"
#include "ota_updater.h"

// Global state instances
volatile SensorPacket g_latestSensorData = {28.0f, 65.0f, 300.0f, false, 0, 0};
volatile uint32_t g_receivedPacketCount = 0;

DeskClockState g_clockState = {
    7, 0, false, false,     // Default Alarm: 07:00 (Disabled)
    false, 255, 220, 180,   // Default Desk Lamp: OFF (Warm White)
    POMO_IDLE, 25 * 60,     // Default Pomodoro: 25 minutes
    false, 0, 0             // Default Buzzer unmuted, 0s continuous sitting
};

static void printDiagnosticsStatus() {
    char clockStr[16];
    getFormattedTime(clockStr, sizeof(clockStr));

    Serial.println("================ NODE 1 SYSTEM STATUS ================");
    Serial.printf(" Firmware Version : v%s\n", FIRMWARE_VERSION);
    Serial.printf(" STA MAC Address  : %s (Wi-Fi Channel: %d)\n", WiFi.macAddress().c_str(), (int)WiFi.channel());
    Serial.printf(" AP Web Dashboard : http://%s/ (SSID: %s, Pass: %s)\n",
                  WiFi.softAPIP().toString().c_str(), AP_SSID, AP_PASSWORD);
    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf(" STA LAN IP       : http://%s/\n", WiFi.localIP().toString().c_str());
    } else {
        Serial.println(" STA Wi-Fi Status : Not connected (AP Mode Active)");
    }
    Serial.printf(" Local DHT20 I2C  : %s\n", g_hasLocalDHT20 ? "CONNECTED (0x38)" : "NOT DETECTED");
    Serial.printf(" Local 16x2 LCD   : %s\n", g_hasLocalLCD   ? "CONNECTED"        : "NOT DETECTED");
    Serial.printf(" ESP-NOW Packets  : %lu received from Node 2\n", (unsigned long)g_receivedPacketCount);
    Serial.printf(" Live Telemetry   : Temp=%.1f C | Humi=%.1f %% | Lux=%.0f | Presence=%d\n",
                  g_latestSensorData.temperature,
                  g_latestSensorData.humidity,
                  g_latestSensorData.light_lux,
                  g_latestSensorData.presence ? 1 : 0);
    Serial.printf(" Clock & Pomodoro : %s | Pomodoro=%02lu:%02lu | Lamp=%s\n",
                  clockStr,
                  (unsigned long)(g_clockState.pomo_remaining_sec / 60),
                  (unsigned long)(g_clockState.pomo_remaining_sec % 60),
                  g_clockState.lamp_state ? "ON" : "OFF");
    Serial.println(" Commands: status | scan | lamp on | lamp off | pomo | help");
    Serial.println("======================================================");
}

static void handleSerialCommand(String line) {
    line.trim();
    if (line.length() == 0) return;

    // 1. Check if incoming line is a JSON RPC command from PC Local Gateway (T08)
    if (line.startsWith("{")) {
        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, line);
        if (!err) {
            const char *cmd = doc["cmd"] | doc["method"] | "";
            if (strcmp(cmd, "setLamp") == 0) {
                bool on = !doc["value"].isNull() ? doc["value"].as<bool>() : (!doc["params"].isNull() ? doc["params"].as<bool>() : false);
                setDeskLamp(on, g_clockState.lamp_r, g_clockState.lamp_g, g_clockState.lamp_b);
                triggerBuzzerBeep(80);
                Serial.printf("[Gateway RPC] setLamp -> %s\n", on ? "ON" : "OFF");
                Serial.printf("{\"type\":\"ack\",\"cmd\":\"setLamp\",\"value\":%s}\n", on ? "true" : "false");
            } else if (strcmp(cmd, "togglePomodoro") == 0) {
                togglePomodoroSession();
                Serial.println("{\"type\":\"ack\",\"cmd\":\"togglePomodoro\",\"value\":true}");
            } else if (strcmp(cmd, "resetPomodoro") == 0) {
                resetPomodoroSession();
                Serial.println("[Gateway RPC] resetPomodoro -> 25:00 Focus");
                Serial.println("{\"type\":\"ack\",\"cmd\":\"resetPomodoro\",\"value\":true}");
            } else if (strcmp(cmd, "muteBuzzer") == 0) {
                bool muted = !doc["value"].isNull() ? doc["value"].as<bool>() : (!doc["params"].isNull() ? doc["params"].as<bool>() : true);
                g_clockState.buzzer_muted = muted;
                if (muted) {
                    g_clockState.alarm_ringing = false;
                    noTone(BUZZER_PIN);
                }
                Serial.printf("[Gateway RPC] muteBuzzer -> %s\n", muted ? "MUTED" : "UNMUTED");
                Serial.printf("{\"type\":\"ack\",\"cmd\":\"muteBuzzer\",\"value\":%s}\n", muted ? "true" : "false");
            } else if (strcmp(cmd, "ota") == 0) {
                String url = doc["url"] | "";
                performOTAUpdate(url);
            }
            return;
        }
    }

    // 2. Sanitize string: remove all non-printable control chars (e.g. backspaces 0x08, CR 0x0D, escapes 0x1B)
    String clean = "";
    for (size_t i = 0; i < line.length(); i++) {
        char c = line[i];
        if (c >= 32 && c <= 126) {
            clean += c;
        }
    }
    clean.trim();
    if (clean.length() == 0) return;

    // Interactive CLI commands (using flexible matching so typing with IME/spaces works 100%)
    String lower = clean;
    lower.toLowerCase();

    if (lower == "help") {
        Serial.println("[CLI Help] Available commands: status, scan, lamp on, lamp off, pomo, ota <url>");
    } else if (lower.indexOf("status") >= 0) {
        printDiagnosticsStatus();
    } else if (lower.indexOf("scan") >= 0) {
        scanI2CBus();
    } else if (lower.indexOf("lamp on") >= 0) {
        setDeskLamp(true, 255, 220, 180);
        triggerBuzzerBeep(80);
        Serial.println("[CLI] Desk Lamp (NeoPixel GPIO 45) -> ON");
    } else if (lower.indexOf("lamp off") >= 0) {
        setDeskLamp(false);
        triggerBuzzerBeep(60);
        Serial.println("[CLI] Desk Lamp (NeoPixel GPIO 45) -> OFF");
    } else if (lower.indexOf("pomo") >= 0) {
        togglePomodoroSession();
    } else if (lower.startsWith("ota")) {
        String url = clean.length() > 4 ? clean.substring(4) : "";
        url.trim();
        performOTAUpdate(url);
    } else {
        Serial.printf("[CLI] Unknown command '%s'. Type 'help' for available commands.\n", clean.c_str());
    }
}

// Task: Bidirectional Serial JSON Bridge to PC Local Gateway (T08) & CLI Tester
void taskGatewaySerialBridge(void *pvParameters) {
    uint32_t lastPrintMs = 0;

    for (;;) {
        // Poll incoming Serial commands from Laptop / PC Gateway
        while (Serial.available() > 0) {
            String line = Serial.readStringUntil('\n');
            handleSerialCommand(line);
        }

        // Print JSON telemetry every 5 seconds matching PC Local Gateway (T08) & CoreIOT schema
        if (millis() - lastPrintMs >= 5000) {
            lastPrintMs = millis();
            const char *pomoStr = (g_clockState.pomo_state == POMO_FOCUS_RUNNING) ? "focus" :
                                  (g_clockState.pomo_state == POMO_BREAK_RUNNING) ? "break" : "idle";
            Serial.printf(
                "{\"type\":\"telemetry\",\"fw\":\"%s\",\"temperature\":%.1f,\"humidity\":%.1f,\"light\":%.1f,"
                "\"presence\":%d,\"lamp\":%s,\"buzzer_muted\":%s,\"pomodoro\":\"%s\",\"pomodoro_left\":%lu,"
                "\"sit_minutes\":%lu,\"seq\":%lu,\"dht20_local\":%d}\n",
                FIRMWARE_VERSION,
                g_latestSensorData.temperature,
                g_latestSensorData.humidity,
                g_latestSensorData.light_lux,
                g_latestSensorData.presence ? 1 : 0,
                g_clockState.lamp_state ? "true" : "false",
                g_clockState.buzzer_muted ? "true" : "false",
                pomoStr,
                (unsigned long)g_clockState.pomo_remaining_sec,
                (unsigned long)g_clockState.sit_minutes,
                (unsigned long)g_latestSensorData.seq,
                g_hasLocalDHT20 ? 1 : 0
            );

            digitalWrite(STATUS_LED_PIN, !digitalRead(STATUS_LED_PIN));
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void setup() {
    Serial.begin(115200);
    delay(1200);

    pinMode(STATUS_LED_PIN, OUTPUT);
    pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);

    WiFi.mode(WIFI_AP_STA);

    Serial.println("\n======================================================");
    Serial.println(" Smart Desk Clock - Node 1 (YoloUNO ESP32-S3)");
    Serial.printf(" Firmware Version : v%s\n", FIRMWARE_VERSION);
    Serial.printf(" Total PSRAM      : %lu bytes\n", (unsigned long)ESP.getPsramSize());
    Serial.printf(" Node 1 STA MAC   : %s  <-- Copy to Node 2 ESP-NOW!\n", WiFi.macAddress().c_str());
    Serial.println("======================================================");

    // 1. Initialize I2C Scanner, Local DHT20 (if plugged), 16x2 LCD, NeoPixel Lamp, Buzzer
    initClockAndPeripherals();

    // 2. Initialize On-Device Web Server (T07 - AP + STA mode on Port 80)
    initOnDeviceWebServer();

    // 3. Initialize ESP-NOW Wireless Receiver (T06)
    initEspNowReceiver();

    // 4. Start FreeRTOS Tasks
    startClockPomodoroTask();
    startWebServerTask();

    xTaskCreatePinnedToCore(
        taskGatewaySerialBridge,
        "GatewayBridge",
        8192,
        NULL,
        1,
        NULL,
        1
    );

    printDiagnosticsStatus();
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
