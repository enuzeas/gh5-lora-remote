// 실행 (GH5_controller/ 에서): c++ -std=c++11 -Isrc test/test_channel_sense/test_channel_sense.cpp -o /tmp/t && /tmp/t
#undef NDEBUG
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

// 하드웨어 대역: 가짜 시계와 busyUntilMs까지 점유된 채널
static uint32_t nowMs = 0, busyUntilMs = 0;
static uint32_t millis() { return nowMs; }
static void delay(uint32_t ms) { nowMs += ms; }
static long random(long low, long) { return low; }
enum { MODEM_LORA = 1 };
static struct {
  bool IsChannelFree(int, uint32_t, int, uint32_t senseMs) {
    nowMs += senseMs;
    return nowMs >= busyUntilMs;
  }
} Radio;

#include "channel_sense.h"

int main() {
  // 비어 있으면 바로 통과
  assert(waitForFreeChannel(922900000, 60) && nowMs == LBT_SENSE_MS);

  // 잠깐 점유되면 기다렸다가 통과
  busyUntilMs = nowMs + 50;
  assert(waitForFreeChannel(922900000, 1000) && nowMs >= busyUntilMs);

  // 계속 점유되면 제한 시간 부근에서 포기
  nowMs = 1000;
  busyUntilMs = 1000000;
  assert(!waitForFreeChannel(922900000, 60));
  assert(nowMs - 1000 >= 60 &&
         nowMs - 1000 <= 60 + LBT_BACKOFF_MAX_MS + LBT_SENSE_MS);
  puts("channel_sense: OK");
}
