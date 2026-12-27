#pragma once
// ============================================================
// 송신 전 채널 확인(LBT) — 마스터/슬레이브 공용
// LoRaWan_APP.h를 먼저 include해야 한다 (Radio)
// ============================================================

#include <stdint.h>

// LoRaWAN KR920 기본값
#define LBT_RSSI_DBM -65 // 이보다 강한 신호가 있으면 사용 중
#define LBT_SENSE_MS 6
#define LBT_BACKOFF_MIN_MS 10
#define LBT_BACKOFF_MAX_MS 30

// 채널이 비면 true. maxWaitMs가 지나도 사용 중이면 false (송신 금지).
// 반환 후 무선 칩은 절전 상태이므로 송신하지 않으면 Radio.Rx()를 다시 불러야 한다
inline bool waitForFreeChannel(uint32_t frequencyHz, uint32_t maxWaitMs) {
  uint32_t startMs = millis();
  while (!Radio.IsChannelFree(MODEM_LORA, frequencyHz, LBT_RSSI_DBM,
                              LBT_SENSE_MS)) {
    if (millis() - startMs >= maxWaitMs)
      return false;
    // 기다리던 기기들이 동시에 송신하지 않도록 무작위로 쉰다
    delay(random(LBT_BACKOFF_MIN_MS, LBT_BACKOFF_MAX_MS));
  }
  return true;
}
