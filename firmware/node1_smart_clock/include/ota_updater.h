#pragma once
#include <Arduino.h>

// ============================================================================
// Over-The-Air (OTA) Firmware Update Client (T14 - 2.0 pts)
// Supports HTTP .bin firmware download from CoreIOT / Local Release Server
// ============================================================================

extern String g_lastOtaStatus;

bool performOTAUpdate(const String &binUrl);
String getDefaultCoreIotOtaUrl();
