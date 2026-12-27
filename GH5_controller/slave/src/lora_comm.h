#pragma once
// ============================================================
// LoRa 통신 모듈 (슬레이브)
// 명령 수신 (target_id 필터) + ACK 응답
// ============================================================

#include "../../src/ack_packet.h"
#include "config.h"

// 수신된 명령 데이터
struct CmdData {
  bool received;
  uint8_t cmd;      // CMD_REC, CMD_STOP, CMD_POLL, CMD_SET_*
  uint8_t targetId; // 0x00=ALL, 0x01~0x08=개별
  uint8_t seqNum;
  int16_t rssi; // Received packet RSSI
  uint32_t value; // CMD_SET_* 전용
};

bool initLoRaSlave();
CmdData receiveCommand(uint32_t timeoutMs);
void sendAck(uint8_t seqNum, const CameraStatus &status);
