// ============================================================
// 슬레이브 상태 관리 — 구현
// ============================================================

#include "slave_manager.h"

static SlaveInfo slaves[NUM_SLAVES];

void initSlaves() {
  for (uint8_t i = 0; i < NUM_SLAVES; i++) {
    slaves[i].id = i + 1;
    slaves[i].rssi = 0;
    slaves[i].camera = {};
    slaves[i].recWatch = {};
    slaves[i].recTimer = {};
    slaves[i].hasResponded = false;
    slaves[i].isLost = true; // 초기에는 모두 LOST (통신 전)
    slaves[i].failCount = LOST_THRESHOLD;
    slaves[i].lastResponseMs = 0;
  }
}

SlaveInfo *getSlave(uint8_t idx) {
  if (idx >= NUM_SLAVES)
    return nullptr;
  return &slaves[idx];
}

void updateSlave(uint8_t idx, int16_t rssi, const CameraStatus &camera) {
  if (idx >= NUM_SLAVES)
    return;

  slaves[idx].rssi = rssi;
  slaves[idx].camera = camera;
  slaves[idx].hasResponded = true;
  slaves[idx].isLost = false;
  slaves[idx].failCount = 0;
  slaves[idx].lastResponseMs = millis();
  recTimerUpdate(slaves[idx].recTimer, camera, slaves[idx].lastResponseMs);
}

void markFailed(uint8_t idx) {
  if (idx >= NUM_SLAVES)
    return;

  slaves[idx].failCount++;
  if (slaves[idx].failCount >= LOST_THRESHOLD) {
    slaves[idx].isLost = true;
  }
}
