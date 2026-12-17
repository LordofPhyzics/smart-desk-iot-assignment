#include "ble_server.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <esp_idf_version.h>
#if ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(5, 0, 0)
#include <BLE2902.h>
#endif

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

volatile bool     g_bleClientConnected = false;
volatile uint32_t g_bleNotifyCount     = 0;

static BLEServer         *s_pServer         = nullptr;
static BLECharacteristic *s_pTelemetryChar  = nullptr;

// Connection state callback: automatically restarts BLE advertising when a client disconnects
class Node2BleServerCallbacks : public BLEServerCallbacks {
    void onConnect(BLEServer *pServer) override {
        g_bleClientConnected = true;
        Serial.println("[BLE T03] Client connected (Smartphone / PC Gateway)!");
    }

    void onDisconnect(BLEServer *pServer) override {
        g_bleClientConnected = false;
        Serial.println("[BLE T03] Client disconnected. Restarting BLE advertising...");
        pServer->startAdvertising(); // Resume advertising so devices can reconnect
    }
};

bool initBleSensorServer() {
    // 1. Initialize BLE controller with advertised device name
    BLEDevice::init(BLE_DEVICE_NAME);

    // 2. Create GATT Server and attach connection callbacks
    s_pServer = BLEDevice::createServer();
    s_pServer->setCallbacks(new Node2BleServerCallbacks());

    // 3. Create Environmental Sensing Service using configured UUID
    BLEService *pService = s_pServer->createService(BLE_SERVICE_UUID);

    // 4. Create Telemetry Characteristic supporting READ and NOTIFY
    s_pTelemetryChar = pService->createCharacteristic(
        BLE_CHAR_TELEMETRY_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );

#if ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(5, 0, 0)
    // Attach Client Characteristic Configuration Descriptor (CCCD 0x2902) on legacy Core 2.x
    // (In Arduino ESP32 Core 3.x / NimBLE, CCCD 0x2902 is added automatically for PROPERTY_NOTIFY)
    s_pTelemetryChar->addDescriptor(new BLE2902());
#endif

    // Set initial default JSON payload
    s_pTelemetryChar->setValue("{\"temp\":28.0,\"humi\":60.0,\"lux\":300,\"pres\":0,\"seq\":0}");

    // 5. Start the GATT service
    pService->start();

    // 6. Configure and start BLE GAP advertising so phones/PC can discover Node 2
    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(BLE_SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06); // Helps with iPhone/Android BLE connection intervals
    pAdvertising->setMinPreferred(0x12);
    BLEDevice::startAdvertising();

    Serial.printf("[BLE T03] GATT Server advertising as '%s' (Service: %s)\n",
                  BLE_DEVICE_NAME, BLE_SERVICE_UUID);
    return true;
}

void updateBleSensorTelemetry(const SensorPacket &packet) {
    if (s_pTelemetryChar == nullptr) return;

    // Format sensor data as compact UTF-8 JSON string (readable in nRF Connect & Python bleak)
    char jsonPayload[96];
    snprintf(
        jsonPayload,
        sizeof(jsonPayload),
        "{\"temp\":%.1f,\"humi\":%.1f,\"lux\":%.0f,\"pres\":%d,\"seq\":%lu}",
        packet.temperature,
        packet.humidity,
        packet.light_lux,
        packet.presence ? 1 : 0,
        (unsigned long)packet.seq
    );

    // Update GATT characteristic buffer (allows clients to READ anytime)
    s_pTelemetryChar->setValue((uint8_t *)jsonPayload, strlen(jsonPayload));

    // Push real-time NOTIFICATION if a client is currently connected
    if (g_bleClientConnected) {
        s_pTelemetryChar->notify();
        g_bleNotifyCount = g_bleNotifyCount + 1;
    }
}

