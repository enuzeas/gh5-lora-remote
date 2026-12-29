// 실행 (GH5_controller/ 에서): c++ -std=c++11 -Isrc test/test_status_json/test_status_json.cpp -o /tmp/t && /tmp/t
#include "status_json.h"
#undef NDEBUG
#include <assert.h>
#include <string.h>

int main() {
  // 상태 판정: 무응답 > 끊김 > 경고 > 확인 불가 > 녹화 > 대기 순서
  SlaveInfo s = {};
  s.id = 1;
  s.isLost = true;
  assert(cameraState(s) == CAM_UNUSED);
  s.hasResponded = true;
  assert(cameraState(s) == CAM_LOST);
  s.isLost = false;
  assert(cameraState(s) == CAM_NO_USB);
  s.recWatch.isAlert = true;
  assert(cameraState(s) == CAM_USB_LOST);
  s.camera.isConnected = true;
  assert(cameraState(s) == CAM_STOPPED);
  s.recWatch.isAlert = false;
  s.camera.isRecording = true;
  assert(cameraState(s) == CAM_REC_UNKNOWN);
  s.camera.isRecVerified = true;
  assert(cameraState(s) == CAM_RECORDING);
  s.camera.isRecording = false;
  assert(cameraState(s) == CAM_STANDBY);

  // 사건 기록: 바뀐 때만 남고, 최근 것부터 읽으며, 가득 차면 오래된 것을 버린다
  SlaveInfo all[NUM_SLAVES] = {};
  for (uint8_t i = 0; i < NUM_SLAVES; i++)
    all[i].id = i + 1;
  EventLog log = {};
  eventLogUpdate(log, all, 100);
  assert(log.count == 0);
  all[2] = s;
  all[2].id = 3;
  eventLogUpdate(log, all, 200);
  eventLogUpdate(log, all, 300);
  assert(log.count == 1);
  assert(eventLogGet(log, 0).ms == 200 && eventLogGet(log, 0).cameraId == 3);
  assert(eventLogGet(log, 0).from == CAM_UNUSED);
  assert(eventLogGet(log, 0).to == CAM_STANDBY);

  char out[STATUS_JSON_SIZE];
  all[2].rssi = -60;
  all[2].camera.iso = 800;
  all[2].camera.shutter = 50;
  all[2].camera.aperture = 28;
  all[2].camera.whiteBalance = 56;
  all[2].lastResponseMs = 1000;
  assert(statusJson(out, sizeof(out), all, log, 85, false, 4500));
  assert(strstr(out, "{\"now\":4500,\"battery\":85,\"busy\":false,") == out);
  assert(strstr(out, "{\"id\":3,\"state\":\"standby\",\"alert\":false,"
                     "\"rssi\":-60,\"age\":3,\"recS\":0,\"recExact\":false,"
                     "\"iso\":800,\"shutter\":50,\"iris\":28,\"wb\":56}"));
  assert(strstr(out, "\"events\":[[200,3,\"unused\",\"standby\"]]}"));

  // 녹화 중이면 경과 시간이 나간다
  all[2].recTimer = {true, true, 2000, true, 0};
  assert(statusJson(out, sizeof(out), all, log, 85, false, 65000));
  assert(strstr(out, "\"recS\":63,\"recExact\":true"));

  for (uint32_t i = 0; i < EVENT_LOG_SIZE + 5; i++) {
    all[2].isLost = !all[2].isLost;
    eventLogUpdate(log, all, 1000 + i);
  }
  assert(log.count == EVENT_LOG_SIZE);
  assert(eventLogGet(log, 0).ms == 1000 + EVENT_LOG_SIZE + 4);
  assert(eventLogGet(log, EVENT_LOG_SIZE - 1).ms == 1005);

  // 8대와 사건이 모두 가장 긴 값이어도 들어간다
  for (SlaveInfo &one : all) {
    one = s;
    one.camera = {true, true, false, 65535, 65535, 255, 255};
    one.rssi = -32768;
    one.lastResponseMs = 1;
    one.recTimer = {true, false, 1, false, 0};
  }
  for (CameraEvent &e : log.events)
    e = {4294967295u, 8, CAM_REC_UNKNOWN, CAM_REC_UNKNOWN};
  assert(statusJson(out, sizeof(out), all, log, -1, false, 0));
  assert(out[strlen(out) - 1] == '}');

  // 버퍼가 작으면 어느 길이에서 잘려도 실패를 알린다
  size_t full = strlen(out);
  for (size_t size = 1; size <= full; size++)
    assert(!statusJson(out, size, all, log, -1, false, 0));
  assert(statusJson(out, full + 1, all, log, -1, false, 0));

  printf("status_json: OK (max %u bytes)\n", (unsigned)full);
}
