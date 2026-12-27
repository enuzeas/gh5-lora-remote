// 실행 (GH5_controller/ 에서): c++ -std=c++11 -Isrc test/test_ack_packet/test_ack_packet.cpp -o /tmp/t && /tmp/t
#include "ack_packet.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

int main() {
  uint8_t pkt[ACK_PKT_SIZE];
  ackBuild(pkt, 3, 200, {true, true, true, 12800, 16000, 28, 56});

  CameraStatus got = {};
  assert(ackParse(pkt, sizeof(pkt), 3, got));
  assert(got.isConnected && got.isRecording && got.isRecVerified);
  assert(got.iso == 12800 && got.shutter == 16000 && got.aperture == 28 && got.whiteBalance == 56);

  assert(!ackParse(pkt, sizeof(pkt), 4, got));     // 다른 슬레이브
  assert(!ackParse(pkt, sizeof(pkt) - 1, 3, got)); // 잘린 패킷
  pkt[5] ^= 1;
  assert(!ackParse(pkt, sizeof(pkt), 3, got)); // 손상

  ackBuild(pkt, 1, 0, {false, false, false, CAMERA_ISO_AUTO, 0, 0, 0});
  assert(ackParse(pkt, sizeof(pkt), 1, got));
  assert(!got.isConnected && !got.isRecording && !got.isRecVerified && got.iso == CAMERA_ISO_AUTO);
  puts("ack_packet: OK");
}
