#include "battery.h"
#include "button_input.h"
#include "config.h"
#include "event_log.h"
#include "exposure.h"
#include "heltec.h"
#include "lora_comm.h"
#include "oled_display.h"
#include "poll_order.h"
#include "slave_manager.h"
#include "status_server.h"
#include "watchdog.h"

// 하드웨어 픽스가 적용된 전역 객체
SSD1306Wire screen(0x3c, 400000, 17, 18, GEOMETRY_128_64, 21);

// --- 전역 변수 ---
static EventLog eventLog = {};
static ExposureParam exposureParam = EXP_ISO;
static bool hasPendingExposure = false;
static bool isExposureVisible = false;
static bool isWifiVisible = false;
static bool hasWifiFailed = false;
static uint32_t lastWifiMs = 0;
static uint32_t lastExposureMs = 0;
static uint32_t lastExposureChangeMs = 0;

void setup() {
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, HIGH);

  Serial.begin(115200);
  delay(500);
  Serial.println("\n\n[BOOT] GH5 Master: V3 Hardware Fix Applied");
  beginWatchdog();

  // 1. OLED HW Power & Reset
  pinMode(36, OUTPUT);
  digitalWrite(36, LOW); // Vext ON
  pinMode(21, OUTPUT);
  digitalWrite(21, LOW);
  delay(50);
  digitalWrite(21, HIGH);
  delay(100);

  // 2. OLED SW Init
  screen.init();
  screen.flipScreenVertically();
  initDisplay(); // UI 모듈 내부 초기화

  // 3. Sub-system Manual Init
  initButtons();
  initSlaves();
  initLoRa(); // Manual initLoRa() inside lora_comm.cpp

  Serial.println("[BOOT] System Ready!");
  digitalWrite(PIN_STATUS_LED, LOW);
}

// --- 예약된 노출 값 전송 ---
static void flushExposure() {
  if (!hasPendingExposure)
    return;
  hasPendingExposure = false;
  static const uint8_t COMMANDS[EXP_COUNT] = {
      CMD_SET_ISO, CMD_SET_SHUTTER, CMD_SET_APERTURE, CMD_SET_WHITE_BALANCE};
  sendCommand(COMMANDS[exposureParam], getTargetId(),
              exposureValue(getTargetId(), exposureParam));
}

// --- 녹화 명령 전송 + 중단 감시 시작/해제 ---
static bool isReachable(const SlaveInfo *slave) {
  return !slave->isLost && slave->camera.isConnected;
}

static void sendRecord(uint8_t cmd, uint8_t target) {
  sendCommand(cmd, target);
  for (uint8_t i = 0; i < NUM_SLAVES; i++) {
    if (target != TARGET_ALL && target != i + 1)
      continue;
    SlaveInfo *slave = getSlave(i);
    recWatchCommand(slave->recWatch, cmd == CMD_REC, isReachable(slave),
                    millis());
  }
}

// --- 버튼 처리 ---
static void handleButton(ButtonEvent evt) {
  bool isExposureEvent = evt == BTN_MODE_PRESS || evt == BTN_PLUS_PRESS ||
                         evt == BTN_MINUS_PRESS;

  // +/- 연타는 마지막 값만 보내되, 대상/항목이 바뀌기 전에는 먼저 보낸다
  if (evt != BTN_PLUS_PRESS && evt != BTN_MINUS_PRESS)
    flushExposure();

  isWifiVisible = false;

  if (isExposureEvent) {
    bool wasVisible = isExposureVisible;
    isExposureVisible = true;
    lastExposureMs = millis();
    if (!wasVisible)
      return; // 첫 입력은 화면만 연다 (오조작 방지)
  }

  if (evt >= BTN_REC_SHORT && evt <= BTN_STOP_LONG)
    isExposureVisible = false; // 녹화 상태가 보이도록 그리드로 돌아간다

  switch (evt) {
  case BTN_REC_SHORT:
    sendRecord(CMD_REC, getTargetId());
    break;
  case BTN_REC_LONG:
    sendRecord(CMD_REC, TARGET_ALL);
    break;
  case BTN_STOP_SHORT:
    sendRecord(CMD_STOP, getTargetId());
    break;
  case BTN_STOP_LONG:
    sendRecord(CMD_STOP, TARGET_ALL);
    break;
  case BTN_SEL_PRESS:
    advanceCursor();
    lastExposureMs = millis();
    break;
  case BTN_SEL_LONG:
    if (isStatusServerOn())
      stopStatusServer();
    else
      hasWifiFailed = !startStatusServer();
    isWifiVisible = true;
    lastWifiMs = millis();
    break;
  case BTN_MODE_PRESS:
    exposureParam = (ExposureParam)((exposureParam + 1) % EXP_COUNT);
    break;
  case BTN_MODE_LONG:
    if (sendCommand(CMD_AUTOFOCUS, getTargetId()))
      noteAutofocusSent();
    break;
  case BTN_PLUS_PRESS:
  case BTN_MINUS_PRESS:
    exposureStep(getTargetId(), exposureParam, evt == BTN_PLUS_PRESS ? 1 : -1);
    hasPendingExposure = true;
    lastExposureChangeMs = millis();
    break;
  default:
    break;
  }
}

