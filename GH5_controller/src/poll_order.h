#pragma once
// ============================================================
// 폴링 순서 (하드웨어 의존성 없음)
// 응답하는 슬레이브를 모두 호출한 뒤 꺼진 슬레이브는 한 대씩만 확인한다.
// 2~3대만 켜도 갱신이 빠르고, 나중에 켠 슬레이브도 자동으로 잡힌다.
// ============================================================

#include <stdint.h>

#define POLL_SLAVE_COUNT 8

struct PollOrder {
  uint8_t next;      // 이번 순회에서 다음에 볼 번호 (0-indexed)
  uint8_t nextProbe; // 다음에 확인할 꺼진 슬레이브 후보
};

// onlineMask: bit i = 슬레이브 (i+1)이 응답 중. 호출할 0-indexed 번호 반환
inline uint8_t nextPollIndex(PollOrder &order, uint8_t onlineMask) {
  while (order.next < POLL_SLAVE_COUNT) {
    uint8_t idx = order.next++;
    if (onlineMask & (1u << idx))
      return idx;
  }
  order.next = 0;

  for (uint8_t i = 0; i < POLL_SLAVE_COUNT; i++) {
    uint8_t idx = order.nextProbe;
    order.nextProbe = (order.nextProbe + 1) % POLL_SLAVE_COUNT;
    if (!(onlineMask & (1u << idx)))
      return idx;
  }
  return order.next++; // 8대 모두 응답 중: 바로 1번부터 다시
}
