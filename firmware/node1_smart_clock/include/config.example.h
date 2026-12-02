#pragma once

// ============================================================================
// Node 1: Smart Desk Clock Main Station - Configuration Template
// INSTRUCTIONS: Copy this file to "config.h" and fill in your real credentials.
// DO NOT commit "config.h" to GitHub (it is ignored by .gitignore).
// ============================================================================

// --- Firmware Version (Used for T14 OTA Verification) ---
#define FIRMWARE_TITLE          "SmartDeskClock"
#define FIRMWARE_VERSION        "1.0.0"

// --- Default Wi-Fi Station (STA) Credentials ---
#define WIFI_SSID               "YOUR_WIFI_SSID"
#define WIFI_PASSWORD           "YOUR_WIFI_PASSWORD"

// --- On-Device Web Server Access Point (AP) Fallback (T07) ---
#define AP_SSID                 "SmartDesk_Clock_AP"
#define AP_PASSWORD             "12345678"

// --- CoreIOT Server & OTA Settings (T11, T14) ---
#define COREIOT_SERVER          "app.coreiot.io"
#define COREIOT_MQTT_PORT       1883
#define COREIOT_ACCESS_TOKEN    "***_YOUR_NODE1_ACCESS_TOKEN_***"

// --- NTP Time Synchronization (GMT+7 Vietnam) ---
#define NTP_SERVER              "pool.ntp.org"
#define GMT_OFFSET_SEC          25200
#define DAYLIGHT_OFFSET_SEC     0

// --- YoloUNO (ESP32-S3) Hardware GPIO Pinout (Matches 03_Smart_Desk_BOM.md) ---
#define I2C_SDA_PIN             11      // I2C SDA for 16x2 LCD
#define I2C_SCL_PIN             12      // I2C SCL for 16x2 LCD
#define LCD_I2C_ADDR            0x27    // 16x2 LCD I2C Address (0x27 or 0x3F)

#define BUZZER_PIN              10      // Active Buzzer on D7 (GPIO10)
#define BUZZER_ACTIVE_LOW       1       // 1 = Active-LOW module (LOW=ON, HIGH=OFF), 0 = Active-HIGH
#define NEOPIXEL_PIN            45      // Onboard RGB LED (Smart Desk Lamp)
#define NEOPIXEL_COUNT          1       // Number of onboard RGB LEDs
#define STATUS_LED_PIN          48      // Onboard Single Status LED
#define BOOT_BTN_PIN            0       // Onboard BOOT Button (Pomodoro / AP Mode)
