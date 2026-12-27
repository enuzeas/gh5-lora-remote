#pragma once
// ============================================================
// LiPo 1셀 전압(mV) → 잔량(%) 변환 (하드웨어 의존 없음)
// 전압만으로 추정하므로 대략적인 값이다
// ============================================================

#include <stddef.h>
#include <stdint.h>

#define BATTERY_UNKNOWN     (-1)      // 배터리 없음 또는 측정 실패
#define BATTERY_PRESENT_MV  2500      // 이보다 낮으면 배터리가 없는 것으로 본다

struct BatteryPoint {
  uint16_t mv;
  int8_t percent;
};

inline int8_t batteryPercentFromMv(uint32_t mv) {
  static const BatteryPoint CURVE[] = {
      {4180, 100}, {4060, 90}, {3980, 80}, {3920, 70}, {3870, 60}, {3820, 50},
      {3790, 40},  {3770, 30}, {3740, 20}, {3680, 10}, {3450, 5},  {3300, 0}};
  static const size_t COUNT = sizeof(CURVE) / sizeof(CURVE[0]);

  if (mv < BATTERY_PRESENT_MV)
    return BATTERY_UNKNOWN;
  if (mv >= CURVE[0].mv)
    return 100;
  for (size_t i = 1; i < COUNT; i++) {
    const BatteryPoint &hi = CURVE[i - 1], &lo = CURVE[i];
    if (mv >= lo.mv)
      return lo.percent +
             (mv - lo.mv) * (hi.percent - lo.percent) / (hi.mv - lo.mv);
  }
  return 0;
}
