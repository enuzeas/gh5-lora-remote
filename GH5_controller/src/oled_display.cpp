// ============================================================
// OLED 디스플레이 모듈 — 구현
// Heltec V3 내장 SSD1306 128×64
// ============================================================

#include "oled_display.h"
#include "battery.h"
#include "camera_state.h"
#include "heltec.h"
#include "lora_comm.h"
#include "status_server.h"

// Use the manual screen object instead of Heltec.display to avoid hangs
#define oled screen

static bool blinkState = false;
static uint32_t lastBlinkMs = 0;
static bool hasSentAutofocus = false;
static uint32_t lastAutofocusMs = 0;

void initDisplay() {
  // Heltec.begin()에서 이미 초기화됨
  oled.flipScreenVertically();
  oled.setFont(ArialMT_Plain_10);

  oled.clear();
  oled.setTextAlignment(TEXT_ALIGN_CENTER);
  oled.drawString(64, 20, "GH5 Controller");
  oled.drawString(64, 36, "Initializing...");
  oled.display();

  Serial.println("[OLED] UI Layout Ready");
}

// --- 알림 상자 (화면 가운데에 덧그림) ---
static void renderNotice(const String &text) {
  oled.setColor(BLACK);
  oled.fillRect(30, 22, 68, 20);
  oled.setColor(WHITE);
  oled.drawRect(31, 23, 66, 18);
  oled.setFont(ArialMT_Plain_10);
  oled.setTextAlignment(TEXT_ALIGN_CENTER);
  oled.drawString(64, 25, text);
}

// 전송했다는 뜻이다. 초점이 맞았는지는 알 수 없다
void noteAutofocusSent() {
  hasSentAutofocus = true;
  lastAutofocusMs = millis();
}

// --- 무선 상태 알림. 표시했으면 true ---
static bool renderCommandNotice() {
  if (isChannelBusy()) {
    renderNotice("RF BUSY");
    return true;
  }
  if (hasSentAutofocus && millis() - lastAutofocusMs < AF_VIEW_MS) {
    renderNotice("AF SENT");
    return true;
  }
  return false;
}

// --- 조종기 배터리 부족 경고를 지금 보일지 ---
static bool isBatteryWarningVisible() {
  if (!isBatteryLow() || millis() % BATTERY_WARN_CYCLE_MS >= BATTERY_WARN_VIEW_MS)
    return false;
  for (uint8_t i = 0; i < NUM_SLAVES; i++)
    if (getSlave(i)->recWatch.isAlert)
      return false; // 녹화 중단 경고를 가리지 않는다
  return true;
}

// --- 개별 셀 렌더링 ---
static void renderCell(uint8_t col, uint8_t row, SlaveInfo *s, bool hasCursor,
                       bool isAllMode) {
  int16_t x = col * CELL_W;
  int16_t y = row * CELL_H;

  // 셀 배경
  oled.setColor(BLACK);
  oled.fillRect(x + 1, y + 1, CELL_W - 2, CELL_H - 2);
  oled.setColor(WHITE);

  // 테두리
  if (hasCursor) {
    // 선택된 셀: 굵은 테두리 (이중선)
    oled.drawRect(x, y, CELL_W, CELL_H);
    oled.drawRect(x + 1, y + 1, CELL_W - 2, CELL_H - 2);
  } else if (isAllMode) {
    // ALL 모드: 점선 테두리 (간격 2px)
    for (int16_t i = x; i < x + CELL_W; i += 4) {
      oled.setPixel(i, y);
      oled.setPixel(i, y + CELL_H - 1);
    }
    for (int16_t j = y; j < y + CELL_H; j += 4) {
      oled.setPixel(x, j);
      oled.setPixel(x + CELL_W - 1, j);
    }
  } else {
    // 일반: 얇은 테두리
    oled.drawRect(x, y, CELL_W, CELL_H);
  }

  oled.setTextAlignment(TEXT_ALIGN_CENTER);
  int16_t cx = x + CELL_W / 2;

  const CameraState state = cameraState(*s);

  // --- 사용하지 않는 채널 ---
  if (state == CAM_UNUSED) {
    oled.drawString(cx, y + 1, "C" + String(s->id));
    oled.drawString(cx, y + 12, "--");
    return;
  }

  // --- LOST 상태 ---
  if (state == CAM_LOST) {
    if (blinkState) {
      // 반전 배경
      oled.setColor(WHITE);
      oled.fillRect(x + 2, y + 2, CELL_W - 4, CELL_H - 4);
      oled.setColor(BLACK);

      // 카메라 번호
      char idStr[4];
      snprintf(idStr, sizeof(idStr), "C%d", s->id);
      oled.drawString(cx, y + 2, idStr);

      oled.drawString(cx, y + 14, "LOST");
      oled.setColor(WHITE);
    }
    // blinkState == false → 빈 셀 (깜빡임 OFF)
    return;
  }

  // --- 녹화 중단 경고 (STOP!) / 녹화 중 USB 끊김 (USB?) ---
  if (state == CAM_STOPPED || state == CAM_USB_LOST) {
    if (blinkState) {
      oled.fillRect(x, y, CELL_W, CELL_H); // STOP!이 칸 폭에 꽉 찬다
      oled.setColor(BLACK);
    }
    oled.drawString(cx, y + 2, "C" + String(s->id));
    oled.drawString(cx, y + 14, state == CAM_STOPPED ? "STOP!" : "USB?");
    oled.setColor(WHITE);
    return;
  }

  // --- 카메라 번호 + 상태 ---
  char idStr[4];
  snprintf(idStr, sizeof(idStr), "C%d", s->id);

  if (state == CAM_REC_UNKNOWN) {
    // GH5가 녹화 상태를 알려주지 않음
    oled.drawString(cx, y + 1, idStr);
    oled.drawString(cx, y + 10, "REC?");
  } else if (state == CAM_RECORDING) {
    // REC 상태: 반전 + ●REC
    oled.setColor(WHITE);
    oled.fillRect(x + 2, y + 2, CELL_W - 4, 10);
    oled.setColor(BLACK);
    oled.drawString(cx, y + 1, idStr);
    oled.setColor(WHITE);

    // ●REC 표시
    oled.fillCircle(x + 6, y + 15, 2);
    oled.setFont(ArialMT_Plain_10);
    oled.drawString(cx + 4, y + 10, "REC");
  } else {
    // STBY 상태 (USB? = 슬레이브는 응답하지만 GH5가 연결되지 않음)
    oled.drawString(cx, y + 1, idStr);
    oled.drawString(cx, y + 10, state == CAM_STANDBY ? "STBY" : "USB?");
  }

  // RSSI 값 (맨 아래)
  char rssiStr[8];
  snprintf(rssiStr, sizeof(rssiStr), "%ddB", s->rssi);
  oled.setFont(ArialMT_Plain_10);
  oled.drawString(cx, y + 19, rssiStr);
}

