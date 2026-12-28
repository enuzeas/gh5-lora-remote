#pragma once
// ============================================================
// 녹화 경과 시간 (하드웨어 의존성 없음)
// GH5가 시간을 알려주지 않아 녹화를 처음 확인한 때부터 센다
// ============================================================

#include "ack_packet.h"
#include <stdint.h>

// 직전 대기 확인이 이보다 오래됐으면 그 사이 언제 시작했는지 알 수 없다
#define REC_START_KNOWN_MS 10000

struct RecTimer {
  bool isRunning;
  bool isStartKnown; // false면 실제 녹화는 더 길 수 있다
  uint32_t startMs;
  bool hasSeenIdle;
  uint32_t lastIdleMs;
};

// 새 상태를 받았을 때 호출. 확인할 수 없는 동안에는 재던 시간을 유지한다
inline void recTimerUpdate(RecTimer &timer, const CameraStatus &camera,
                           uint32_t nowMs) {
  if (!camera.isConnected || !camera.isRecVerified)
    return;
  if (!camera.isRecording) {
    timer.isRunning = false;
    timer.hasSeenIdle = true;
    timer.lastIdleMs = nowMs;
    return;
  }
  if (timer.isRunning)
    return;
  timer.isRunning = true;
  timer.startMs = nowMs;
  timer.isStartKnown =
      timer.hasSeenIdle && nowMs - timer.lastIdleMs < REC_START_KNOWN_MS;
}
