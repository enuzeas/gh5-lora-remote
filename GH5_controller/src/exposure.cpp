// ============================================================
// 노출 값 관리 — 구현
// ============================================================

#include "exposure.h"
#include "ack_packet.h"
#include <stdio.h>

#define TARGET_COUNT 9 // ALL + 8대

static const uint16_t ISO_VALUES[] = {
    200,  250,  320,  400,  500,  640,  800,  1000, 1250, 1600,
    2000, 2500, 3200, 4000, 5000, 6400, 8000, 10000, 12800};
static const uint16_t SHUTTER_DENOMINATORS[] = { // 1/N초
    25,  30,  40,  50,  60,  80,  100, 125,  160,  200,
    250, 320, 400, 500, 640, 800, 1000, 1250, 1600, 2000};
static const uint16_t APERTURE_X10[] = { // F값 × 10
    12, 14, 17, 20, 22, 25,  28,  32,  35,  40,  45,  50, 56,
    63, 71, 80, 90, 100, 110, 130, 140, 160, 180, 200, 220};
static const uint16_t KELVIN_D100[] = {28, 32, 35, 38, 40, 43, 50, 56, 65}; // K ÷ 100

struct Ladder {
  const uint16_t *values;
  uint8_t count;
  uint16_t start;
};

#define LADDER(arr, start) {arr, sizeof(arr) / sizeof(arr[0]), start}
static const Ladder LADDERS[EXP_COUNT] = {
    LADDER(ISO_VALUES, 800),
    LADDER(SHUTTER_DENOMINATORS, 50), // 1/50
    LADDER(APERTURE_X10, 56),         // F5.6
    LADDER(KELVIN_D100, 56),          // 5600K
};

enum SettingState : uint8_t {
  SETTING_UNSET,   // 기준값 없음 (카메라 미연결 또는 조작 전)
  SETTING_SENT,    // 보냈지만 GH5에서 확인되지 않음
  SETTING_REPORTED // GH5가 보고한 값
};
struct Setting {
  SettingState state;
  uint16_t value; // 0 = 시작값 사용
};
static Setting settings[TARGET_COUNT][EXP_COUNT];

static uint16_t currentValue(uint8_t target, ExposureParam param) {
  uint16_t value = settings[target][param].value;
  return value ? value : LADDERS[param].start;
}

// AUTO처럼 숫자가 아닌 값에서는 시작값부터 조작한다
static bool isNumeric(ExposureParam param, uint16_t value) {
  if (param == EXP_ISO)
    return value != CAMERA_ISO_AUTO;
  return param != EXP_WHITE_BALANCE || value > CAMERA_WB_PRESET;
}

// GH5 값이 목록에 없어도(예: 1/48) 바로 다음 단계로 이동한다
static uint16_t nextValue(const Ladder &ladder, uint16_t from,
                          int8_t direction) {
  if (direction > 0) {
    for (uint8_t i = 0; i < ladder.count; i++)
      if (ladder.values[i] > from)
        return ladder.values[i];
  } else {
    for (uint8_t i = ladder.count; i > 0; i--)
      if (ladder.values[i - 1] < from)
        return ladder.values[i - 1];
  }
  return from;
}

void exposureStep(uint8_t target, ExposureParam param, int8_t direction) {
  const Ladder &ladder = LADDERS[param];
  uint16_t value = currentValue(target, param);
  if (!isNumeric(param, value))
    value = ladder.start;
  else if (settings[target][param].state != SETTING_UNSET)
    value = nextValue(ladder, value, direction);

  Setting next = {SETTING_SENT, value};
  settings[target][param] = next;
  if (target == 0) {
    for (uint8_t i = 1; i < TARGET_COUNT; i++)
      settings[i][param] = next;
  }
}

// 연결된 카메라가 있고 모두 같은 값을 보고했는지
static bool isEveryCameraAt(ExposureParam param, uint16_t value) {
  bool hasCamera = false;
  for (uint8_t i = 1; i < TARGET_COUNT; i++) {
    const Setting &camera = settings[i][param];
    if (camera.state == SETTING_UNSET)
      continue;
    if (camera.state != SETTING_REPORTED || camera.value != value)
      return false;
    hasCamera = true;
  }
  return hasCamera;
}

void exposureReport(uint8_t target, ExposureParam param, uint16_t value) {
  if (value == CAMERA_VALUE_UNKNOWN) {
    settings[target][param].state = SETTING_SENT; // 값은 유지하되 미확인
    return;
  }
  settings[target][param] = {SETTING_REPORTED, value};
  if (isEveryCameraAt(param, value))
    settings[0][param] = {SETTING_REPORTED, value}; // ALL도 실제 값에서 시작
}

void exposureForget(uint8_t target) {
  for (Setting &setting : settings[target])
    setting.state = SETTING_UNSET;
}

bool isExposureConfirmed(uint8_t target, ExposureParam param) {
  if (target != 0)
    return settings[target][param].state == SETTING_REPORTED;
  return isEveryCameraAt(param, currentValue(0, param));
}

uint32_t exposureValue(uint8_t target, ExposureParam param) {
  uint32_t value = currentValue(target, param);
  if (param == EXP_SHUTTER)
    return value * 1000; // GH5: 1/N초 = N × 1000
  return param == EXP_WHITE_BALANCE ? value * 100 : value;
}

void exposureLabel(uint8_t target, ExposureParam param, char *out, size_t len) {
  unsigned value = currentValue(target, param);
  if (!isNumeric(param, value))
    snprintf(out, len, param == EXP_WHITE_BALANCE && value == CAMERA_WB_PRESET
                           ? "PRESET"
                           : "AUTO");
  else if (param == EXP_ISO)
    snprintf(out, len, "%u", value);
  else if (param == EXP_SHUTTER)
    snprintf(out, len, "1/%u", value);
  else if (param == EXP_WHITE_BALANCE)
    snprintf(out, len, "%uK", value * 100);
  else
    snprintf(out, len, "F%u.%u", value / 10, value % 10);
}