// --- 전체 그리드 렌더링 ---
void renderGrid(uint8_t cursorPos) {
  // 깜빡임 토글
  uint32_t now = millis();
  if ((now - lastBlinkMs) >= BLINK_INTERVAL_MS) {
    blinkState = !blinkState;
    lastBlinkMs = now;
  }

  oled.clear();

  bool isAllMode = (cursorPos == SEL_ALL);

  for (uint8_t i = 0; i < NUM_SLAVES; i++) {
    uint8_t col = i % GRID_COLS;
    uint8_t row = i / GRID_COLS;
    SlaveInfo *s = getSlave(i);
    if (!s)
      continue;

    bool hasCursor = false;
    if (isAllMode) {
      hasCursor = false; // ALL 모드에서는 점선
    } else {
      hasCursor = ((cursorPos - 1) == i); // 커서 위치 (1-indexed)
    }

    renderCell(col, row, s, hasCursor, isAllMode);
  }

  if (!renderCommandNotice() && isBatteryWarningVisible())
    renderNotice("BAT " + String(batteryPercent()) + "%");
  oled.display();
}

// --- 노출 설정 화면 ---
// 괄호 = GH5에서 확인되지 않은 값
void renderExposure(uint8_t target, ExposureParam selected) {
  static const char *const NAMES[EXP_COUNT] = {"ISO", "SHUTTER", "IRIS",
                                                "WB"};

  oled.clear();
  oled.setColor(WHITE);
  oled.setFont(ArialMT_Plain_10);
  oled.setTextAlignment(TEXT_ALIGN_LEFT);
  oled.drawString(2, 0, target == SEL_ALL ? "TARGET: ALL"
                                          : "TARGET: C" + String(target));
  if (batteryPercent() != BATTERY_UNKNOWN) {
    oled.setTextAlignment(TEXT_ALIGN_RIGHT);
    oled.drawString(OLED_WIDTH - 2, 0, "BAT " + String(batteryPercent()) + "%");
  }

  for (uint8_t i = 0; i < EXP_COUNT; i++) {
    ExposureParam param = (ExposureParam)i;
    int16_t y = 12 + i * 13; // 4줄이 화면 아래 끝까지 찬다
    if (param == selected) {
      oled.fillRect(0, y, OLED_WIDTH, 13);
      oled.setColor(BLACK);
    }

    char label[12];
    exposureLabel(target, param, label, sizeof(label));
    char text[16];
    snprintf(text, sizeof(text),
             isExposureConfirmed(target, param) ? "%s" : "(%s)", label);

    oled.setTextAlignment(TEXT_ALIGN_LEFT);
    oled.drawString(4, y, NAMES[i]);
    oled.setTextAlignment(TEXT_ALIGN_RIGHT);
    oled.drawString(OLED_WIDTH - 4, y, text);
    oled.setColor(WHITE);
  }
  renderCommandNotice();
  oled.display();
}

// --- 휴대폰 상태 화면 접속 정보 ---
void renderWifi(bool hasFailed) {
  oled.clear();
  oled.setColor(WHITE);
  oled.setFont(ArialMT_Plain_10);
  oled.setTextAlignment(TEXT_ALIGN_LEFT);
  if (isStatusServerOn()) {
    oled.drawString(2, 0, "PHONE VIEW: ON");
    oled.drawString(2, 16, "WiFi  " + String(statusWifiName()));
    oled.drawString(2, 32, "PW  " + String(statusWifiPassword()));
    oled.drawString(2, 48, "http://" STATUS_URL);
  } else {
    oled.drawString(2, 0, hasFailed ? "PHONE VIEW: FAILED" : "PHONE VIEW: OFF");
  }
  renderCommandNotice();
  oled.display();
}
