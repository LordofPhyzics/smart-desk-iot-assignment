#include "espnow_receiver.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_idf_version.h>

// ============================================================================
// ESP-NOW Wireless Receiver Implementation on Node 1 (T06)
// Compatible with both ESP32 Arduino Core 2.x (IDF 4.x) and 3.x (IDF 5.x)
// ============================================================================

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
static void onEspNowDataRecv(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len) {
    const uint8_t *mac_addr = recv_info->src_addr;
#else
static void onEspNowDataRecv(const uint8_t *mac_addr, const uint8_t *incomingData, int len) {
#endif
    if (len != sizeof(SensorPacket)) {
        Serial.printf("[ESP-NOW T06] Ignored packet with unexpected size (%d bytes, expected %u)\n",
                      len, (unsigned int)sizeof(SensorPacket));
        return;
    }

    SensorPacket pkt;
    memcpy(&pkt, incomingData, sizeof(SensorPacket));

    g_latestSensorData.temperature  = pkt.temperature;
    g_latestSensorData.humidity     = pkt.humidity;
    g_latestSensorData.light_lux    = pkt.light_lux;
    g_latestSensorData.presence     = pkt.presence;
    g_latestSensorData.seq          = pkt.seq;
    g_latestSensorData.timestamp_ms = millis();
    g_receivedPacketCount = g_receivedPacketCount + 1;

    char macStr[18];
    snprintf(macStr, sizeof(macStr), "%02X:%02X:%02X:%02X:%02X:%02X",
             mac_addr[0], mac_addr[1], mac_addr[2],
             mac_addr[3], mac_addr[4], mac_addr[5]);

    Serial.printf("[ESP-NOW T06] Recv #%lu from %s | Seq=%lu | Temp=%.1fC Humi=%.1f%% Lux=%.0f Pres=%d\n",
                  (unsigned long)g_receivedPacketCount,
                  macStr,
                  (unsigned long)pkt.seq,
                  pkt.temperature,
                  pkt.humidity,
                  pkt.light_lux,
                  pkt.presence ? 1 : 0);
}

void initEspNowReceiver() {
    if (esp_now_init() != ESP_OK) {
        Serial.println("[ESP-NOW T06] Error initializing ESP-NOW receiver!");
        return;
    }

    esp_now_register_recv_cb(onEspNowDataRecv);
    Serial.printf("[ESP-NOW T06] Receiver initialized! Ready for packets from Node 2 (STA MAC: %s)\n",
                  WiFi.macAddress().c_str());
}
