#pragma once
// ============================================================
// 노출 값 관리 (ISO / 셔터스피드 / 조리개 / 색온도)
// 대상별로 GH5가 보고한 값과 조종기가 보낸 값을 관리한다.
// target 0=ALL, 1~8=개별. 값 단위: ISO, 1/N초의 N, F값 × 10, K ÷ 100
// ============================================================

#include <stddef.h>
#include <stdint.h>

enum ExposureParam : uint8_t {
  EXP_ISO,
  EXP_SHUTTER,
  EXP_APERTURE,
  EXP_WHITE_BALANCE,
  EXP_COUNT
};

// 한 단계 이동. 기준값이 없으면 이동하지 않고 화면의 값을 확정한다
void exposureStep(uint8_t target, ExposureParam param, int8_t direction);
void exposureReport(uint8_t target, ExposureParam param, uint16_t value); // GH5가 보고한 값
void exposureForget(uint8_t target); // 카메라 연결 끊김
// GH5에서 확인된 값인지. ALL은 연결된 카메라가 모두 같은 값일 때
bool isExposureConfirmed(uint8_t target, ExposureParam param);
uint32_t exposureValue(uint8_t target, ExposureParam param); // GH5 전송값
void exposureLabel(uint8_t target, ExposureParam param, char *out, size_t len);
