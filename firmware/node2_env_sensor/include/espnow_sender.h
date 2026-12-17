#pragma once
#include <Arduino.h>
#include "espnow_packet.h"

// ============================================================================
// ESP-NOW Wireless Sender Module on Node 2 (Technology Code: T06 - 1.5 pts)
// Transmits SensorPacket to Node 1 and tracks latency / packet loss metrics
// ============================================================================

extern volatile uint32_t g_espnowSentCount;     // Total packets sent via esp_now_send()
extern volatile uint32_t g_espnowSuccessCount;  // Packets acknowledged (ESP_NOW_SEND_SUCCESS)
extern volatile uint32_t g_espnowFailCount;     // Packets failed/lost (ESP_NOW_SEND_FAIL)
extern volatile float    g_lastLatencyMs;       // Transmission latency of last packet (ms)

// Initialize Wi-Fi Station mode, auto-detect Node 1 channel, init ESP-NOW & peer
bool initEspNowSender();

// Scan Wi-Fi for Node 1's "SmartDesk_Clock_AP" and sync ESP-NOW radio channel
bool syncChannelWithNode1AP();

// Transmit a 21-byte SensorPacket struct to Node 1 over ESP-NOW
bool sendEspNowPacket(const SensorPacket &packet);

// Dynamically update Node 1 receiver MAC address and Wi-Fi channel at runtime
bool setEspNowTarget(const uint8_t newMac[6], uint8_t channel);

// Format current target Node 1 MAC address as "XX:XX:XX:XX:XX:XX"
void getReceiverMacString(char *outBuf, size_t len);

// Return current active ESP-NOW Wi-Fi channel
uint8_t getEspNowChannel();
