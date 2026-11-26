#pragma once
#include <Arduino.h>

// ============================================================================
// Shared ESP-NOW Telemetry Packet Structure (T06)
// Must match identically between Node 2 (Sender) and Node 1 (Receiver)
// ============================================================================

typedef struct __attribute__((packed)) {
    float temperature;      // Ambient temperature in Celsius (from DHT20)
    float humidity;         // Relative humidity in % (from DHT20)
    float light_lux;        // Desk illuminance in lux (from BH1750)
    bool  presence;         // true = User sitting at desk, false = Empty (from PIR)
    uint32_t seq;           // Packet sequence number (for Chapter 4 packet loss test)
    uint32_t timestamp_ms;  // Sender millis() timestamp
} SensorPacket;

extern volatile SensorPacket g_latestSensorData;
extern volatile uint32_t g_receivedPacketCount;

void initEspNowReceiver();
