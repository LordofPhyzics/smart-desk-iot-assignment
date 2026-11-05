#pragma once
#include <Arduino.h>

// ============================================================================
// Smart Desk Clock, Alarm & Pomodoro Timer State Machine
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
};

extern DeskClockState g_clockState;

void initClockAndPeripherals();
void startClockPomodoroTask();
void setDeskLamp(bool on, uint8_t r = 255, uint8_t g = 220, uint8_t b = 180);
void triggerBuzzerBeep(uint16_t duration_ms = 200);
