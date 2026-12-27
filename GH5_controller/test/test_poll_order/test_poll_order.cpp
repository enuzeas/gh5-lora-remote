// 실행 (GH5_controller/ 에서): c++ -std=c++11 -Isrc test/test_poll_order/test_poll_order.cpp -o /tmp/t && /tmp/t
#include "poll_order.h"
#undef NDEBUG
#include <assert.h>
#include <stdio.h>

static void expect(uint8_t mask, const uint8_t *want, int count) {
  PollOrder order = {0, 0};
  for (int i = 0; i < count; i++)
    assert(nextPollIndex(order, mask) == want[i]);
}

int main() {
  const uint8_t none[] = {0, 1, 2, 3, 4, 5, 6, 7, 0};
  expect(0x00, none, 9);

  // 1~3번만 켜짐: 1,2,3 다음에 꺼진 한 대씩
  const uint8_t three[] = {0, 1, 2, 3, 0, 1, 2, 4, 0, 1, 2, 5};
  expect(0x07, three, 12);

  const uint8_t all[] = {0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7, 0};
  expect(0xFF, all, 17);

  // 도중에 켜진 슬레이브도 다음 순회부터 포함
  PollOrder order = {0, 0};
  assert(nextPollIndex(order, 0x01) == 0);
  assert(nextPollIndex(order, 0x01) == 1);
  assert(nextPollIndex(order, 0x03) == 0);
  assert(nextPollIndex(order, 0x03) == 1);
  puts("poll_order: OK");
}
