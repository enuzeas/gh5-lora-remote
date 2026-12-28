#pragma once
// ============================================================
// 6-버튼 입력 모듈 (REC / STOP / SEL / MODE / + / -)
// 별도 태스크에서 스캔해 무선 송수신 중에도 입력을 놓치지 않는다
// ============================================================

#include "config.h"

enum ButtonEvent {
  BTN_NONE,
  BTN_REC_SHORT,  // 개별 REC (선택된 카메라)
  BTN_REC_LONG,   // 전체 ALL_REC
  BTN_STOP_SHORT, // 개별 STOP
  BTN_STOP_LONG,  // 전체 ALL_STOP
  BTN_SEL_PRESS,  // 커서 순환
  BTN_SEL_LONG,   // 휴대폰 상태 화면(Wi-Fi) 켜기/끄기
  BTN_MODE_PRESS, // 노출 항목 순환
  BTN_MODE_LONG,  // 선택한 대상 AF 1회
  BTN_PLUS_PRESS,
  BTN_MINUS_PRESS
};

void initButtons();
ButtonEvent nextButtonEvent(); // 대기 중인 입력이 없으면 BTN_NONE
void advanceCursor();
uint8_t getCursorPos(); // 0=ALL, 1~8=개별 카메라
uint8_t getTargetId();  // 패킷용 target_id
