#include <Arduino.h>
#include <WiFi.h>

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#include "espnow_packet.h"
#include "sensors.h"
#include "espnow_sender.h"
#include "ble_server.h"

static SensorPacket  g_packet           = {28.5f, 60.0f, 300.0f, false, 0, 0};
static uint32_t      g_seq              = 0;
static volatile bool s_benchmarkRunning = false;

// Print comprehensive Node 2 diagnostic status & Chapter 4 metrics summary
static void printNode2Status() {
    char targetMac[18];
    getReceiverMacString(targetMac, sizeof(targetMac));

    uint32_t sent = g_espnowSentCount;
    uint32_t ok   = g_espnowSuccessCount;
    uint32_t fail = g_espnowFailCount;
    float lossPct = (sent > 0) ? ((float)fail * 100.0f / (float)sent) : 0.0f;

    Serial.println("================ NODE 2 SYSTEM STATUS ================");
    Serial.printf(" Firmware Version : v%s\n", NODE2_FW_VERSION);
    Serial.printf(" Node 2 STA MAC   : %s\n", WiFi.macAddress().c_str());
    Serial.printf(" Target Node1 MAC : %s (Wi-Fi Channel: %u)\n", targetMac, getEspNowChannel());
    Serial.printf(" BLE GATT Server  : %s (Client: %s, Notifies: %lu)\n",
                  BLE_DEVICE_NAME,
                  g_bleClientConnected ? "CONNECTED" : "ADVERTISING",
                  (unsigned long)g_bleNotifyCount);
    Serial.printf(" DHT20 Sensor     : %s\n", g_hasDHT20  ? "CONNECTED (I2C 0x38)" : "NOT DETECTED (Fallback)");
    Serial.printf(" Light Sensor     : %s\n", g_hasBH1750 ? "BH1750 (I2C 0x23)"    : "MS-CDS05 (Analog A0)");
    Serial.printf(" Latest Readings  : Temp=%.1f C | Humi=%.1f %% | Lux=%.0f | Presence=%d\n",
                  g_packet.temperature, g_packet.humidity, g_packet.light_lux, g_packet.presence ? 1 : 0);
    Serial.printf(" ESP-NOW Metrics  : Sent=%lu | ACK=%lu | Lost=%lu (Loss=%.2f%%) | Last Latency=%.2f ms\n",
                  (unsigned long)sent, (unsigned long)ok, (unsigned long)fail, lossPct, g_lastLatencyMs);
    Serial.println(" CLI Commands     : status | scan | sync | test100 | mac XX:XX:XX:XX:XX:XX [ch] | help");
    Serial.println("======================================================");
}

// Automated 100-packet benchmark for Chapter 4 (Latency & Packet Loss Rate evaluation)
static void runChapter4Benchmark100() {
    s_benchmarkRunning = true;
    char targetMac[18];
    getReceiverMacString(targetMac, sizeof(targetMac));

    Serial.println("\n================ CHAPTER 4 BENCHMARK (100 PACKETS) ================");
    Serial.printf(" Target Receiver MAC : %s (Channel %u)\n", targetMac, getEspNowChannel());
    Serial.println(" Sending 100 numbered packets (seq 1..100) via ESP-NOW (T06) & BLE (T03)...");

    uint32_t startAck  = g_espnowSuccessCount;
    uint32_t startFail = g_espnowFailCount;
    float sumLatency   = 0.0f;
    float minLatency   = 9999.0f;
    float maxLatency   = 0.0f;

    readAllSensors(g_packet);

    for (uint32_t i = 1; i <= 100; i++) {
        g_seq = i;
        g_packet.seq = i;
        g_packet.timestamp_ms = millis();

        sendEspNowPacket(g_packet);
        updateBleSensorTelemetry(g_packet);

        // Wait briefly for hardware ACK callback to update g_lastLatencyMs
        vTaskDelay(pdMS_TO_TICKS(35));

        float lat = g_lastLatencyMs;
        sumLatency += lat;
        if (lat < minLatency) minLatency = lat;
        if (lat > maxLatency) maxLatency = lat;

        if (i % 20 == 0) {
            Serial.printf("  -> Progress: %lu/100 packets sent (Last Latency: %.2f ms)\n",
                          (unsigned long)i, lat);
        }
    }

    uint32_t totalAck  = g_espnowSuccessCount - startAck;
    uint32_t totalFail = g_espnowFailCount - startFail;
    float lossRatePct  = (float)totalFail; // Out of 100 packets
    float avgLatency   = sumLatency / 100.0f;

    Serial.println("---------------- CHAPTER 4 TEST RESULTS ----------------");
    Serial.printf(" Packets Transmitted : 100\n");
    Serial.printf(" Packets Delivered   : %lu\n", (unsigned long)totalAck);
    Serial.printf(" Packets Lost        : %lu\n", (unsigned long)totalFail);
    Serial.printf(" Packet Loss Rate    : %.2f %%  (Target: < 2.00 %%)\n", lossRatePct);
    Serial.printf(" Average Latency     : %.2f ms (Target: < 50.00 ms)\n", avgLatency);
    Serial.printf(" Min / Max Latency   : %.2f ms / %.2f ms\n", minLatency, maxLatency);
    Serial.println("===================================================================\n");
    s_benchmarkRunning = false;
}

