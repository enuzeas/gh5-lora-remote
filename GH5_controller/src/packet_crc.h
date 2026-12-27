#pragma once
// ============================================================
// 패킷 검사 값 + 세트 고유 번호 — 마스터/슬레이브 공용 (하드웨어 의존성 없음)
// CRC-16을 NET_ID에서 시작하므로 길이가 같고 번호가 다른 세트의 패킷은
// 항상 검사에서 걸러진다. 혼선 방지용이며 암호화나 인증은 아니다.
// ============================================================

#include <stddef.h>
#include <stdint.h>

// 한 세트의 마스터와 슬레이브는 모두 같아야 한다.
// 두 번째 세트는 양쪽 platformio.ini에 같은 -D NET_ID=0xNNNN을 넣는다
#ifndef NET_ID
#define NET_ID 0x6B2D
#endif

#define PKT_CRC_SIZE 2

inline uint16_t packetCrc(const uint8_t *data, size_t len, uint16_t netId) {
  uint16_t crc = netId;
  for (size_t i = 0; i < len; i++) {
    crc ^= (uint16_t)(data[i] << 8);
    for (uint8_t bit = 0; bit < 8; bit++)
      crc = crc & 0x8000 ? (uint16_t)(crc << 1 ^ 0x1021) : (uint16_t)(crc << 1);
  }
  return crc;
}

// 패킷 끝 2바이트에 검사 값을 쓴다. size = 검사 값을 포함한 전체 크기
inline void packetSeal(uint8_t *pkt, size_t size, uint16_t netId = NET_ID) {
  uint16_t crc = packetCrc(pkt, size - PKT_CRC_SIZE, netId);
  pkt[size - 2] = (uint8_t)crc;
  pkt[size - 1] = (uint8_t)(crc >> 8);
}

inline bool packetIsValid(const uint8_t *pkt, size_t size,
                          uint16_t netId = NET_ID) {
  if (size <= PKT_CRC_SIZE)
    return false;
  return packetCrc(pkt, size - PKT_CRC_SIZE, netId) ==
         (uint16_t)(pkt[size - 2] | pkt[size - 1] << 8);
}
