#pragma once
// ============================================================
// 사건 기록 — 카메라 상태가 바뀐 순간을 최근 것만 보관 (하드웨어 의존성 없음)
// 휴대폰 화면을 열지 않은 동안에도 남도록 조종기가 항상 기록한다
// ============================================================

#include "camera_state.h"

#define EVENT_LOG_SIZE 32

struct CameraEvent {
  uint32_t ms;
  uint8_t cameraId;
  CameraState from, to;
};

struct EventLog {
  CameraEvent events[EVENT_LOG_SIZE];
  uint8_t count;
  uint8_t next; // 다음에 쓸 자리. 가득 차면 가장 오래된 것을 덮어쓴다
  CameraState last[NUM_SLAVES];
};

inline void eventLogUpdate(EventLog &log, const SlaveInfo *slaves,
                           uint32_t nowMs) {
  for (uint8_t i = 0; i < NUM_SLAVES; i++) {
    CameraState state = cameraState(slaves[i]);
    if (state == log.last[i])
      continue;
    log.events[log.next] = {nowMs, slaves[i].id, log.last[i], state};
    log.next = (log.next + 1) % EVENT_LOG_SIZE;
    if (log.count < EVENT_LOG_SIZE)
      log.count++;
    log.last[i] = state;
  }
}

// age 0 = 가장 최근
inline const CameraEvent &eventLogGet(const EventLog &log, uint8_t age) {
  return log.events[(log.next + EVENT_LOG_SIZE - 1 - age) % EVENT_LOG_SIZE];
}
