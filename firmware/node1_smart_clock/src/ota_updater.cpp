#include "ota_updater.h"
#include "clock_pomodoro.h"

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#include <WiFi.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>

String g_lastOtaStatus = "Idle (FW v" FIRMWARE_VERSION ")";

String getDefaultCoreIotOtaUrl() {
    return String("http://") + COREIOT_SERVER + "/api/v1/" + COREIOT_ACCESS_TOKEN + "/firmware";
}

bool performOTAUpdate(const String &binUrl) {
    if (WiFi.status() != WL_CONNECTED) {
        g_lastOtaStatus = "Error: Wi-Fi STA not connected!";
        Serial.println("[OTA T14] Aborted: Node 1 must be connected to Wi-Fi (STA) before downloading firmware.");
        return false;
    }

    String targetUrl = binUrl.length() > 0 ? binUrl : getDefaultCoreIotOtaUrl();
    uint32_t startMs = millis();

    Serial.println("======================================================");
    Serial.println("[OTA T14] Starting Over-The-Air Firmware Update...");
    Serial.printf("[OTA T14] Current Version : v%s\n", FIRMWARE_VERSION);
    Serial.printf("[OTA T14] Target URL      : %s\n", targetUrl.c_str());
    Serial.println("======================================================");

    g_lastOtaStatus = "Downloading from " + targetUrl + " ...";
    setDeskLamp(true, 180, 0, 255); // Purple NeoPixel indicates OTA in progress
    triggerBuzzerBeep(100);

    WiFiClient client;
    httpUpdate.rebootOnUpdate(false);

    t_httpUpdate_return ret = httpUpdate.update(client, targetUrl);

    switch (ret) {
        case HTTP_UPDATE_FAILED:
            g_lastOtaStatus = String("Failed (") + httpUpdate.getLastErrorString() + ")";
            Serial.printf("[OTA T14] Update Failed! Error (%d): %s\n",
                          httpUpdate.getLastError(),
                          httpUpdate.getLastErrorString().c_str());
            setDeskLamp(false);
            return false;

        case HTTP_UPDATE_NO_UPDATES:
            g_lastOtaStatus = "No update available (Already latest)";
            Serial.println("[OTA T14] Server reported no new firmware update.");
            setDeskLamp(false);
            return false;

        case HTTP_UPDATE_OK: {
            uint32_t elapsedSec = (millis() - startMs) / 1000;
            g_lastOtaStatus = "Update Success! Rebooting...";
            Serial.printf("[OTA T14] Firmware Update SUCCESS in %lu seconds! Rebooting ESP32-S3...\n",
                          (unsigned long)elapsedSec);
            triggerBuzzerBeep(400);
            delay(1000);
            ESP.restart();
            return true;
        }
    }
    return false;
}
