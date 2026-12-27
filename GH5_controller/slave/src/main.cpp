// ============================================================
// GH5 멀티캠 무선 녹화 제어 시스템 — 슬레이브 (수신기)
// 명령 수신 → 트리거 실행 → ACK 응답
// ============================================================

#include "LoRaWan_APP.h"
#include "config.h"
#include "heltec.h"
#include "lora_comm.h"
#include "oled_display.h"
#include "trigger.h"
#include "../../src/watchdog.h"

// 하드웨어 픽스가 적용된 전역 객체
SSD1306Wire screen(0x3c, 400000, 17, 18, GEOMETRY_128_64, 21);

// 탈리: 녹화 확인=켜짐, 녹화로 추정하지만 확인 불가=느린 깜빡임,
// 녹화 중 USB 끊김=빠른 깜빡임, 그 외=꺼짐
static void updateTally() {
  if (isRecordingInterrupted()) {
    digitalWrite(PIN_TALLY_LED, (millis() / TALLY_FAST_BLINK_MS) % 2);
    return;
  }
  CameraStatus status = getCameraStatus();
  bool isLit = status.isRecVerified || (millis() / TALLY_BLINK_MS) % 2;
  digitalWrite(PIN_TALLY_LED, status.isRecording && isLit ? HIGH : LOW);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.printf("\n=== GH5 Slave #%d ===\n", MY_SLAVE_ID);
  beginWatchdog();

  // 상태 LED
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);
  pinMode(PIN_TALLY_LED, OUTPUT);
  digitalWrite(PIN_TALLY_LED, LOW);

  // 모듈 초기화
  initTrigger();

  // 1. OLED HW Power & Reset
  pinMode(36, OUTPUT);
  digitalWrite(36, LOW); // Vext ON
  pinMode(21, OUTPUT);
  digitalWrite(21, LOW);
  delay(50);
  digitalWrite(21, HIGH);
  delay(100);

  // 2. OLED SW Init
  initDisplay();
  updateDisplay(MY_SLAVE_ID, 0, getCameraStatus());

  if (!initLoRaSlave()) {
    Serial.println("[FATAL] LoRa init failed!");
    while (1) {
      digitalWrite(PIN_STATUS_LED, !digitalRead(PIN_STATUS_LED));
      delay(200);
    }
  }

  Serial.printf("[READY] Slave #%d online. Listening...\n\n", MY_SLAVE_ID);
}

void loop() {
  feedWatchdog();
  updateTally(); // 마스터와 통신이 끊겨도 GH5 상태를 따라간다

  // --------------------------------------------------
  // 1. 명령 수신 대기 (계속 리스닝)
  // --------------------------------------------------
  CmdData cmd = receiveCommand(100); // 100ms 단위로 폴링

  if (!cmd.received) {
    return;
  }

  // --------------------------------------------------
  // 2. 명령 처리
  // --------------------------------------------------
  switch (cmd.cmd) {
  case CMD_REC:
    triggerOn();
    Serial.println("[ACTION] REC requested");
    break;

  case CMD_STOP:
    triggerOff();
    Serial.println("[ACTION] STOP requested");
    break;

  case CMD_SET_ISO:
    setExposure(EXPOSURE_ISO, cmd.value);
    break;
  case CMD_SET_SHUTTER:
    setExposure(EXPOSURE_SHUTTER, cmd.value);
    break;
  case CMD_SET_APERTURE:
    setExposure(EXPOSURE_APERTURE, cmd.value);
    break;
  case CMD_SET_WHITE_BALANCE:
    setExposure(EXPOSURE_WHITE_BALANCE, cmd.value);
    break;

  case CMD_AUTOFOCUS:
    triggerAutofocus();
    Serial.println("[ACTION] AF requested");
    break;

  case CMD_POLL:
    // --------------------------------------------------
    // 3. POLL 응답: 마스터가 한 대씩 호출하므로 즉시 ACK
    // --------------------------------------------------
    CameraStatus status = getCameraStatus();
    sendAck(cmd.seqNum, status);

    digitalWrite(PIN_STATUS_LED, status.isRecording ? HIGH : LOW);
    updateDisplay(MY_SLAVE_ID, cmd.rssi, status);

    Serial.printf("[POLL] usb=%d rec=%d verified=%d iso=%u 1/%u f=%u wb=%u rssi=%d\n",
                  status.isConnected, status.isRecording,
                  status.isRecVerified, status.iso,
                  status.shutter, status.aperture, status.whiteBalance, cmd.rssi);
    break;
  }
}
