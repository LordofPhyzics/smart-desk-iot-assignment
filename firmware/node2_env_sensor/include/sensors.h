#pragma once
#include <Arduino.h>
#include "espnow_packet.h"

// ============================================================================
// Hardware Sensor Drivers (YoloUNO ESP32-S3)
// Supports DHT20 (I2C 0x38), BH1750 (I2C 0x23) / MS-CDS05 (Analog A0), PIR (GPIO 18)
// ============================================================================

#define PIN_I2C_SDA         11  // Grove I2C Serial Data (SDA)
#define PIN_I2C_SCL         12  // Grove I2C Serial Clock (SCL)
#define PIN_MSCDS05_AO      1   // Analog A0 on YoloUNO (ADC1_CHANNEL_0)
#define PIN_PIR_PRESENCE    18  // Digital PIR AM312 Human Presence Sensor
#define PIN_STATUS_LED      48  // Onboard Status Indicator LED

extern bool g_hasDHT20;         // True if DHT20 is detected at I2C 0x38
extern bool g_hasBH1750;        // True if BH1750 digital light sensor is at I2C 0x23

// Scan I2C bus and print detected sensor addresses (0x38 DHT20, 0x23 BH1750)
void scanNode2I2CBus();

// Initialize I2C bus, DHT20, BH1750 / MS-CDS05 Analog ADC, PIR GPIO, and Status LED
void initSensors();

// Read all sensors and populate a SensorPacket structure
bool readAllSensors(SensorPacket &packet);

// Read ambient light intensity in lux 
float readLightSensorLux();

// Read user desk presence state from PIR sensor (true = sitting, false = empty)
bool readPresence();
