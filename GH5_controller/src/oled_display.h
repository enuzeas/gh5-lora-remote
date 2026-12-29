#pragma once
// ============================================================
// OLED 디스플레이 모듈 (마스터)
// 8분할 그리드 + 커서 + REC/STBY/LOST 표시
// ============================================================

#include "config.h"
#include "exposure.h"
#include "heltec.h"
#include "slave_manager.h"

extern SSD1306Wire screen;

void initDisplay();
void renderGrid(uint8_t cursorPos); // 0=ALL, 1~8=개별
void noteAutofocusSent();
void renderExposure(uint8_t target, ExposureParam selected);
void renderWifi(bool hasFailed); // 휴대폰 상태 화면 접속 정보
