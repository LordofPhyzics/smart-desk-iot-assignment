#include "clock_pomodoro.h"
#include "espnow_receiver.h"

#if __has_include("config.h")
#include "config.h"
#else
#include "config.example.h"
#endif

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Adafruit_NeoPixel.h>
#include <time.h>

static LiquidCrystal_I2C lcd(LCD_I2C_ADDR, 16, 2);
static Adafruit_NeoPixel deskLamp(NEOPIXEL_COUNT, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);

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

void triggerBuzzerBeep(uint16_t duration_ms) {
    tone(BUZZER_PIN, 2000, duration_ms);
}

void initClockAndPeripherals() {
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    lcd.init();
    lcd.backlight();

    deskLamp.begin();
    deskLamp.clear();
    deskLamp.show();

    lcd.setCursor(0, 0);
    lcd.print("Smart Desk Clock");
    lcd.setCursor(0, 1);
    lcd.print("FW v" FIRMWARE_VERSION " Ready");
    triggerBuzzerBeep(150);
    delay(1200);
    lcd.clear();
}

static void taskClockPomodoro(void *pvParameters) {
    uint32_t lastTickMs = millis();
    bool lastBtnState = HIGH;

    for (;;) {
        // 1. Poll BOOT / Pomodoro Button (Short press toggles Pomodoro + Desk Lamp)
        bool btnState = digitalRead(BOOT_BTN_PIN);
        if (lastBtnState == HIGH && btnState == LOW) {
            if (g_clockState.pomo_state == POMO_IDLE) {
                g_clockState.pomo_state = POMO_FOCUS_RUNNING;
                setDeskLamp(true, 255, 220, 180); // Warm white study lamp
                triggerBuzzerBeep(120);
                Serial.println("[Pomodoro] Started 25:00 Focus Session & Desk Lamp ON");
            } else {
                g_clockState.pomo_state = POMO_IDLE;
                g_clockState.pomo_remaining_sec = 25 * 60;
                setDeskLamp(false);
                triggerBuzzerBeep(80);
                Serial.println("[Pomodoro] Reset to IDLE & Desk Lamp OFF");
            }
        }
        lastBtnState = btnState;

        // 2. Update 1-second Clock & Pomodoro Countdown
        if (millis() - lastTickMs >= 1000) {
            lastTickMs += 1000;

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

            uint8_t pomo_m = g_clockState.pomo_remaining_sec / 60;
            uint8_t pomo_s = g_clockState.pomo_remaining_sec % 60;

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
