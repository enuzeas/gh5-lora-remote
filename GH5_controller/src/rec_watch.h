#pragma once
// ============================================================
// 녹화 중단 감시 (하드웨어 의존성 없음)
// 녹화 중이어야 하는 카메라가 녹화하지 않거나 연결이 끊기면 경고한다.
// 녹화가 다시 확인되거나 STOP을 보내면 해제된다.
// REC/STOP이 반영되지 않았으면 잠시 동안 다시 보내게 한다.
// ============================================================

#include "ack_packet.h"
#include <stdint.h>

// 명령 전송, GH5 전환, 상태 읽기가 끝날 때까지는 이전 상태일 수 있다
#define REC_SETTLE_MS 4000
// 버튼을 누른 뒤 이 시간까지만 재전송한다 (뒤늦게 갑자기 녹화되지 않게)
#define REC_RESEND_WINDOW_MS 15000

struct RecWatch {
  bool isExpected; // 녹화 중이어야 함
  bool isAlert;
  bool isSettling;
  uint32_t commandMs;
  bool isPending;      // 명령이 아직 카메라 상태에 반영되지 않음
  bool isStartCommand; // 마지막 명령이 REC
  uint32_t lastSendMs;
};

// REC/STOP 전송 시 호출. isReachable = 슬레이브가 응답하고 GH5도 연결됨
inline void recWatchCommand(RecWatch &watch, bool isStart, bool isReachable,
                            uint32_t nowMs) {
  // 이미 다루던 카메라가 아니면 나중에 켜져도 재전송하지 않는다
  watch.isPending = isReachable || watch.isExpected || watch.isPending;
  watch.isStartCommand = isStart;
  watch.lastSendMs = nowMs;
  // 원래 꺼져 있던 카메라는 전체 REC에서 경고 대상이 아니다
  watch.isExpected = isStart && (isReachable || watch.isExpected);
  watch.isAlert = false;
  watch.isSettling = true;
  watch.commandMs = nowMs;
}

// 마지막 명령이 반영됐는지 보고, 다시 보내야 하면 true
inline bool recWatchResend(RecWatch &watch, bool isReachable, bool isRecording,
                           uint32_t nowMs) {
  if (!watch.isPending)
    return false;
  uint32_t elapsedMs = nowMs - watch.commandMs;
  // 한 번 반영된 뒤에는 카메라에서 직접 바꿔도 되돌리지 않는다
  if ((isReachable && isRecording == watch.isStartCommand) ||
      elapsedMs >= REC_RESEND_WINDOW_MS + REC_SETTLE_MS) {
    watch.isPending = false;
    return false;
  }
  if (!isReachable || elapsedMs >= REC_RESEND_WINDOW_MS ||
      nowMs - watch.lastSendMs < REC_SETTLE_MS)
    return false;
  watch.lastSendMs = nowMs;
  return true;
}

// 새 상태를 받았거나 LOST가 됐을 때 호출. 마지막 명령을 다시 보내야 하면 true
inline bool recWatchUpdate(RecWatch &watch, bool isReachable,
                           const CameraStatus &camera, uint32_t nowMs) {
  if (watch.isSettling && nowMs - watch.commandMs < REC_SETTLE_MS)
    return false;
  watch.isSettling = false;
  bool shouldResend =
      recWatchResend(watch, isReachable, camera.isRecording, nowMs);

  if (!isReachable) {
    watch.isAlert = watch.isExpected;
    return shouldResend;
  }
  if (!camera.isRecVerified) // 확인 불가는 REC?로 따로 표시. 기존 경고는 유지
    return shouldResend;
  if (camera.isRecording && !watch.isPending) // STOP 재전송 중이면 제외
    watch.isExpected = true; // 카메라에서 직접 시작한 녹화도 감시
  watch.isAlert = watch.isExpected && !camera.isRecording;
  return shouldResend;
}
