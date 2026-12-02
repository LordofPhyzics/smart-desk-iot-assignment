#include "ota_updater.h"
#include "clock_pomodoro.h"

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#ifndef FIRMWARE_TITLE
#define FIRMWARE_TITLE "SmartDeskClock"
#endif

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoJson.h>

String g_lastOtaStatus = "Idle (" FIRMWARE_TITLE " v" FIRMWARE_VERSION ")";

static bool isCoreIotTokenConfigured() {
    String token = String(COREIOT_ACCESS_TOKEN);
    token.trim();
    return token.length() > 0 && token != "***_YOUR_NODE1_ACCESS_TOKEN_***";
}

// Percent-encode query params so firmware titles with spaces still match CoreIOT API
static String urlEncode(const String &src) {
    String out;
    out.reserve(src.length() * 3);
    static const char hex[] = "0123456789ABCDEF";
    for (size_t i = 0; i < src.length(); i++) {
        unsigned char c = (unsigned char)src[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            out += (char)c;
        } else {
            out += '%';
            out += hex[(c >> 4) & 0x0F];
            out += hex[c & 0x0F];
        }
    }
    return out;
}

String getDefaultCoreIotOtaUrl() {
    return String("http://") + COREIOT_SERVER + "/api/v1/" + COREIOT_ACCESS_TOKEN + "/firmware";
}

bool reportCoreIotFwState(const char *state, const char *errorMsg) {
    if (WiFi.status() != WL_CONNECTED || !isCoreIotTokenConfigured()) {
        return false;
    }

    String telemetryUrl = String("http://") + COREIOT_SERVER + "/api/v1/" + COREIOT_ACCESS_TOKEN + "/telemetry";
    WiFiClient client;
    HTTPClient http;
    http.setTimeout(5000);

    if (!http.begin(client, telemetryUrl)) {
        return false;
    }
    http.addHeader("Content-Type", "application/json");

    JsonDocument doc;
    doc["current_fw_title"]   = FIRMWARE_TITLE;
    doc["current_fw_version"] = FIRMWARE_VERSION;
    doc["fw_state"]           = state;
    if (errorMsg != nullptr && errorMsg[0] != '\0') {
        doc["fw_error"] = errorMsg;
    }

    String payload;
    serializeJson(doc, payload);
    int httpCode = http.POST(payload);
    http.end();

    Serial.printf("[OTA T14] CoreIOT state '%s' (v%s) -> HTTP %d\n", state, FIRMWARE_VERSION, httpCode);
    return httpCode >= 200 && httpCode < 300;
}

static bool flashFromUrl(const String &targetUrl, bool reportToCoreIot) {
    uint32_t startMs = millis();

    Serial.println("======================================================");
    Serial.println("[OTA T14] Starting Over-The-Air Firmware Update...");
    Serial.printf("[OTA T14] Current Version : %s v%s\n", FIRMWARE_TITLE, FIRMWARE_VERSION);
    Serial.printf("[OTA T14] Target URL      : %s\n", targetUrl.c_str());
    Serial.println("======================================================");

    g_lastOtaStatus = "Downloading from " + targetUrl + " ...";
    setDeskLamp(true, 180, 0, 255); // Purple indicates OTA flashing in progress
    triggerBuzzerBeep(100);

    httpUpdate.rebootOnUpdate(false);
    httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    t_httpUpdate_return ret;
    if (targetUrl.startsWith("https://")) {
        WiFiClientSecure secClient;
        secClient.setInsecure(); // Skip CA bundle verification for custom HTTPS hosts
        ret = httpUpdate.update(secClient, targetUrl);
    } else {
        WiFiClient plainClient;
        ret = httpUpdate.update(plainClient, targetUrl);
    }

    switch (ret) {
        case HTTP_UPDATE_FAILED: {
            String errStr = httpUpdate.getLastErrorString();
            g_lastOtaStatus = "Failed (" + errStr + ")";
            Serial.printf("[OTA T14] Update Failed! Error (%d): %s\n",
                          httpUpdate.getLastError(), errStr.c_str());
            if (reportToCoreIot) {
                reportCoreIotFwState("FAILED", errStr.c_str());
            }
            setDeskLamp(false);
            return false;
        }

        case HTTP_UPDATE_NO_UPDATES:
            g_lastOtaStatus = "No update available (Already latest)";
            Serial.println("[OTA T14] Server reported no new firmware update.");
            setDeskLamp(false);
            return false;

        case HTTP_UPDATE_OK: {
            uint32_t elapsedSec = (millis() - startMs) / 1000;
            if (reportToCoreIot) {
                reportCoreIotFwState("UPDATING");
            }
            g_lastOtaStatus = "Update Success! Rebooting...";
            Serial.printf("[OTA T14] Firmware Update SUCCESS in %lu seconds! Rebooting ESP32-S3...\n",
                          (unsigned long)elapsedSec);
            triggerBuzzerBeep(400);
            delay(400);
            stopBuzzer();
            delay(400);
            ESP.restart();
            return true;
        }
    }
    return false;
}

