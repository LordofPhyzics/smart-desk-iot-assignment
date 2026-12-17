#include "clock_pomodoro.h"
#include "espnow_receiver.h"
#include "DHT20.h"

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#ifndef BUZZER_ACTIVE_LOW
#define BUZZER_ACTIVE_LOW 1
#endif

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Adafruit_NeoPixel.h>
#include <time.h>

static LiquidCrystal_I2C lcd(LCD_I2C_ADDR, 16, 2);
static Adafruit_NeoPixel deskLamp(NEOPIXEL_COUNT, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);
static DHT20 localDht20(&Wire);

bool g_hasLocalDHT20 = false;
bool g_hasLocalLCD   = false;

void scanI2CBus() {
    Serial.println("------------------------------------------------------");
    Serial.printf("[I2C Scanner] Scanning SDA=GPIO%d, SCL=GPIO%d (Red I2C1-I2C4 ports)...\n", I2C_SDA_PIN, I2C_SCL_PIN);
    int foundCount = 0;
    g_hasLocalDHT20 = false;
    g_hasLocalLCD   = false;

    for (uint8_t addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        uint8_t err = Wire.endTransmission();
        if (err == 0) {
            foundCount++;
            Serial.printf("  -> Found I2C device at 0x%02X", addr);
            if (addr == 0x38) {
                Serial.print(" [DHT20 Temp/Humi Sensor]");
                g_hasLocalDHT20 = true;
            } else if (addr == 0x27 || addr == 0x3F || addr == 0x21) {
                Serial.print(" [I2C 16x2 LCD Display]");
                g_hasLocalLCD = true;
            } else if (addr == 0x23 || addr == 0x5C) {
                Serial.print(" [BH1750 Light Sensor]");
            }
            Serial.println();
        }
    }

    if (foundCount == 0) {
        Serial.println("  -> No I2C devices detected yet. Plug DHT20 into red I2C1-I2C4 port!");
    } else {
        Serial.printf("[I2C Scanner] Total I2C devices found: %d\n", foundCount);
    }
    Serial.println("------------------------------------------------------");
}

void setDeskLamp(bool on, uint8_t r, uint8_t g, uint8_t b) {
    g_clockState.lamp_state = on;
    g_clockState.lamp_r = r;
    g_clockState.lamp_g = g;
    g_clockState.lamp_b = b;

    if (on) {
        deskLamp.setPixelColor(0, deskLamp.Color(r, g, b));
    } else {
        deskLamp.setPixelColor(0, 0);
    }
    deskLamp.show();
}

static volatile bool     s_buzzerActive  = false;
static volatile uint32_t s_buzzerOffAtMs = 0;

static void setBuzzerRaw(bool on) {
#if BUZZER_ACTIVE_LOW
    digitalWrite(BUZZER_PIN, on ? LOW : HIGH);
#else
    digitalWrite(BUZZER_PIN, on ? HIGH : LOW);
#endif
}

void stopBuzzer() {
    s_buzzerActive  = false;
    s_buzzerOffAtMs = 0;
    setBuzzerRaw(false);
}

void triggerBuzzerBeep(uint16_t duration_ms) {
    if (g_clockState.buzzer_muted || duration_ms == 0) return;
    setBuzzerRaw(true);
    s_buzzerOffAtMs = millis() + duration_ms;
    s_buzzerActive  = true;
}

void togglePomodoroSession() {
    if (g_clockState.pomo_state == POMO_IDLE) {
        g_clockState.pomo_state = POMO_FOCUS_RUNNING;
        g_clockState.pomo_remaining_sec = 25 * 60;
        setDeskLamp(true, 255, 220, 180); // Warm white study lamp
        triggerBuzzerBeep(120);
        Serial.println("[Pomodoro] Started 25:00 Focus Session & Desk Lamp ON (Warm White)");
    } else {
        g_clockState.pomo_state = POMO_IDLE;
        g_clockState.pomo_remaining_sec = 25 * 60;
        setDeskLamp(false);
        triggerBuzzerBeep(80);
        Serial.println("[Pomodoro] Reset to IDLE & Desk Lamp OFF");
    }
}

