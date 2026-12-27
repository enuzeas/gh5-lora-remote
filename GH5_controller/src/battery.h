#pragma once
// ============================================================
// 조종기 LiPo 잔량 측정 (보드 내장 분압 회로)
// ============================================================

#include "battery_level.h"

void updateBattery();     // loop()에서 호출. BATTERY_INTERVAL_MS마다 측정
int8_t batteryPercent();  // 0~100, 모르면 BATTERY_UNKNOWN
bool isBatteryLow();
