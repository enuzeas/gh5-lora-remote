// 실행 (GH5_controller/ 에서): c++ -std=c++11 -Isrc test/test_rec_timer/test_rec_timer.cpp -o /tmp/t && /tmp/t
#include "rec_timer.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

static CameraStatus camera(bool isRecording, bool isVerified = true,
                           bool isConnected = true) {
  CameraStatus status = {};
  status.isConnected = isConnected;
  status.isRecording = isRecording;
  status.isRecVerified = isVerified;
  return status;
}

int main() {
  // 대기를 본 직후 시작하면 시작 시각을 안다
  RecTimer t = {};
  recTimerUpdate(t, camera(false), 1000);
  assert(!t.isRunning);
  recTimerUpdate(t, camera(true), 3000);
  assert(t.isRunning && t.isStartKnown && t.startMs == 3000);

  // 계속 녹화 중이거나 잠시 확인할 수 없어도 처음 시각을 유지한다
  recTimerUpdate(t, camera(true), 5000);
  recTimerUpdate(t, camera(false, false), 6000);
  recTimerUpdate(t, camera(false, true, false), 7000);
  recTimerUpdate(t, camera(true), 8000);
  assert(t.isRunning && t.startMs == 3000);

  // 정지하면 끝나고, 다시 시작하면 새로 센다
  recTimerUpdate(t, camera(false), 9000);
  assert(!t.isRunning);
  recTimerUpdate(t, camera(true), 11000);
  assert(t.startMs == 11000 && t.isStartKnown);

  // 끊긴 사이에 시작했으면 시작 시각을 모른다
  recTimerUpdate(t, camera(false), 20000);
  recTimerUpdate(t, camera(true), 20000 + REC_START_KNOWN_MS);
  assert(t.isRunning && !t.isStartKnown);

  // 조종기를 켰을 때 이미 녹화 중
  RecTimer late = {};
  recTimerUpdate(late, camera(true), 500);
  assert(late.isRunning && !late.isStartKnown);

  puts("rec_timer: OK");
}
