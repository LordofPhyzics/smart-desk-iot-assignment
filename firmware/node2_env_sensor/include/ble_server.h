#pragma once
#include <Arduino.h>
#include "espnow_packet.h"

// ============================================================================
// BLE GATT Environmental Sensor Server
// Broadcasts live sensor telemetry to Smartphone (nRF Connect) & PC Gateway (bleak)
// ============================================================================

// True when phone or PC Gateway is connected
extern volatile bool     g_bleClientConnected;  
// Total BLE notifications pushed
extern volatile uint32_t g_bleNotifyCount;      

// Initialize BLE device, GATT server, Environmental Service, Characteristic, and Advertising
bool initBleSensorServer();

// Update Characteristic value with latest JSON telemetry and notify connected BLE clients
void updateBleSensorTelemetry(const SensorPacket &packet);

