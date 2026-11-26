#include <Arduino.h>
#include "sensors.h"
#include "espnow_packet.h"

static SensorPacket g_packet;
static uint32_t g_seq = 0;

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println("======================================================");
    Serial.println(" Node 2: Wireless Environment & Presence Node");
    Serial.println(" Board  : YoloUNO ESP32-S3 (WROOM-1)");
    Serial.println(" Sensors: DHT20 (I2C) + MS-CDS05 (A0) + AM312 (GPIO 18)");
    Serial.println("======================================================");

    initSensors();
}

void loop() {
    g_seq++;
    g_packet.seq = g_seq;

    readAllSensors(g_packet);

    // Blink status LED
    digitalWrite(PIN_STATUS_LED, HIGH);
    delay(50);
    digitalWrite(PIN_STATUS_LED, LOW);

    // Print formatted telemetry
    Serial.printf("[Node 2 #%lu] Temp: %.1f C | Humi: %.1f %% | Light: %.0f lux | Presence: %s\n",
                  g_packet.seq,
                  g_packet.temperature,
                  g_packet.humidity,
                  g_packet.light_lux,
                  g_packet.presence ? "PRESENT" : "EMPTY");

    // Telemetry rate: Every 2 seconds
    delay(1950);
}