// Parse "mac XX:XX:XX:XX:XX:XX [channel]" command from Serial CLI
static void handleMacCommand(const String &args) {
    unsigned int m[6];
    int ch = getEspNowChannel();
    int parsed = sscanf(args.c_str(), "%x:%x:%x:%x:%x:%x %d",
                        &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &ch);
    if (parsed >= 6) {
        uint8_t newMac[6];
        for (int i = 0; i < 6; i++) newMac[i] = (uint8_t)m[i];
        if (setEspNowTarget(newMac, (uint8_t)ch)) {
            char macStr[18];
            getReceiverMacString(macStr, sizeof(macStr));
            Serial.printf("[CLI] Updated target Node 1 MAC -> %s (Channel %d)\n", macStr, ch);
        }
    } else {
        Serial.println("[CLI] Invalid MAC format. Example: mac 34:85:18:AB:CD:EF 1");
    }
}

static void handleSerialCommand(String line) {
    // Strip non-printable control characters (backspaces, CR, escapes)
    String clean = "";
    for (size_t i = 0; i < line.length(); i++) {
        char c = line[i];
        if (c >= 32 && c <= 126) {
            clean += c;
        }
    }
    clean.trim();
    if (clean.length() == 0) return;

    String lower = clean;
    lower.toLowerCase();

    if (lower == "help") {
        Serial.println("[CLI Help] Commands: status | scan | sync | test100 | mac XX:XX:XX:XX:XX:XX [ch]");
    } else if (lower == "status") {
        printNode2Status();
    } else if (lower == "scan") {
        scanNode2I2CBus();
    } else if (lower == "sync") {
        syncChannelWithNode1AP();
    } else if (lower == "test100") {
        runChapter4Benchmark100();
    } else if (lower.startsWith("mac ")) {
        handleMacCommand(clean.substring(4));
    } else {
        Serial.printf("[CLI] Unknown command '%s'. Type 'help' for command list.\n", clean.c_str());
    }
}

// FreeRTOS Task 1: Periodic 5-second Sensor Sampling, ESP-NOW Send (T06) & BLE Notify (T03)
static void taskTelemetrySender(void *pvParameters) {
    uint32_t lastSendMs = 0;

    for (;;) {
        if (!s_benchmarkRunning && (millis() - lastSendMs >= TELEMETRY_INTERVAL_MS)) {
            lastSendMs = millis();

            // 1. Read all environment & presence sensors
            g_seq++;
            g_packet.seq = g_seq;
            readAllSensors(g_packet);

            // 2. Transmit 21-byte packet to Node 1 via ESP-NOW (T06)
            sendEspNowPacket(g_packet);

            // 3. Update & notify BLE GATT Characteristic (T03)
            updateBleSensorTelemetry(g_packet);

            // 4. Blink Status LED briefly to confirm wireless transmission
            digitalWrite(PIN_STATUS_LED, HIGH);
            vTaskDelay(pdMS_TO_TICKS(50));
            digitalWrite(PIN_STATUS_LED, LOW);

            // 5. Log telemetry and wireless metrics to Serial Monitor
            Serial.printf("[Node 2 #%lu] Temp=%.1fC Humi=%.1f%% Lux=%.0f Pres=%s | ESP-NOW Lat=%.2fms (ACK:%lu/Lost:%lu) | BLE:%s\n",
                          (unsigned long)g_packet.seq,
                          g_packet.temperature,
                          g_packet.humidity,
                          g_packet.light_lux,
                          g_packet.presence ? "YES" : "NO",
                          g_lastLatencyMs,
                          (unsigned long)g_espnowSuccessCount,
                          (unsigned long)g_espnowFailCount,
                          g_bleClientConnected ? "CONN" : "ADV");
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

// FreeRTOS Task 2: Interactive Serial Command Line Interface (CLI) for testing
static void taskSerialCli(void *pvParameters) {
    for (;;) {
        while (Serial.available() > 0) {
            String line = Serial.readStringUntil('\n');
            handleSerialCommand(line);
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void setup() {
    Serial.begin(115200);
    delay(1200);

    Serial.println("\n======================================================");
    Serial.println(" Smart Desk Project - Node 2 (YoloUNO ESP32-S3)");
    Serial.printf(" Firmware Version : v%s\n", NODE2_FW_VERSION);
    Serial.println(" Role             : Wireless Env & Presence Node (T03 + T06)");
    Serial.println("======================================================");

    // 1. Initialize hardware sensors (DHT20, BH1750/MS-CDS05, PIR, Status LED)
    initSensors();

    // 2. Initialize ESP-NOW Wireless Sender (Technology Code: T06 - 1.5 pts)
    initEspNowSender();

    // 3. Initialize BLE GATT Sensor Server (Technology Code: T03 - 1.5 pts)
    initBleSensorServer();

    // 4. Launch FreeRTOS Tasks pinned to Application Core 1
    xTaskCreatePinnedToCore(taskTelemetrySender, "TelemetryTask", 8192, NULL, 2, NULL, 1);
    xTaskCreatePinnedToCore(taskSerialCli,       "SerialCliTask", 4096, NULL, 1, NULL, 1);

    printNode2Status();
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
