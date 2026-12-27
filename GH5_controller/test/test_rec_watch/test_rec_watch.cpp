// 실행 (GH5_controller/ 에서): c++ -std=c++11 -Isrc test/test_rec_watch/test_rec_watch.cpp -o /tmp/t && /tmp/t
#include "rec_watch.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

static CameraStatus camera(bool isRecording, bool isVerified = true) {
  CameraStatus status = {};
  status.isConnected = true;
  status.isRecording = isRecording;
  status.isRecVerified = isVerified;
  return status;
}

int main() {
  const CameraStatus rec = camera(true), idle = camera(false);

  // 대기 중에는 경고 없음
  RecWatch w = {};
  recWatchUpdate(w, true, idle, 100);
  recWatchUpdate(w, false, idle, 200);
  assert(!w.isAlert);

  // REC 직후의 이전 상태는 무시, 녹화 중 멈추면 경고, 재개되면 해제
  recWatchCommand(w, true, true, 1000);
  recWatchUpdate(w, true, idle, 2000);
  assert(!w.isAlert);
  recWatchUpdate(w, true, rec, 5000);
  assert(!w.isAlert);
  recWatchUpdate(w, true, idle, 6000);
  assert(w.isAlert);
  recWatchUpdate(w, true, camera(true, false), 6500); // 확인 불가로 경고가 풀리면 안 됨
  assert(w.isAlert);
  recWatchUpdate(w, true, rec, 7000);
  assert(!w.isAlert);

  // 녹화 중 연결 끊김도 경고
  recWatchUpdate(w, false, idle, 8000);
  assert(w.isAlert);

  // STOP은 경고를 풀고, 늦게 도착한 이전 REC 상태에 속지 않음
  recWatchCommand(w, false, true, 9000);
  assert(!w.isAlert);
  recWatchUpdate(w, true, rec, 10000);
  recWatchUpdate(w, true, idle, 14000);
  assert(!w.isAlert);

  // REC을 눌렀지만 시작되지 않음
  recWatchCommand(w, true, true, 20000);
  recWatchUpdate(w, true, idle, 24000);
  assert(w.isAlert);

  // 카메라에서 직접 시작한 녹화도 감시
  RecWatch manual = {};
  recWatchUpdate(manual, true, rec, 100);
  recWatchUpdate(manual, true, idle, 200);
  assert(manual.isAlert);

  // 꺼져 있던 카메라는 전체 REC에서 제외. 시간 카운터가 넘어가도 정상
  RecWatch off = {};
  recWatchCommand(off, true, false, 0xFFFFFF00u);
  recWatchUpdate(off, false, idle, 5000);
  assert(!off.isAlert);

  // REC 유실: 4초 간격으로 재전송, 반영되면 중단하고 카메라에서 멈춰도 되살리지 않음
  RecWatch r = {};
  recWatchCommand(r, true, true, 1000);
  assert(!recWatchUpdate(r, true, idle, 4000));
  assert(recWatchUpdate(r, true, idle, 5000) && r.isAlert);
  assert(!recWatchUpdate(r, true, idle, 6000));
  assert(recWatchUpdate(r, true, idle, 9000));
  assert(!recWatchUpdate(r, true, rec, 11000) && !r.isAlert);
  assert(!recWatchUpdate(r, true, idle, 15000) && r.isAlert);

  // STOP 유실: 재전송하고, 늦게 멈춰도 중단 경고를 내지 않음
  recWatchCommand(r, false, true, 20000);
  assert(recWatchUpdate(r, true, rec, 24000) && !r.isAlert);
  assert(!recWatchUpdate(r, true, idle, 26000) && !r.isAlert);

  // 끝까지 멈추지 않으면 재전송을 그만두고 다시 녹화 중으로 감시
  recWatchCommand(r, false, true, 30000);
  assert(recWatchUpdate(r, true, rec, 34000));
  assert(!recWatchUpdate(r, true, rec, 45000));
  assert(!recWatchUpdate(r, true, rec, 49000) && !r.isPending && r.isExpected);

  // 연결이 끊긴 동안은 보내지 않고, 제한 시간 안에 돌아오면 재전송
  RecWatch drop = {};
  recWatchCommand(drop, true, true, 0);
  assert(!recWatchUpdate(drop, false, idle, 5000) && drop.isAlert);
  assert(recWatchUpdate(drop, true, idle, 10000));
  assert(!recWatchUpdate(drop, true, idle, 60000)); // 늦게는 안 보냄

  // 꺼져 있던 카메라는 나중에 켜져도 녹화를 시작하지 않음
  RecWatch late = {};
  recWatchCommand(late, true, false, 0);
  assert(!recWatchUpdate(late, true, idle, 5000));
  puts("rec_watch: OK");
}
