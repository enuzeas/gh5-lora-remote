// 실행 (GH5_controller/ 에서):
// c++ -std=c++11 -Isrc test/test_exposure/test_exposure.cpp src/exposure.cpp -o /tmp/t && /tmp/t
#include "exposure.h"
#include "ack_packet.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool labelIs(uint8_t target, ExposureParam param, const char *want) {
  char buf[12];
  exposureLabel(target, param, buf, sizeof(buf));
  return strcmp(buf, want) == 0;
}

int main() {
  // 기준값이 없으면 첫 조작은 표시된 값을 확정하고, 다음부터 이동
  assert(!isExposureConfirmed(0, EXP_ISO) && labelIs(0, EXP_ISO, "800"));
  exposureStep(0, EXP_ISO, 1);
  assert(exposureValue(8, EXP_ISO) == 800);
  exposureStep(0, EXP_ISO, 1);
  assert(exposureValue(0, EXP_ISO) == 1000);

  // 개별 변경은 다른 대상에 영향 없음
  exposureStep(3, EXP_ISO, -1);
  assert(exposureValue(3, EXP_ISO) == 800 && exposureValue(4, EXP_ISO) == 1000);

  // GH5가 보고하면 확인됨. ALL은 연결된 카메라가 모두 같아야 확인됨
  for (uint8_t i = 1; i <= 8; i++) exposureForget(i);
  assert(!isExposureConfirmed(0, EXP_ISO)); // 연결된 카메라 없음
  exposureReport(1, EXP_ISO, 1000);
  assert(isExposureConfirmed(1, EXP_ISO) && isExposureConfirmed(0, EXP_ISO));
  exposureReport(2, EXP_ISO, 400);
  assert(isExposureConfirmed(2, EXP_ISO) && !isExposureConfirmed(0, EXP_ISO));

  // 카메라의 현재 값에서 바로 이동하고, 보고 전까지는 미확인
  exposureStep(2, EXP_ISO, 1);
  assert(exposureValue(2, EXP_ISO) == 500 && !isExposureConfirmed(2, EXP_ISO));

  // 목록에 없는 값
  exposureReport(1, EXP_SHUTTER, 48);
  assert(labelIs(1, EXP_SHUTTER, "1/48"));
  exposureStep(1, EXP_SHUTTER, 1);
  assert(exposureValue(1, EXP_SHUTTER) == 50000);
  exposureReport(1, EXP_SHUTTER, 48);
  exposureStep(1, EXP_SHUTTER, -1);
  assert(exposureValue(1, EXP_SHUTTER) == 40000);

  // 읽지 못한 값은 마지막으로 보낸 값을 유지
  exposureReport(1, EXP_SHUTTER, CAMERA_VALUE_UNKNOWN);
  assert(exposureValue(1, EXP_SHUTTER) == 40000);

  // ISO AUTO에서는 시작값으로
  exposureReport(1, EXP_ISO, CAMERA_ISO_AUTO);
  assert(labelIs(1, EXP_ISO, "AUTO"));
  exposureStep(1, EXP_ISO, -1);
  assert(exposureValue(1, EXP_ISO) == 800);

  // 읽을 수 없게 된 값은 더 이상 확인된 값이 아니다
  exposureReport(1, EXP_SHUTTER, 100);
  exposureReport(1, EXP_SHUTTER, CAMERA_VALUE_UNKNOWN);
  assert(!isExposureConfirmed(1, EXP_SHUTTER));

  // 카메라 값이 모두 같으면 ALL도 그 값에서 이동
  exposureReport(1, EXP_ISO, 1600);
  exposureReport(2, EXP_ISO, 1600);
  assert(isExposureConfirmed(0, EXP_ISO) && labelIs(0, EXP_ISO, "1600"));
  exposureStep(0, EXP_ISO, 1);
  assert(exposureValue(0, EXP_ISO) == 2000);

  // 연결됐지만 값을 읽지 못한 카메라가 있으면 ALL은 미확인
  for (uint8_t i = 1; i <= 8; i++) exposureForget(i);
  exposureReport(1, EXP_ISO, 2000);
  assert(isExposureConfirmed(0, EXP_ISO));
  exposureReport(2, EXP_ISO, CAMERA_VALUE_UNKNOWN);
  assert(!isExposureConfirmed(0, EXP_ISO));

  // 색온도: AUTO와 프리셋에서는 시작값으로, 전송은 K 단위
  exposureReport(1, EXP_WHITE_BALANCE, CAMERA_WB_AUTO);
  assert(labelIs(1, EXP_WHITE_BALANCE, "AUTO"));
  exposureStep(1, EXP_WHITE_BALANCE, 1);
  assert(exposureValue(1, EXP_WHITE_BALANCE) == 5600);
  exposureReport(1, EXP_WHITE_BALANCE, CAMERA_WB_PRESET);
  assert(labelIs(1, EXP_WHITE_BALANCE, "PRESET"));
  exposureReport(1, EXP_WHITE_BALANCE, 55); // 목록에 없는 5500K
  assert(labelIs(1, EXP_WHITE_BALANCE, "5500K"));
  exposureStep(1, EXP_WHITE_BALANCE, -1);
  assert(exposureValue(1, EXP_WHITE_BALANCE) == 5000);

  // 자주 쓰는 색온도는 한 단계씩 이어진다
  exposureReport(1, EXP_WHITE_BALANCE, 32);
  const uint32_t commonKelvins[] = {3500, 3800, 4000};
  for (uint32_t kelvin : commonKelvins) {
    exposureStep(1, EXP_WHITE_BALANCE, 1);
    assert(exposureValue(1, EXP_WHITE_BALANCE) == kelvin);
  }

  // 양 끝에서 멈춤
  for (int i = 0; i < 100; i++) exposureStep(1, EXP_APERTURE, 1);
  assert(exposureValue(1, EXP_APERTURE) == 220);
  for (int i = 0; i < 100; i++) exposureStep(1, EXP_APERTURE, -1);
  assert(exposureValue(1, EXP_APERTURE) == 12 && labelIs(1, EXP_APERTURE, "F1.2"));
  puts("exposure: OK");
}