void resetPomodoroSession() {
    g_clockState.pomo_state = POMO_FOCUS_RUNNING;
    g_clockState.pomo_remaining_sec = 25 * 60;
    setDeskLamp(true, 255, 220, 180);
    triggerBuzzerBeep(120);
    Serial.println("[Pomodoro] Reset to 25:00 Focus Session & Desk Lamp ON (Warm White)");
}

void getFormattedTime(char *outBuf, size_t len) {
    uint32_t totalSec = millis() / 1000 + (8 * 3600 + 30 * 60); // Starts at 08:30:00 if offline
    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 5)) {
        totalSec = timeinfo.tm_hour * 3600 + timeinfo.tm_min * 60 + timeinfo.tm_sec;
    }
    uint8_t hh = (totalSec / 3600) % 24;
    uint8_t mm = (totalSec / 60) % 60;
    uint8_t ss = totalSec % 60;
    snprintf(outBuf, len, "%02u:%02u:%02u", hh, mm, ss);
}

void initClockAndPeripherals() {
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    scanI2CBus();

    if (g_hasLocalDHT20) {
        localDht20.begin();
        Serial.println("[DHT20] Local DHT20 sensor initialized on I2C bus (0x38).");
    }

    if (g_hasLocalLCD) {
        lcd.init();
        lcd.backlight();
    }

    deskLamp.begin();
    deskLamp.setBrightness(120);
    // Brief RGB self-test flash on boot so user immediately sees YoloUNO NeoPixel working
    deskLamp.setPixelColor(0, deskLamp.Color(0, 180, 255));
    deskLamp.show();

    if (g_hasLocalLCD) {
        lcd.setCursor(0, 0);
        lcd.print("Smart Desk Clock");
        lcd.setCursor(0, 1);
        lcd.print("FW v" FIRMWARE_VERSION " Ready");
    }
    triggerBuzzerBeep(150);
    delay(150);
    stopBuzzer();
    delay(650);

    deskLamp.clear();
    deskLamp.show();
    if (g_hasLocalLCD) {
        lcd.clear();
    }
}

