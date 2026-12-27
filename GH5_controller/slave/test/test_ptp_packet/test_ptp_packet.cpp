// 실행 (slave/ 에서): c++ -std=c++11 -Isrc test/test_ptp_packet/test_ptp_packet.cpp -o /tmp/t && /tmp/t
#include "ptp_packet.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main() {
  uint8_t req[PTP_REQ_SIZE];
  ptpBuildRequest(req, PTP_OC_PANASONIC_MOVIE_REC, 5, PANASONIC_MOVIE_START);
  const uint8_t start[] = {16, 0, 0, 0, 1, 0, 0x0C, 0x94,
                           5,  0, 0, 0, 0x11, 0, 0, 0x07};
  assert(memcmp(req, start, sizeof(start)) == 0);

  ptpBuildRequest(req, PTP_OC_PANASONIC_AF_AE, 6, PANASONIC_AF_ONE_SHOT);
  const uint8_t autofocus[] = {16, 0, 0, 0, 1, 0, 0x05, 0x94,
                               6,  0, 0, 0, 0x24, 0, 0, 0x03};
  assert(memcmp(req, autofocus, sizeof(autofocus)) == 0);

  const uint8_t ok[] = {12, 0, 0, 0, 3, 0, 0x01, 0x20, 5, 0, 0, 0};
  assert(ptpParseResponse(ok, sizeof(ok), 5) == PTP_RC_OK);
  assert(ptpParseResponse(ok, sizeof(ok), 6) == 0);     // 이전 요청의 응답
  assert(ptpParseResponse(ok, sizeof(ok) - 1, 5) == 0); // 잘린 패킷
  assert(ptpParseResponse(ok, 0, 5) == 0);
  assert(ptpParseResponse(start, sizeof(start), 5) == 0); // 응답이 아님
  // F5.6 설정: 속성 코드, 값 크기 2, 값 56
  uint8_t data[PTP_SET_PROPERTY_MAX_SIZE];
  const uint8_t f56[] = {22, 0, 0, 0, 2, 0, 0x03, 0x94, 7, 0, 0,
                         0, 0x41, 0, 0, 0x02, 2, 0, 0, 0, 56, 0};
  assert(ptpBuildSetProperty(data, PTP_OC_PANASONIC_SET_PROPERTY, 7, PANASONIC_PROP_APERTURE, 56, 2) == 22);
  assert(memcmp(data, f56, sizeof(f56)) == 0);
  assert(ptpBuildSetProperty(data, PTP_OC_PANASONIC_SET_PROPERTY, 7, PANASONIC_PROP_ISO, 800, 4) == 24);

  // 값 읽기: 다른 속성(1바이트) 뒤의 ISO 800을 찾는다
  const uint8_t iso800[] = {33, 0, 0, 0, 2, 0, 0x02, 0x94, 9, 0, 0,
                            0,  0x22, 0, 0, 2, 1, 0, 0, 0, 7,
                            0x21, 0, 0, 2, 4, 0, 0, 0, 0x20, 3, 0, 0};
  uint32_t value = 0;
  assert(ptpParseProperty(iso800, 33, 9, PANASONIC_PROP_ISO, value));
  assert(value == 800);
  assert(!ptpParseProperty(iso800, 33, 8, PANASONIC_PROP_ISO, value));
  assert(!ptpParseProperty(iso800, 32, 9, PANASONIC_PROP_ISO, value));
  assert(!ptpParseProperty(iso800, 33, 9, PANASONIC_PROP_SHUTTER, value));
  assert(ptpParseResponse(iso800, 33, 9) == 0);
  uint8_t bad[33];
  memcpy(bad, iso800, 33);
  bad[25] = 200; // 패킷보다 큰 값 크기
  assert(!ptpParseProperty(bad, 33, 9, PANASONIC_PROP_ISO, value));

  assert(panasonicIso(0xFFFFFFFF) == CAMERA_ISO_AUTO);
  assert(panasonicIso(0xFFFFFFFD) == CAMERA_VALUE_UNKNOWN);
  assert(panasonicIso(0x10000064) == 100); // 확장 ISO
  assert(panasonicShutter(50000) == 50 && panasonicShutter(16000000) == 16000);
  assert(panasonicShutter(0x0FFFFFFF) == 0);              // AUTO
  assert(panasonicShutter(0x80000000u | 2000) == 0);      // 2초
  assert(panasonicAperture(28) == 28 && panasonicAperture(0xFFFE) == 0);
  assert(panasonicIsKelvinMode(0x8010) && panasonicIsKelvinMode(0x8013) &&
         !panasonicIsKelvinMode(0x8014));
  assert(panasonicWbMode(0x0002) == CAMERA_WB_AUTO && panasonicWbMode(0x8015) == CAMERA_WB_AUTO);
  assert(panasonicWbMode(0x0004) == CAMERA_WB_PRESET);
  assert(panasonicKelvin(5600) == 56 && panasonicKelvin(10000) == 100);
  assert(panasonicKelvin(0) == 0 && panasonicKelvin(5650) == 0 && panasonicKelvin(0xFFFF) == 0);
  assert(panasonicIsRecording(1) && !panasonicIsRecording(0));

  // 다시 연결할 실패와 카메라가 거부한 응답 구분
  assert(ptpIsLinkLost(0) && ptpIsLinkLost(PTP_RC_SESSION_NOT_OPEN));
  assert(!ptpIsLinkLost(PTP_RC_OK) && !ptpIsLinkLost(PTP_RC_DEVICE_BUSY) &&
         !ptpIsLinkLost(PTP_RC_GENERAL_ERROR) && !ptpIsLinkLost(0x2005));
  puts("ptp_packet: OK");
}
