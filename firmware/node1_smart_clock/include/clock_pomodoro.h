#pragma once
#include <Arduino.h>

// ============================================================================
// Smart Desk Clock, Alarm, Local DHT20 & Pomodoro Timer State Machine
// ============================================================================

enum PomodoroState {
    POMO_IDLE = 0,
    POMO_FOCUS_RUNNING,     // 25-minute study session
    POMO_BREAK_RUNNING      // 5-minute break session
};

struct DeskClockState {
    int  alarm_hour;
    int  alarm_minute;
    bool alarm_enabled;
    bool alarm_ringing;

    bool lamp_state;        // Smart Desk Lamp ON/OFF
    uint8_t lamp_r;
    uint8_t lamp_g;
    uint8_t lamp_b;

    PomodoroState pomo_state;
    uint32_t pomo_remaining_sec;

    bool     buzzer_muted;
    uint32_t sit_seconds;
    uint32_t sit_minutes;
};

extern DeskClockState g_clockState;
extern bool g_hasLocalDHT20;
extern bool g_hasLocalLCD;

void scanI2CBus();
void initClockAndPeripherals();
void startClockPomodoroTask();
void setDeskLamp(bool on, uint8_t r = 255, uint8_t g = 220, uint8_t b = 180);
void togglePomodoroSession();
void resetPomodoroSession();
void triggerBuzzerBeep(uint16_t duration_ms = 200);
void stopBuzzer();
void getFormattedTime(char *outBuf, size_t len);