static void taskClockPomodoro(void *pvParameters) {
    uint32_t lastTickMs = millis();
    uint32_t lastDhtReadMs = 0;
    bool lastBtnState = HIGH;

    for (;;) {
        if (s_buzzerActive && (int32_t)(millis() - s_buzzerOffAtMs) >= 0) {
            stopBuzzer();
        }

        // 1. Poll BOOT / Pomodoro Button (Short press toggles Pomodoro + Desk Lamp)
        bool btnState = digitalRead(BOOT_BTN_PIN);
        if (lastBtnState == HIGH && btnState == LOW) {
            togglePomodoroSession();
        }
        lastBtnState = btnState;

        // 2. Read local DHT20 sensor every 2.5 seconds if connected on Node 1 I2C port
        //    (Acts as real hardware sensor input when testing with 1 board + DHT20)
        if (millis() - lastDhtReadMs >= 2500) {
            lastDhtReadMs = millis();
            if (!g_hasLocalDHT20) {
                // Re-probe 0x38 in case user hot-plugs DHT20 into red I2C1 port while running
                Wire.beginTransmission(0x38);
                if (Wire.endTransmission() == 0) {
                    g_hasLocalDHT20 = true;
                    localDht20.begin();
                    Serial.println("[DHT20] Hot-plugged DHT20 detected at 0x38!");
                }
            }

            if (g_hasLocalDHT20 && g_receivedPacketCount == 0) {
                int status = localDht20.read();
                if (status == DHT20_OK) {
                    float t = localDht20.getTemperature();
                    float h = localDht20.getHumidity();
                    if (!isnan(t) && !isnan(h)) {
                        g_latestSensorData.temperature = t;
                        g_latestSensorData.humidity    = h;
                        g_latestSensorData.seq = g_latestSensorData.seq + 1;
                        g_latestSensorData.timestamp_ms = millis();
                    }
                }
            }
        }

        // 3. Update 1-second Clock, Alarm check, Sitting duration & Pomodoro Countdown
        if (millis() - lastTickMs >= 1000) {
            lastTickMs += 1000;

            if (g_latestSensorData.presence) {
                g_clockState.sit_seconds++;
                g_clockState.sit_minutes = g_clockState.sit_seconds / 60;
            } else {
                g_clockState.sit_seconds = 0;
                g_clockState.sit_minutes = 0;
            }

            if (g_clockState.pomo_state != POMO_IDLE && g_clockState.pomo_remaining_sec > 0) {
                g_clockState.pomo_remaining_sec--;
                if (g_clockState.pomo_remaining_sec == 0) {
                    triggerBuzzerBeep(600);
                    if (g_clockState.pomo_state == POMO_FOCUS_RUNNING) {
                        g_clockState.pomo_state = POMO_BREAK_RUNNING;
                        g_clockState.pomo_remaining_sec = 5 * 60;
                        setDeskLamp(true, 0, 255, 100); // Green light for Break
                        Serial.println("[Pomodoro] Focus Done! Starting 05:00 Break.");
                    } else {
                        g_clockState.pomo_state = POMO_IDLE;
                        g_clockState.pomo_remaining_sec = 25 * 60;
                        setDeskLamp(false);
                        Serial.println("[Pomodoro] Break Done! Back to IDLE.");
                    }
                }
            }

            // Compute display clock (uses system NTP time if synced, or simulated clock from boot)
            uint32_t totalSec = millis() / 1000 + (8 * 3600 + 30 * 60); // Starts at 08:30:00 if offline
            struct tm timeinfo;
            if (getLocalTime(&timeinfo, 5)) {
                totalSec = timeinfo.tm_hour * 3600 + timeinfo.tm_min * 60 + timeinfo.tm_sec;
            }
            uint8_t hh = (totalSec / 3600) % 24;
            uint8_t mm = (totalSec / 60) % 60;
            uint8_t ss = totalSec % 60;

            // Check Alarm trigger at second 00
            if (g_clockState.alarm_enabled && hh == g_clockState.alarm_hour && mm == g_clockState.alarm_minute && ss == 0) {
                g_clockState.alarm_ringing = true;
                triggerBuzzerBeep(800);
                setDeskLamp(true, 255, 40, 40); // Red alert flash
                Serial.printf("[Alarm] ALARM RINGING at %02u:%02u!\n", hh, mm);
            }

            uint8_t pomo_m = g_clockState.pomo_remaining_sec / 60;
            uint8_t pomo_s = g_clockState.pomo_remaining_sec % 60;

            if (g_hasLocalLCD) {
                // Row 0: "08:30:15 P25:00"
                char line0[17];
                snprintf(line0, sizeof(line0), "%02u:%02u:%02u P%02u:%02u", hh, mm, ss, pomo_m, pomo_s);
                lcd.setCursor(0, 0);
                lcd.print(line0);

                // Row 1: "28.0C 65% 300lx"
                char line1[17];
                snprintf(
                    line1,
                    sizeof(line1),
                    "%4.1fC %2.0f%% %3.0flx ",
                    g_latestSensorData.temperature,
                    g_latestSensorData.humidity,
                    g_latestSensorData.light_lux
                );
                lcd.setCursor(0, 1);
                lcd.print(line1);
            }
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void startClockPomodoroTask() {
    xTaskCreatePinnedToCore(
        taskClockPomodoro,
        "ClockPomodoro",
        4096,
        NULL,
        2,
        NULL,
        1
    );
}
