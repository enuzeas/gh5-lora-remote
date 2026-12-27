// 실행 (GH5_controller/ 에서): c++ -std=c++11 -Isrc test/test_battery_level/test_battery_level.cpp -o /tmp/t && /tmp/t
#include "battery_level.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

int main() {
  // 배터리 없음
  assert(batteryPercentFromMv(0) == BATTERY_UNKNOWN);
  assert(batteryPercentFromMv(2499) == BATTERY_UNKNOWN);

  // 양 끝과 표의 값
  assert(batteryPercentFromMv(2500) == 0);
  assert(batteryPercentFromMv(3300) == 0);
  assert(batteryPercentFromMv(3740) == 20);
  assert(batteryPercentFromMv(3820) == 50);
  assert(batteryPercentFromMv(4180) == 100);
  assert(batteryPercentFromMv(4300) == 100);

  // 사이 값은 보간하고, 전압이 오르면 잔량이 줄지 않는다
  assert(batteryPercentFromMv(3845) == 55);
  for (uint32_t mv = 2500; mv < 4300; mv++)
    assert(batteryPercentFromMv(mv) <= batteryPercentFromMv(mv + 1));

  puts("battery_level OK");
}
