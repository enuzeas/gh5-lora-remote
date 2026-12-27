#pragma once
// Radio.Init()은 타이머 객체를 초기화한다. 동작 중인 타이머를 덮어쓰지 않도록
// 다시 초기화하기 전에 멈춘다. LoRaWan_APP.h를 먼저 포함해야 한다.
extern "C" {
extern TimerEvent_t TxTimeoutTimer; // radio.c
extern TimerEvent_t RxTimeoutTimer;
}

inline void stopRadioTimers() {
  TimerStop(&TxTimeoutTimer);
  TimerStop(&RxTimeoutTimer);
}
