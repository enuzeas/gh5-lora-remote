#pragma once
// ============================================================
// LoRa 통신 모듈 (마스터)
// 전체/개별 명령 TX + ACK RX
// ============================================================

#include "ack_packet.h"
#include "config.h"

struct AckData {
  bool received;
  int16_t rssi; // 마스터가 수신한 ACK의 신호 세기
  CameraStatus camera;
};

bool initLoRa();
void recoverRadioIfStuck(); // loop()에서 호출. 송수신이 오래 멈추면 LoRa 재초기화
// 채널이 계속 사용 중이라 한 번도 보내지 못하면 false
bool sendCommand(uint8_t cmd, uint8_t targetId, uint32_t value = 0);
bool isChannelBusy(); // 최근에 채널이 막혀 송신하지 못함
AckData waitForAck(uint8_t expectedSlaveId, uint32_t timeoutMs);
uint8_t getSeqNum();