// --- GH5가 보고한 노출 값 반영 ---
static void syncExposure(uint8_t slaveId) {
  if (lastExposureChangeMs != 0 &&
      millis() - lastExposureChangeMs < EXPOSURE_SETTLE_MS)
    return;

  const SlaveInfo *slave = getSlave(slaveId - 1);
  if (!isReachable(slave)) {
    exposureForget(slaveId);
    return;
  }
  exposureReport(slaveId, EXP_ISO, slave->camera.iso);
  exposureReport(slaveId, EXP_SHUTTER, slave->camera.shutter);
  exposureReport(slaveId, EXP_APERTURE, slave->camera.aperture);
  exposureReport(slaveId, EXP_WHITE_BALANCE, slave->camera.whiteBalance);
}

// --- 녹화 중단 경고 ---
static void watchRecording(uint8_t idx) {
  SlaveInfo *slave = getSlave(idx);
  bool wasAlert = slave->recWatch.isAlert;
  if (recWatchUpdate(slave->recWatch, isReachable(slave), slave->camera,
                     millis())) {
    Serial.printf("[RETRY] Camera #%d %s\n", slave->id,
                  slave->recWatch.isStartCommand ? "REC" : "STOP");
    sendCommand(slave->recWatch.isStartCommand ? CMD_REC : CMD_STOP, slave->id);
  }
  if (slave->recWatch.isAlert && !wasAlert) {
    isExposureVisible = false; // 경고가 보이도록 그리드로 돌아간다
    Serial.printf("[ALERT] Camera #%d is not recording\n", slave->id);
  }
}

// --- 슬레이브 1대 폴링 ---
static void pollNextSlave() {
  static PollOrder order = {0, 0};
  uint8_t onlineMask = 0;
  for (uint8_t i = 0; i < NUM_SLAVES; i++)
    if (!getSlave(i)->isLost)
      onlineMask |= 1u << i;

  uint8_t idx = nextPollIndex(order, onlineMask);
  uint8_t slaveId = idx + 1;

  if (!sendCommand(CMD_POLL, slaveId))
    return; // 채널 사용 중: 묻지 못했으므로 무응답으로 세지 않는다
  AckData ack = waitForAck(slaveId, ACK_TIMEOUT_MS);
  if (ack.received)
    updateSlave(idx, ack.rssi, ack.camera);
  else
    markFailed(idx);
  // 응답을 놓친 한 번은 이전 값을 다시 반영하지 않는다
  if (ack.received || getSlave(idx)->isLost) {
    syncExposure(slaveId);
    watchRecording(idx);
  }
}

static void render() {
  bool hasAlert = false;
  for (uint8_t i = 0; i < NUM_SLAVES; i++)
    hasAlert = hasAlert || getSlave(i)->recWatch.isAlert;
  digitalWrite(PIN_STATUS_LED, hasAlert ? HIGH : LOW);

  if (isExposureVisible && millis() - lastExposureMs >= EXPOSURE_VIEW_MS)
    isExposureVisible = false;

  // 녹화 중단 경고는 접속 정보보다 먼저 보인다
  if (hasAlert || millis() - lastWifiMs >= WIFI_VIEW_MS)
    isWifiVisible = false;

  if (isWifiVisible)
    renderWifi(hasWifiFailed);
  else if (isExposureVisible)
    renderExposure(getCursorPos(), exposureParam);
  else
    renderGrid(getCursorPos());
}

void loop() {
  feedWatchdog();
  recoverRadioIfStuck();
  // 명령은 한 대 폴링이 끝날 때마다 처리해 지연을 줄인다
  for (ButtonEvent evt = nextButtonEvent(); evt != BTN_NONE;
       evt = nextButtonEvent()) {
    Serial.printf("[UI] Event=%d Target=%d\n", evt, getTargetId());
    handleButton(evt);
    feedWatchdog();
  }
  updateBattery();
  eventLogUpdate(eventLog, getSlave(0), millis());
  if (isStatusServerOn())
    publishStatus(eventLog);
  render();
  flushExposure();
  pollNextSlave();
}
