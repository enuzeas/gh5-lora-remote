#pragma once
// PTP over USB 패킷 생성/해석 (하드웨어 의존성 없음)

#include <stddef.h>
#include "../../src/ack_packet.h"
#include <stdint.h>

#define PTP_REQ_SIZE 16 // 헤더 12 + 파라미터 1개
#define PTP_HEADER_SIZE 12
#define PTP_TYPE_COMMAND 1
#define PTP_TYPE_DATA 2
#define PTP_TYPE_RESPONSE 3

#define PTP_OC_OPEN_SESSION 0x1002
#define PTP_RC_OK 0x2001
#define PTP_RC_GENERAL_ERROR 0x2002
#define PTP_RC_SESSION_NOT_OPEN 0x2003
#define PTP_RC_DEVICE_BUSY 0x2019
#define PTP_RC_SESSION_ALREADY_OPEN 0x201E

// Panasonic 전용 (출처: libgphoto2 ptp.h, GH5 실기 검증된 s1lax/gh5-monitor)
#define PTP_OC_PANASONIC_OPEN_SESSION 0x9102
#define PANASONIC_SESSION_ID 0x00010001
#define PTP_OC_PANASONIC_GET_PROPERTY 0x9402
#define PTP_OC_PANASONIC_SET_PROPERTY 0x9403
#define PANASONIC_PROP_ISO 0x02000021      // 4바이트, ISO 값
#define PANASONIC_PROP_SHUTTER 0x02000031  // 4바이트, 1/N초 = N × 1000
#define PANASONIC_PROP_APERTURE 0x02000041 // 2바이트, F값 × 10
#define PANASONIC_PROP_WB_MODE 0x02000051  // 2바이트
#define PANASONIC_PROP_WB_KELVIN 0x02000052 // 2바이트, K
#define PANASONIC_WB_AUTO 0x0002
#define PANASONIC_WB_KELVIN_1 0x8010 // 색온도 설정 1~4 = 0x8010~0x8013
#define PANASONIC_WB_KELVIN_4 0x8013
#define PANASONIC_WB_AUTO_COOL 0x8014
#define PANASONIC_WB_AUTO_WARM 0x8015
#define PTP_OC_PANASONIC_SET_CAPTURE_TARGET 0x940B
#define PANASONIC_PROP_CAPTURE_TARGET 0x08000091 // 2바이트
#define PANASONIC_CAPTURE_TARGET_SD 0
#define PTP_OC_PANASONIC_GET_STATUS 0x9414
#define PANASONIC_PROP_REC_STATUS 0x12000013 // 2바이트
#define PTP_SET_PROPERTY_MAX_SIZE 24
#define PTP_OC_PANASONIC_MOVIE_REC 0x940C
#define PANASONIC_MOVIE_START 0x07000011
#define PANASONIC_MOVIE_STOP 0x07000012
#define PTP_OC_PANASONIC_AF_AE 0x9405
#define PANASONIC_AF_ONE_SHOT 0x03000024

inline void ptpPutLe(uint8_t *out, uint32_t value, uint8_t bytes) {
  for (uint8_t i = 0; i < bytes; i++)
    out[i] = (uint8_t)(value >> (8 * i));
}

inline uint32_t ptpGetLe(const uint8_t *in, uint8_t bytes) {
  uint32_t value = 0;
  for (uint8_t i = 0; i < bytes; i++)
    value |= (uint32_t)in[i] << (8 * i);
  return value;
}

inline void ptpBuildRequest(uint8_t out[PTP_REQ_SIZE], uint16_t opcode,
                            uint32_t transactionId, uint32_t param) {
  ptpPutLe(out, PTP_REQ_SIZE, 4);
  ptpPutLe(out + 4, PTP_TYPE_COMMAND, 2);
  ptpPutLe(out + 6, opcode, 2);
  ptpPutLe(out + 8, transactionId, 4);
  ptpPutLe(out + 12, param, 4);
}

// 속성 설정 데이터 패킷. 전체 크기 반환
inline uint8_t ptpBuildSetProperty(uint8_t out[PTP_SET_PROPERTY_MAX_SIZE],
                                   uint16_t opcode, uint32_t transactionId,
                                   uint32_t property, uint32_t value,
                                   uint8_t valueSize) {
  uint8_t size = PTP_HEADER_SIZE + 8 + valueSize;
  ptpPutLe(out, size, 4);
  ptpPutLe(out + 4, PTP_TYPE_DATA, 2);
  ptpPutLe(out + 6, opcode, 2);
  ptpPutLe(out + 8, transactionId, 4);
  ptpPutLe(out + 12, property, 4);
  ptpPutLe(out + 16, valueSize, 4);
  ptpPutLe(out + 20, value, valueSize);
  return size;
}

