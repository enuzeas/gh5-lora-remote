#pragma once
// ============================================================
// GH5 녹화/노출/초점 제어 모듈
// GPIO19(D-)/GPIO20(D+) USB 호스트 → GH5 USB-C (PC Tether 모드)
// ============================================================

#include "../../src/ack_packet.h"
#include <stdint.h>

enum ExposureSetting : uint8_t {
  EXPOSURE_ISO,
  EXPOSURE_SHUTTER,
  EXPOSURE_APERTURE,
  EXPOSURE_WHITE_BALANCE, // 색온도 (K)
  EXPOSURE_COUNT
};

void initTrigger();
void triggerOn();   // 녹화 시작 명령 예약 (즉시 반환)
void triggerOff();  // 녹화 중지 명령 예약 (즉시 반환)
void triggerAutofocus(); // AF 1회 예약 (즉시 반환)
void setExposure(ExposureSetting setting, uint32_t value); // 예약 (즉시 반환)
CameraStatus getCameraStatus(); // GH5에서 마지막으로 읽은 상태
bool isRecordingInterrupted(); // 녹화 중 USB가 끊긴 뒤 아직 다시 연결되지 않음
