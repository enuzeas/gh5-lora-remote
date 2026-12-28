#pragma once
// ============================================================
// 슬레이브 상태 관리 모듈
// 8대 슬레이브의 RSSI, REC 상태, LOST 판정
// ============================================================

#include "ack_packet.h"
#include "config.h"
#include "rec_timer.h"
#include "rec_watch.h"

struct SlaveInfo {
  uint8_t id;              // 1~8
  int16_t rssi;            // 최신 RSSI (dBm)
  CameraStatus camera;     // GH5에서 읽은 상태
  RecWatch recWatch;       // 녹화 중단 감시
  RecTimer recTimer;       // 녹화 경과 시간
  bool hasResponded;       // 전원 ON 이후 한 번이라도 응답함
  bool isLost;             // 연결 끊김
  uint8_t failCount;       // 연속 응답 실패 횟수
  uint32_t lastResponseMs; // 마지막 응답 시각 (millis)
};

void initSlaves();
SlaveInfo *getSlave(uint8_t idx); // 0-indexed
void updateSlave(uint8_t idx, int16_t rssi, const CameraStatus &camera);
void markFailed(uint8_t idx);
