#pragma once
// ============================================================
// 휴대폰 상태 화면에 보내는 JSON (하드웨어 의존성 없음)
// 노출 값은 ack_packet.h의 숫자 그대로 보내고 표시는 status_page.h가 한다
// ============================================================

#include "event_log.h"
#include <stdio.h>

#define STATUS_JSON_SIZE 3584 // 8대와 사건이 모두 가장 긴 값일 때도 들어간다 (테스트로 확인)

inline const char *cameraStateName(CameraState state) {
  switch (state) {
  case CAM_LOST:
    return "lost";
  case CAM_STOPPED:
    return "stopped";
  case CAM_USB_LOST:
    return "usbLost";
  case CAM_REC_UNKNOWN:
    return "recUnknown";
  case CAM_RECORDING:
    return "rec";
  case CAM_STANDBY:
    return "standby";
  case CAM_NO_USB:
    return "noUsb";
  default:
    return "unused";
  }
}

// out에 다 들어가지 않으면 false. 시각은 모두 조종기를 켠 뒤의 ms다
inline bool statusJson(char *out, size_t size, const SlaveInfo *slaves,
                       const EventLog &log, int batteryPercent, bool isBusy,
                       uint32_t nowMs) {
  int used = snprintf(
      out, size, "{\"now\":%lu,\"battery\":%d,\"busy\":%s,\"cameras\":[",
      (unsigned long)nowMs, batteryPercent, isBusy ? "true" : "false");
  for (uint8_t i = 0; i < NUM_SLAVES && used >= 0 && (size_t)used < size; i++) {
    const SlaveInfo &s = slaves[i];
    used += snprintf(
        out + used, size - used,
        "%s{\"id\":%u,\"state\":\"%s\",\"alert\":%s,\"rssi\":%d,\"age\":%lu,"
        "\"recS\":%lu,\"recExact\":%s,"
        "\"iso\":%u,\"shutter\":%u,\"iris\":%u,\"wb\":%u}",
        i ? "," : "", s.id, cameraStateName(cameraState(s)),
        s.recWatch.isAlert ? "true" : "false", s.rssi,
        (unsigned long)((nowMs - s.lastResponseMs) / 1000),
        s.recTimer.isRunning
            ? (unsigned long)((nowMs - s.recTimer.startMs) / 1000)
            : 0UL,
        s.recTimer.isStartKnown ? "true" : "false", s.camera.iso,
        s.camera.shutter, s.camera.aperture, s.camera.whiteBalance);
  }
  if (used >= 0 && (size_t)used < size)
    used += snprintf(out + used, size - used, "],\"events\":[");
  for (uint8_t i = 0; i < log.count && used >= 0 && (size_t)used < size; i++) {
    const CameraEvent &e = eventLogGet(log, i);
    used += snprintf(out + used, size - used, "%s[%lu,%u,\"%s\",\"%s\"]",
                     i ? "," : "", (unsigned long)e.ms, e.cameraId,
                     cameraStateName(e.from), cameraStateName(e.to));
  }
  if (used >= 0 && (size_t)used < size)
    used += snprintf(out + used, size - used, "]}");
  return used >= 0 && (size_t)used < size;
}
