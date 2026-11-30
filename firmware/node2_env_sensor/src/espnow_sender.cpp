#include "espnow_sender.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_idf_version.h>

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

// Global transmission statistics for Chapter 4 measurements
volatile uint32_t g_espnowSentCount    = 0;
volatile uint32_t g_espnowSuccessCount = 0;
volatile uint32_t g_espnowFailCount    = 0;
volatile float    g_lastLatencyMs      = 0.0f;

static uint8_t  s_receiverMac[6]    = NODE1_RECEIVER_MAC;  // Target Node 1 MAC address
static uint8_t  s_wifiChannel       = ESPNOW_WIFI_CHANNEL; // Active Wi-Fi channel (1..13)
static uint32_t s_sendStartUs       = 0;                   // Timestamp before esp_now_send() in microseconds
static bool     s_espNowInitialized = false;               // True once esp_now_init() has succeeded

// Hardware send callback invoked when ESP-NOW frame transmission finishes
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)
static void onEspNowDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status)
#else
static void onEspNowDataSent(const uint8_t *mac_addr, esp_now_send_status_t status)
#endif
{
    // Compute transmission latency from esp_now_send() to ACK callback (convert us -> ms)
    uint32_t elapsedUs = micros() - s_sendStartUs;
    g_lastLatencyMs = (float)elapsedUs / 1000.0f;

    if (status == ESP_NOW_SEND_SUCCESS) {
        g_espnowSuccessCount = g_espnowSuccessCount + 1;
    } else {
        g_espnowFailCount = g_espnowFailCount + 1;
    }
}

// Apply radio channel on ESP32-S3 Wi-Fi transceiver
static void applyRadioChannel(uint8_t channel) {
    if (channel < 1 || channel > 13) return;
    s_wifiChannel = channel;
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_channel(s_wifiChannel, WIFI_SECOND_CHAN_NONE);
    esp_wifi_set_promiscuous(false);
}

// Register or update Node 1 MAC address in the ESP-NOW peer list
static bool registerReceiverPeer(const uint8_t mac[6]) {
    if (esp_now_is_peer_exist(mac)) {
        esp_now_del_peer(mac);
    }

    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, mac, 6);
    peerInfo.channel = 0;       // 0 = use current active Wi-Fi interface channel
    peerInfo.encrypt = false;   // Unencrypted for minimum latency

    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
        Serial.println("[ESP-NOW T06] ERROR: Failed to register Node 1 peer!");
        return false;
    }
    return true;
}

void getReceiverMacString(char *outBuf, size_t len) {
    snprintf(outBuf, len, "%02X:%02X:%02X:%02X:%02X:%02X",
             s_receiverMac[0], s_receiverMac[1], s_receiverMac[2],
             s_receiverMac[3], s_receiverMac[4], s_receiverMac[5]);
}

uint8_t getEspNowChannel() {
    return s_wifiChannel;
}

bool syncChannelWithNode1AP() {
    Serial.println("[ESP-NOW T06] Scanning for Node 1 AP ('SmartDesk_Clock_AP') to auto-sync Wi-Fi channel...");
    int n = WiFi.scanNetworks(false, false, false, 150);
    for (int i = 0; i < n; i++) {
        if (WiFi.SSID(i) == "SmartDesk_Clock_AP") {
            uint8_t detectedCh = (uint8_t)WiFi.channel(i);
            WiFi.scanDelete();
            applyRadioChannel(detectedCh);
            if (s_espNowInitialized) {
                registerReceiverPeer(s_receiverMac);
            }
            Serial.printf("[ESP-NOW T06] Auto-synced to Node 1 on Wi-Fi Channel %u!\n", detectedCh);
            return true;
        }
    }
    WiFi.scanDelete();
    applyRadioChannel(s_wifiChannel);
    Serial.printf("[ESP-NOW T06] Node 1 AP not found during scan; using default Channel %u.\n", s_wifiChannel);
    return false;
}

bool setEspNowTarget(const uint8_t newMac[6], uint8_t channel) {
    if (channel >= 1 && channel <= 13 && channel != s_wifiChannel) {
        applyRadioChannel(channel);
    }

    esp_now_del_peer(s_receiverMac);
    memcpy(s_receiverMac, newMac, 6);
    return registerReceiverPeer(s_receiverMac);
}

bool initEspNowSender() {
    // 1. Enable Wi-Fi in Station Mode (WIFI_STA)
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();

    // 2. Auto-detect Node 1's active Wi-Fi channel if Node 1 is powered on nearby
    syncChannelWithNode1AP();

    // 3. Initialize ESP-NOW protocol stack
    if (esp_now_init() != ESP_OK) {
        Serial.println("[ESP-NOW T06] ERROR: esp_now_init() failed!");
        return false;
    }
    s_espNowInitialized = true;

    // 4. Attach transmission completion callback for latency & ACK tracking
    esp_now_register_send_cb(onEspNowDataSent);

    // 5. Register Node 1 receiver MAC as an ESP-NOW peer
    if (!registerReceiverPeer(s_receiverMac)) {
        return false;
    }

    char macStr[18];
    getReceiverMacString(macStr, sizeof(macStr));
    Serial.printf("[ESP-NOW T06] Sender ready! Node 2 MAC: %s -> Target Node 1: %s (Ch %u)\n",
                  WiFi.macAddress().c_str(), macStr, s_wifiChannel);
    return true;
}

bool sendEspNowPacket(const SensorPacket &packet) {
    g_espnowSentCount = g_espnowSentCount + 1;
    s_sendStartUs = micros(); // Record start timestamp in microseconds

    // Transmit 21-byte packed struct directly to Node 1 MAC address
    esp_err_t result = esp_now_send(s_receiverMac, (const uint8_t *)&packet, sizeof(SensorPacket));
    return (result == ESP_OK);
}
