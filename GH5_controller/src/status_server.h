#pragma once
// ============================================================
// 휴대폰 상태 화면 (보기 전용)
// 조종기가 직접 Wi-Fi를 만들고 상태만 내보낸다. 명령을 받는 주소는 두지 않는다
// ============================================================

#include "event_log.h"

#define STATUS_URL "192.168.4.1" // softAP 기본 주소

bool startStatusServer();
void stopStatusServer();
bool isStatusServerOn();
void publishStatus(const EventLog &log); // loop()에서 호출. 휴대폰에 보낼 값을 갱신
const char *statusWifiName();
const char *statusWifiPassword();
