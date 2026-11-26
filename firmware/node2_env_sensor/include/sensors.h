#pragma once
#include <Arduino.h>
#include "espnow_packet.h"

// Hardware Pin Definitions for Node 2 on YoloUNO ESP32-S3
#define PIN_I2C_SDA         11  // Grove I2C SDA
#define PIN_I2C_SCL         12  // Grove I2C SCL
#define PIN_MSCDS05_AO      1   // Analog A0 on YoloUNO (ADC1_CHANNEL_0)
#define PIN_PIR_PRESENCE    18  // Digital PIR AM312 Motion / Presence
#define PIN_STATUS_LED      48  // Onboard status LED

// Initialize all sensors (DHT20 I2C, MS-CDS05 Analog, PIR Digital)
void initSensors();

// Read all sensors and fill into SensorPacket structure
bool readAllSensors(SensorPacket &packet);

// Individual sensor reading functions
float readLightSensorLux();
bool  readPresence();