// 해당 요청의 응답이면 응답 코드, 아니면 0
inline uint16_t ptpParseResponse(const uint8_t *in, size_t len,
                                 uint32_t transactionId) {
  if (len < PTP_HEADER_SIZE || ptpGetLe(in, 4) != len)
    return 0;
  if (ptpGetLe(in + 4, 2) != PTP_TYPE_RESPONSE ||
      ptpGetLe(in + 8, 4) != transactionId)
    return 0;
  return (uint16_t)ptpGetLe(in + 6, 2);
}

// 다시 연결해야 풀리는 실패인지 (0 = USB 전송 실패 또는 무응답).
// 카메라가 명령을 거부한 것은 연결 문제가 아니므로 제외한다
inline bool ptpIsLinkLost(uint16_t code) {
  return code == 0 || code == PTP_RC_SESSION_NOT_OPEN;
}

// 데이터 패킷에서 속성 값을 찾는다. 데이터 = [속성 코드(4) | 크기(4) | 값] 반복
inline bool ptpParseProperty(const uint8_t *in, size_t len,
                             uint32_t transactionId, uint32_t property,
                             uint32_t &value) {
  if (len < PTP_HEADER_SIZE || ptpGetLe(in, 4) != len ||
      ptpGetLe(in + 4, 2) != PTP_TYPE_DATA ||
      ptpGetLe(in + 8, 4) != transactionId)
    return false;

  size_t at = PTP_HEADER_SIZE;
  while (len - at >= 8) {
    uint32_t code = ptpGetLe(in + at, 4);
    uint32_t size = ptpGetLe(in + at + 4, 4);
    at += 8;
    if (size > len - at)
      return false;
    if (code == property) {
      if (size != 2 && size != 4)
        return false;
      value = ptpGetLe(in + at, (uint8_t)size);
      return true;
    }
    at += size;
  }
  return false;
}

// --- GH5 원시 값 → 응답 패킷 값 (표현할 수 없으면 CAMERA_VALUE_UNKNOWN) ---
inline uint16_t panasonicIso(uint32_t raw) {
  if (raw >= 0xFFFFFFFE) // AUTO, i-ISO
    return CAMERA_ISO_AUTO;
  uint32_t iso = raw & 0x0FFFFFFF; // 상위 비트는 확장 ISO 표시
  return iso < CAMERA_ISO_AUTO ? (uint16_t)iso : CAMERA_VALUE_UNKNOWN;
}

inline uint16_t panasonicShutter(uint32_t raw) {
  uint32_t denominator = raw / 1000;
  return raw % 1000 == 0 && denominator <= 0xFFFF ? (uint16_t)denominator
                                                  : CAMERA_VALUE_UNKNOWN;
}

// 응답 패킷에서 1바이트를 쓰므로 F25.5까지만 표현한다
inline uint16_t panasonicAperture(uint32_t raw) {
  return raw <= 0xFF ? (uint16_t)raw : CAMERA_VALUE_UNKNOWN;
}

inline bool panasonicIsKelvinMode(uint32_t mode) {
  return mode >= PANASONIC_WB_KELVIN_1 && mode <= PANASONIC_WB_KELVIN_4;
}

// 색온도 설정이 아닌 화이트밸런스
inline uint8_t panasonicWbMode(uint32_t mode) {
  bool isAuto = mode == PANASONIC_WB_AUTO || mode == PANASONIC_WB_AUTO_COOL ||
                mode == PANASONIC_WB_AUTO_WARM;
  return isAuto ? CAMERA_WB_AUTO : CAMERA_WB_PRESET;
}

inline uint8_t panasonicKelvin(uint32_t raw) {
  return raw % 100 == 0 && raw >= 2500 && raw <= 10000 ? (uint8_t)(raw / 100)
                                                       : CAMERA_VALUE_UNKNOWN;
}

#define PANASONIC_REC_STATUS_MAX 11 // 이보다 크면 유효한 상태가 아님

inline bool panasonicIsRecording(uint32_t raw) {
  return raw == 1 || raw == 2 || raw == 9;
}
