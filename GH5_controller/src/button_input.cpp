// ============================================================
// 6-버튼 입력 모듈 — 구현
// ============================================================

#include "button_input.h"
#include "slave_manager.h"
#include "watchdog.h"

#define SCAN_INTERVAL_MS 10
#define EVENT_QUEUE_SIZE 16

// --- 내부 상태 ---
struct ButtonState {
  uint8_t pin;
  bool lastReading;
  bool pressed;
  uint32_t lastDebounceMs;
  uint32_t pressStartMs;
  bool handled; // 길게 누름 처리 완료 플래그
};

static ButtonState btnRec;
static ButtonState btnStop;
static ButtonState btnSel;
static ButtonState btnMode;
static ButtonState btnPlus;
static ButtonState btnMinus;
static QueueHandle_t eventQueue = nullptr;
static uint8_t cursorPos = SEL_ALL; // 기본: ALL

// --- 개별 버튼 디바운스 + 상태 업데이트 ---
static bool updateButton(ButtonState &btn) {
  bool reading = digitalRead(btn.pin);

  if (reading != btn.lastReading) {
    btn.lastDebounceMs = millis();
  }
  btn.lastReading = reading;

  if ((millis() - btn.lastDebounceMs) > DEBOUNCE_MS) {
    bool isPressed = !reading; // LOW = 눌림 (풀업)

    if (isPressed && !btn.pressed) {
      // 새로 눌림
      btn.pressed = true;
      btn.pressStartMs = millis();
      btn.handled = false;
    } else if (!isPressed && btn.pressed) {
      // 놓음
      btn.pressed = false;
    }
  }
  return btn.pressed;
}

// 눌렀다 놓으면 한 번만 true
static bool isReleased(ButtonState &btn) {
  if (btn.pressed || btn.handled || btn.pressStartMs == 0)
    return false;
  btn.handled = true;
  return true;
}

// 길게 누름은 누르고 있는 동안, 짧게 누름은 놓을 때 한 번만 발생한다
static ButtonEvent scanShortLong(ButtonState &btn, ButtonEvent shortEvent,
                                 ButtonEvent longEvent) {
  if (btn.handled || btn.pressStartMs == 0)
    return BTN_NONE;
  bool isLong = millis() - btn.pressStartMs >= LONG_PRESS_MS;
  if (btn.pressed && !isLong)
    return BTN_NONE;
  btn.handled = true;
  if (btn.pressed)
    return longEvent;
  return isLong ? BTN_NONE : shortEvent;
}

// --- 메인 스캔 ---
static ButtonEvent scanButtons() {
  updateButton(btnRec);
  updateButton(btnStop);
  updateButton(btnSel);
  updateButton(btnMode);
  updateButton(btnPlus);
  updateButton(btnMinus);

  ButtonEvent evt = scanShortLong(btnRec, BTN_REC_SHORT, BTN_REC_LONG);
  if (evt == BTN_NONE)
    evt = scanShortLong(btnStop, BTN_STOP_SHORT, BTN_STOP_LONG);
  if (evt == BTN_NONE)
    evt = scanShortLong(btnMode, BTN_MODE_PRESS, BTN_MODE_LONG);
  if (evt == BTN_NONE)
    evt = scanShortLong(btnSel, BTN_SEL_PRESS, BTN_SEL_LONG);
  if (evt != BTN_NONE)
    return evt;

  // --- 짧게만 쓰는 버튼 ---
  if (isReleased(btnPlus))
    return BTN_PLUS_PRESS;
  if (isReleased(btnMinus))
    return BTN_MINUS_PRESS;

  return BTN_NONE;
}

static void buttonTask(void *) {
  watchThisTask();
  for (;;) {
    feedWatchdog();
    ButtonEvent evt = scanButtons();
    if (evt != BTN_NONE && xQueueSend(eventQueue, &evt, 0) != pdTRUE)
      Serial.println("[UI] Button queue full, input dropped");
    vTaskDelay(pdMS_TO_TICKS(SCAN_INTERVAL_MS));
  }
}

// --- 초기화 ---
void initButtons() {
  const uint8_t pins[] = {PIN_BTN_REC,  PIN_BTN_STOP, PIN_BTN_SEL,
                          PIN_BTN_MODE, PIN_BTN_PLUS, PIN_BTN_MINUS};
  for (uint8_t pin : pins)
    pinMode(pin, INPUT_PULLUP);

  btnRec = {PIN_BTN_REC, true, false, 0, 0, false};
  btnStop = {PIN_BTN_STOP, true, false, 0, 0, false};
  btnSel = {PIN_BTN_SEL, true, false, 0, 0, false};
  btnMode = {PIN_BTN_MODE, true, false, 0, 0, false};
  btnPlus = {PIN_BTN_PLUS, true, false, 0, 0, false};
  btnMinus = {PIN_BTN_MINUS, true, false, 0, 0, false};

  eventQueue = xQueueCreate(EVENT_QUEUE_SIZE, sizeof(ButtonEvent));
  if (!eventQueue ||
      xTaskCreate(buttonTask, "buttons", 3072, nullptr, 3, nullptr) != pdPASS) {
    Serial.println("[FATAL] Button task init failed!");
    abort();
  }
}

ButtonEvent nextButtonEvent() {
  ButtonEvent evt;
  return xQueueReceive(eventQueue, &evt, 0) == pdTRUE ? evt : BTN_NONE;
}

void advanceCursor() {
  // 한 번도 응답하지 않은(사용하지 않는) 카메라는 건너뛴다
  do {
    cursorPos = (cursorPos + 1) % (SEL_MAX + 1); // 0→1→...→8→0
  } while (cursorPos != SEL_ALL && !getSlave(cursorPos - 1)->hasResponded);
}

uint8_t getCursorPos() { return cursorPos; }

uint8_t getTargetId() {
  return cursorPos; // 0=ALL(0x00), 1~8=개별
}
