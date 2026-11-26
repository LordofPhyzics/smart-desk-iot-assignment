#pragma once
#include <Arduino.h>

// ============================================================================
// On-Device Web Server (T07) - Local Display, Alarm Setup & Lamp Control
// Extended from Course Lab 4 (mainserver.cpp)
// ============================================================================

extern bool g_isAPMode;

void initOnDeviceWebServer();
void startWebServerTask();
