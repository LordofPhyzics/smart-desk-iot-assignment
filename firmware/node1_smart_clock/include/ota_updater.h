#pragma once
#include <Arduino.h>

extern String g_lastOtaStatus;

String getDefaultCoreIotOtaUrl();
bool reportCoreIotFwState(const char *state, const char *errorMsg = nullptr);
bool checkAndPerformCoreIotOTA();
bool performOTAUpdate(const String &binUrl = "");
