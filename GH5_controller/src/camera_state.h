#pragma once
// ============================================================
// 카메라 한 칸에 표시할 상태 — OLED와 휴대폰 화면 공용 (하드웨어 의존성 없음)
// ============================================================

#include "slave_manager.h"

enum CameraState {
  CAM_UNUSED,      // 켠 뒤로 응답한 적 없음
  CAM_LOST,        // 슬레이브와 무선이 끊김
  CAM_STOPPED,     // 녹화 중이어야 하는데 멈춤
  CAM_USB_LOST,    // 녹화 중 GH5 USB가 끊김
  CAM_REC_UNKNOWN, // GH5가 녹화 상태를 알려주지 않음
  CAM_RECORDING,
  CAM_STANDBY,
  CAM_NO_USB // 슬레이브는 응답하지만 GH5가 연결되지 않음
};

inline CameraState cameraState(const SlaveInfo &slave) {
  if (!slave.hasResponded)
    return CAM_UNUSED;
  if (slave.isLost)
    return CAM_LOST;
  if (slave.recWatch.isAlert)
    return slave.camera.isConnected ? CAM_STOPPED : CAM_USB_LOST;
  if (slave.camera.isConnected && !slave.camera.isRecVerified)
    return CAM_REC_UNKNOWN;
  if (slave.camera.isRecording)
    return CAM_RECORDING;
  return slave.camera.isConnected ? CAM_STANDBY : CAM_NO_USB;
}
