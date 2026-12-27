#pragma once
// ============================================================
// 응답(ACK) 패킷 — 마스터/슬레이브 공용 (하드웨어 의존성 없음)
// 55 | ID | SEQ | FLAGS | ISO(2) | SHUTTER(2) | APERTURE(1) | WB(1) | CRC(2)
// ============================================================

#include "packet_crc.h"
#include <stddef.h>
#include <stdint.h>

#define PKT_HEADER_ACK 0x55
#define ACK_PKT_SIZE 12 // SF9에서 약 170ms (더 늘리면 전송 시간이 길어진다)
#define ACK_FLAG_REC 0x01
#define ACK_FLAG_USB 0x02
#define ACK_FLAG_REC_VERIFIED 0x04

#define CAMERA_VALUE_UNKNOWN 0
#define CAMERA_ISO_AUTO 0xFFFF
#define CAMERA_WB_AUTO 1   // 자동 화이트밸런스
#define CAMERA_WB_PRESET 2 // 태양광 등 색온도 숫자가 없는 설정

// GH5에서 읽은 상태
struct CameraStatus {
  bool isConnected; // USB 세션 연결됨
  bool isRecording;
  bool isRecVerified; // 녹화 상태를 GH5에서 읽음 (아니면 마지막 명령 기준)
  uint16_t iso;      // ISO 값 또는 CAMERA_ISO_AUTO
  uint16_t shutter;  // 1/N초의 N
  uint8_t aperture;  // F값 × 10
  uint8_t whiteBalance; // 색온도 K ÷ 100 또는 CAMERA_WB_*
};

inline void ackBuild(uint8_t out[ACK_PKT_SIZE], uint8_t slaveId, uint8_t seqNum,
                     const CameraStatus &status) {
  const uint16_t values[] = {status.iso, status.shutter};
  out[0] = PKT_HEADER_ACK;
  out[1] = slaveId;
  out[2] = seqNum;
  out[3] = (status.isRecording ? ACK_FLAG_REC : 0) |
           (status.isConnected ? ACK_FLAG_USB : 0) |
           (status.isRecVerified ? ACK_FLAG_REC_VERIFIED : 0);
  for (uint8_t i = 0; i < 2; i++) {
    out[4 + i * 2] = (uint8_t)values[i];
    out[5 + i * 2] = (uint8_t)(values[i] >> 8);
  }
  out[8] = status.aperture;
  out[9] = status.whiteBalance;
  packetSeal(out, ACK_PKT_SIZE);
}

// 해당 슬레이브의 정상 패킷이면 true
inline bool ackParse(const uint8_t *in, size_t len, uint8_t slaveId,
                     CameraStatus &status) {
  if (len != ACK_PKT_SIZE || in[0] != PKT_HEADER_ACK || in[1] != slaveId ||
      !packetIsValid(in, len))
    return false;
  status.isRecording = in[3] & ACK_FLAG_REC;
  status.isConnected = in[3] & ACK_FLAG_USB;
  status.isRecVerified = in[3] & ACK_FLAG_REC_VERIFIED;
  status.iso = (uint16_t)(in[4] | in[5] << 8);
  status.shutter = (uint16_t)(in[6] | in[7] << 8);
  status.aperture = in[8];
  status.whiteBalance = in[9];
  return true;
}
