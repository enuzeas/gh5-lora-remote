// 실행 (GH5_controller/ 에서): c++ -std=c++11 -Isrc test/test_packet_crc/test_packet_crc.cpp -o /tmp/t && /tmp/t
#include "packet_crc.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

int main() {
  // 알려진 값: CRC-16/CCITT-FALSE("123456789") = 0x29B1
  const uint8_t known[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  assert(packetCrc(known, sizeof(known), 0xFFFF) == 0x29B1);

  uint8_t pkt[6] = {0xAA, 0x01, 0x00, 7};
  packetSeal(pkt, sizeof(pkt), 0x1234);
  assert(packetIsValid(pkt, sizeof(pkt), 0x1234));

  // 다른 모든 세트 번호는 거부한다
  for (uint32_t id = 0; id <= 0xFFFF; id++)
    assert(packetIsValid(pkt, sizeof(pkt), (uint16_t)id) == (id == 0x1234));

  // 한 비트만 바뀌어도 거부한다
  for (size_t bit = 0; bit < sizeof(pkt) * 8; bit++) {
    pkt[bit / 8] ^= 1 << (bit % 8);
    assert(!packetIsValid(pkt, sizeof(pkt), 0x1234));
    pkt[bit / 8] ^= 1 << (bit % 8);
  }
  assert(!packetIsValid(pkt, 0, 0x1234) && !packetIsValid(pkt, 2, 0x1234));
  puts("packet_crc: OK");
}
