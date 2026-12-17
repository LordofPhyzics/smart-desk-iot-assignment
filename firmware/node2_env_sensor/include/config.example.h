#pragma once
#include <stdint.h>

// ============================================================================
// Wireless Environment & Presence Satellite Node
// ============================================================================
// Node 2 firmware version
#define NODE2_FW_VERSION "1.0.0"   
// Sensor read & send interval 
#define TELEMETRY_INTERVAL_MS 5000    

// ESP-NOW Wireless Configuration 
// Default is Broadcast MAC (FF:FF:FF:FF:FF:FF) so Node 1 receives immediately.
// Replace with Node 1's STA MAC address for unicast hardware ACK.
#define NODE1_RECEIVER_MAC {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}
// Wi-Fi 2.4GHz channel for ESP-NOW 
#define ESPNOW_WIFI_CHANNEL 1         

// BLE GATT Environmental Sensing Server Configuration
// Advertised BLE device name
#define BLE_DEVICE_NAME "SmartDesk_Node2_BLE"  
// BLE Environmental Service UUID                
#define BLE_SERVICE_UUID "4fafc201-1fb5-459e-8fcc-c5c9c331914b" 
// BLE Telemetry Characteristic UUID
#define BLE_CHAR_TELEMETRY_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a8" 