bool checkAndPerformCoreIotOTA() {
    if (WiFi.status() != WL_CONNECTED) {
        g_lastOtaStatus = "Error: Wi-Fi STA not connected!";
        Serial.println("[OTA T14] Aborted: Connect Wi-Fi (STA) first.");
        return false;
    }
    if (!isCoreIotTokenConfigured()) {
        g_lastOtaStatus = "Error: COREIOT_ACCESS_TOKEN not configured!";
        Serial.println("[OTA T14] Aborted: Set COREIOT_ACCESS_TOKEN in include/config.h.");
        return false;
    }

    // CoreIOT/ThingsBoard exposes assigned OTA metadata via shared attributes
    String attrUrl = String("http://") + COREIOT_SERVER + "/api/v1/" + COREIOT_ACCESS_TOKEN +
                     "/attributes?sharedKeys=fw_title,fw_version";
    WiFiClient client;
    HTTPClient http;
    http.setTimeout(8000);

    Serial.println("[OTA T14] Checking CoreIOT assigned firmware attributes...");
    if (!http.begin(client, attrUrl)) {
        g_lastOtaStatus = "Error: HTTP connection failed";
        return false;
    }

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        Serial.printf("[OTA T14] Attribute check failed (HTTP %d). Verify COREIOT_ACCESS_TOKEN.\n", httpCode);
        g_lastOtaStatus = "Attribute check failed (HTTP " + String(httpCode) + ")";
        http.end();
        return false;
    }

    String payload = http.getString();
    http.end();

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload);
    if (err) {
        Serial.printf("[OTA T14] JSON parse failed: %s\n", err.c_str());
        g_lastOtaStatus = "Error parsing CoreIOT response";
        return false;
    }

    String targetTitle   = String((const char *)(doc["shared"]["fw_title"] | ""));
    String targetVersion = String((const char *)(doc["shared"]["fw_version"] | ""));

    if (targetTitle.length() == 0 || targetVersion.length() == 0) {
        Serial.println("[OTA T14] No firmware package assigned on CoreIOT device.");
        g_lastOtaStatus = "No OTA package assigned on CoreIOT";
        return false;
    }

    Serial.printf("[OTA T14] CoreIOT Target: %s v%s (Local: %s v%s)\n",
                  targetTitle.c_str(), targetVersion.c_str(), FIRMWARE_TITLE, FIRMWARE_VERSION);

    if (targetTitle == FIRMWARE_TITLE && targetVersion == FIRMWARE_VERSION) {
        Serial.println("[OTA T14] Firmware is already up to date.");
        g_lastOtaStatus = "Already up to date (v" FIRMWARE_VERSION ")";
        reportCoreIotFwState("UPDATED");
        return false;
    }

    String downloadUrl = getDefaultCoreIotOtaUrl() +
                         "?title=" + urlEncode(targetTitle) +
                         "&version=" + urlEncode(targetVersion);
    reportCoreIotFwState("DOWNLOADING");
    return flashFromUrl(downloadUrl, true);
}

bool performOTAUpdate(const String &binUrl) {
    if (WiFi.status() != WL_CONNECTED) {
        g_lastOtaStatus = "Error: Wi-Fi STA not connected!";
        Serial.println("[OTA T14] Aborted: Node 1 must be connected to Wi-Fi (STA) before downloading firmware.");
        return false;
    }

    String trimmed = binUrl;
    trimmed.trim();

    // Bare /firmware endpoint without ?title= routes through CoreIOT's attribute-based OTA check
    if (trimmed.length() == 0 || trimmed == getDefaultCoreIotOtaUrl()) {
        return checkAndPerformCoreIotOTA();
    }
    return flashFromUrl(trimmed, false);
}
