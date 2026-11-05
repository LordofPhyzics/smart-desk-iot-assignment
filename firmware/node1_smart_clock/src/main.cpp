#include <Arduino.h>
#include <WiFi.h>

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#include "espnow_receiver.h"
#include "clock_pomodoro.h"
#include "mainserver.h"

// Global state instances
volatile SensorPacket g_latestSensorData = {28.0f, 65.0f, 300.0f, false, 0, 0};
volatile uint32_t g_receivedPacketCount = 0;

DeskClockState g_clockState = {
    7, 0, false, false,     // Default Alarm: 07:00 (Disabled)
    false, 255, 220, 180,   // Default Desk Lamp: OFF (Warm White)
    POMO_IDLE, 25 * 60      // Default Pomodoro: 25 minutes
};

// Task 1: Heartbeat & Serial JSON Telemetry Output to PC Local Gateway (T08)
void taskGatewaySerialBridge(void *pvParameters) {
    for (;;) {
        // Print JSON telemetry every 5 seconds for PC Local Gateway (T08)
        Serial.printf(
            "{\"fw\":\"%s\",\"temp\":%.1f,\"humi\":%.1f,\"lux\":%.1f,\"presence\":%d,\"lamp\":%d,\"pomo_sec\":%lu,\"seq\":%lu}\n",
            FIRMWARE_VERSION,
            g_latestSensorData.temperature,
            g_latestSensorData.humidity,
            g_latestSensorData.light_lux,
            g_latestSensorData.presence ? 1 : 0,
            g_clockState.lamp_state ? 1 : 0,
            (unsigned long)g_clockState.pomo_remaining_sec,
            (unsigned long)g_latestSensorData.seq
        );

        digitalWrite(STATUS_LED_PIN, !digitalRead(STATUS_LED_PIN));
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    pinMode(STATUS_LED_PIN, OUTPUT);
    pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);

    WiFi.mode(WIFI_AP_STA);

    Serial.println("======================================================");
    Serial.println(" Smart Desk Clock - Node 1 (YoloUNO ESP32-S3)");
    Serial.printf(" Firmware Version : %s\n", FIRMWARE_VERSION);
    Serial.printf(" Total PSRAM      : %u bytes\n", ESP.getPsramSize());
    Serial.printf(" Node 1 STA MAC   : %s  <-- Copy to Node 2 ESP-NOW!\n", WiFi.macAddress().c_str());
    Serial.println("======================================================");

    // Initialize I2C 16x2 LCD, NeoPixel Desk Lamp, and Buzzer
    initClockAndPeripherals();
    startClockPomodoroTask();

    // Launch FreeRTOS Gateway Telemetry Task
    xTaskCreatePinnedToCore(
        taskGatewaySerialBridge,
        "GatewayBridge",
        4096,
        NULL,
        1,
        NULL,
        1
    );
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
