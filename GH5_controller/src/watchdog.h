#pragma once
// ============================================================
// 멈춤 감시 — 마스터/슬레이브 공용
// 등록한 태스크가 제한 시간 동안 feedWatchdog()을 부르지 않으면 재부팅한다
// ============================================================

#include <Arduino.h>
#include <esp_system.h>
#include <esp_task_wdt.h>

// 가장 오래 걸리는 정상 동작(명령 2개 연속 전송 약 4초)보다 길게 잡는다
#define WATCHDOG_TIMEOUT_S 10

inline const char *resetReasonName() {
  switch (esp_reset_reason()) {
  case ESP_RST_POWERON:
    return "POWER ON";
  case ESP_RST_BROWNOUT:
    return "BROWNOUT (low voltage)";
  case ESP_RST_TASK_WDT:
  case ESP_RST_INT_WDT:
  case ESP_RST_WDT:
    return "WATCHDOG (program stuck)";
  case ESP_RST_PANIC:
    return "CRASH";
  case ESP_RST_SW:
    return "SOFTWARE RESTART";
  default:
    return "OTHER";
  }
}

// 호출한 태스크를 감시 대상에 넣는다
inline void watchThisTask() { ESP_ERROR_CHECK(esp_task_wdt_add(nullptr)); }
inline void feedWatchdog() { esp_task_wdt_reset(); }

// setup()에서 한 번 호출
inline void beginWatchdog() {
  Serial.printf("[BOOT] Reset reason: %s\n", resetReasonName());
  ESP_ERROR_CHECK(esp_task_wdt_init(WATCHDOG_TIMEOUT_S, true));
  watchThisTask();
}
