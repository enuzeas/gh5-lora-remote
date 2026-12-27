// ============================================================
// 조종기 LiPo 잔량 측정 — 구현
// ============================================================

#include "battery.h"
#include "config.h"

static int8_t percent = BATTERY_UNKNOWN;

static uint32_t readBatteryMv(uint8_t enableLevel) {
  pinMode(PIN_BATTERY_CTRL, OUTPUT);
  digitalWrite(PIN_BATTERY_CTRL, enableLevel);
  delay(BATTERY_SETTLE_MS);
  uint32_t sumMv = 0;
  for (uint8_t i = 0; i < BATTERY_SAMPLES; i++)
    sumMv += analogReadMilliVolts(PIN_BATTERY_ADC);
  pinMode(PIN_BATTERY_CTRL, INPUT); // 측정 회로를 꺼 배터리 소모를 막는다
  return sumMv / BATTERY_SAMPLES * BATTERY_DIVIDER_X10 / 10;
}

void updateBattery() {
  static uint32_t lastReadMs = 0;
  if (lastReadMs != 0 && millis() - lastReadMs < BATTERY_INTERVAL_MS)
    return;
  lastReadMs = millis();

  analogSetPinAttenuation(PIN_BATTERY_ADC, ADC_2_5db);
  // 측정 회로를 켜는 신호가 V3.0/3.1은 LOW, V3.2는 HIGH다.
  // 꺼진 쪽은 0V에 가까우므로 큰 값이 배터리 전압이다.
  uint32_t lowMv = readBatteryMv(LOW), highMv = readBatteryMv(HIGH);
  percent = batteryPercentFromMv(max(lowMv, highMv));
  Serial.printf("[BAT] low=%lumV high=%lumV %d%%\n", (unsigned long)lowMv,
                (unsigned long)highMv, percent);
}

int8_t batteryPercent() { return percent; }

bool isBatteryLow() {
  return percent != BATTERY_UNKNOWN && percent <= BATTERY_LOW_PERCENT;
}
