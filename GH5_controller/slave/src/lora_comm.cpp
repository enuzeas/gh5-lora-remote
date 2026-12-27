// ============================================================
// LoRa 통신 모듈 (슬레이브) — 구현
// Heltec V3 (SX1262) 기반
// ============================================================

#include "lora_comm.h"
#include "LoRaWan_APP.h"
#include "../../src/channel_sense.h"
#include "../../src/packet_crc.h"
#include "../../src/radio_timers.h"

static int16_t lastRxRssi = 0;
static uint32_t lastHeardMs = 0; // 같은 세트의 정상 패킷을 받은 시각
static uint8_t ackFailures = 0;

// --- 통신 상태 관리 ---
static RadioEvents_t RadioEvents;
static bool txDone = false;
static bool isTxOk = false;
static bool rxDone = false;
static uint16_t rxSize = 0;
static uint8_t rxPacket[CMD_PKT_SIZE + 10]; // 넉넉하게 할당

// --- 콜백 함수 ---
void OnTxDone(void) { txDone = isTxOk = true; }
void OnTxTimeout(void) {
  txDone = true;
  Serial.println("[LoRa] TX Timeout");
}
void OnRxDone(uint8_t *payload, uint16_t size, int16_t rssi, int8_t snr) {
  rxDone = true;
  rxSize = size;
  lastRxRssi = rssi;
  if (size <= sizeof(rxPacket)) {
    memcpy(rxPacket, payload, size);
  } else {
    Serial.printf("[LoRa] RX Buffer overflow! size=%d\n", size);
  }
}
void OnRxTimeout(void) {
  rxDone = false;
  Serial.println("[LoRa] RX Timeout");
}
void OnRxError(void) {
  rxDone = false;
  Serial.println("[LoRa] RX Error");
}

// --- target_id 필터 ---
static bool shouldRespond(uint8_t targetId) {
  return (targetId == TARGET_ALL) || (targetId == MY_SLAVE_ID);
}

// --- LoRa 칩 리셋, 설정, 수신 시작 (복구할 때도 사용) ---
static void configureRadio() {
  RadioEvents.TxDone = OnTxDone;
  RadioEvents.TxTimeout = OnTxTimeout;
  RadioEvents.RxDone = OnRxDone;
  RadioEvents.RxTimeout = OnRxTimeout;
  RadioEvents.RxError = OnRxError;

  Radio.Init(&RadioEvents);
  Radio.SetChannel((uint32_t)LORA_FREQUENCY);

  // TX 설정: CR 4/7 (3)
  Radio.SetTxConfig(MODEM_LORA, LORA_TX_POWER, 0, 0, LORA_SPREADING, 3, 8,
                    false, true, 0, 0, false, 3000);

  // RX 설정: CR 4/7 (3), Preamble 8
  Radio.SetRxConfig(MODEM_LORA, 0, LORA_SPREADING, 3, 0, 8, 0, false, 0, true,
                    0, 0, false, true);

  // SyncWord 일치화
  // Radio.SetSyncWord(LORA_SYNC_WORD); // 옵션이지만 일단 주석처리 (V3 기본값
  // 사용)

  // 영구적으로 수신 대기 상태 진입
  rxDone = false;
  Radio.Rx(0);
  lastHeardMs = millis();
  ackFailures = 0;
}

// --- 초기화 ---
bool initLoRaSlave() {
  // MCU 초기화 (SPI 및 인터럽트 핀 설정)
  Mcu.begin(HELTEC_BOARD, SLOW_CLK_TPYE);
  configureRadio();
  Serial.printf("[LoRa] Slave #%d initialized (V3 Radio API) Set ID=0x%04X\n",
                MY_SLAVE_ID, NET_ID);
  return true;
}

static void recoverRadioIfStuck() {
  bool isAckFailing = ackFailures >= ACK_FAILURES_MAX;
  if (!isAckFailing && millis() - lastHeardMs < RADIO_RX_STALE_MS)
    return;
  Serial.printf("[LoRa] %s, restarting radio\n",
                isAckFailing ? "ACK keeps failing" : "No packets from master");
  stopRadioTimers();
  configureRadio();
}

// --- 패킷 검증/해석 ---
static bool parseCommand(CmdData &cmd) {
  if (rxSize < CMD_PKT_SIZE || rxPacket[0] != PKT_HEADER_CMD)
    return false;

  uint8_t code = rxPacket[1];
  bool hasValue = (code >= CMD_SET_ISO && code <= CMD_SET_APERTURE) ||
                  code == CMD_SET_WHITE_BALANCE;
  if (rxSize != (hasValue ? SET_PKT_SIZE : CMD_PKT_SIZE))
    return false;
  if (!packetIsValid(rxPacket, rxSize)) {
    Serial.println("[RX] CRC error or another set's packet");
    return false;
  }
  lastHeardMs = millis();
  if (!shouldRespond(rxPacket[2]))
    return false;

  cmd = {true, code, rxPacket[2], rxPacket[3], lastRxRssi, 0};
  if (hasValue) {
    for (uint8_t i = 0; i < 4; i++)
      cmd.value |= (uint32_t)rxPacket[4 + i] << (8 * i);
  }
  return true;
}

// 마스터가 같은 seq로 반복 전송한 명령인지
static bool isDuplicate(const CmdData &cmd) {
  static bool hasLast = false;
  static uint8_t lastSeq = 0;
  static uint32_t lastMs = 0;

  if (cmd.cmd == CMD_POLL)
    return false;
  bool isSame = hasLast && cmd.seqNum == lastSeq &&
                millis() - lastMs < DUPLICATE_WINDOW_MS;
  hasLast = true;
  lastSeq = cmd.seqNum;
  lastMs = millis();
  return isSame;
}

// --- 명령 수신 ---
// Radio.Rx(0) 지속 모드이므로 여기서 반복 호출하지 않음
CmdData receiveCommand(uint32_t timeoutMs) {
  recoverRadioIfStuck();
  CmdData cmd = {false, 0, 0, 0, 0, 0};
  uint32_t startMs = millis();

  while ((millis() - startMs) < timeoutMs) {
    Radio.IrqProcess();
    if (rxDone) {
      rxDone = false; // 같은 패킷을 다시 처리하지 않도록 먼저 해제
      if (parseCommand(cmd) && !isDuplicate(cmd)) {
        Serial.printf("[RX] CMD=0x%02X target=%d seq=%d rssi=%d\n", cmd.cmd,
                      cmd.targetId, cmd.seqNum, cmd.rssi);
        return cmd;
      }
      cmd.received = false;
    }
    delay(1);
  }
  return cmd;
}

// --- ACK 응답 전송 ---
void sendAck(uint8_t seqNum, const CameraStatus &status) {
  uint8_t pkt[ACK_PKT_SIZE];
  ackBuild(pkt, MY_SLAVE_ID, seqNum, status);

  isTxOk = false;
  if (waitForFreeChannel((uint32_t)LORA_FREQUENCY, LBT_ACK_WAIT_MS)) {
    txDone = false;
    Radio.Send(pkt, ACK_PKT_SIZE);

    // TX 인터럽트 처리 (최대 300ms 대기)
    uint32_t txStartMs = millis();
    while (!txDone && (millis() - txStartMs < 300)) {
      Radio.IrqProcess();
      delay(1);
    }
  } else {
    Serial.println("[LoRa] Channel busy, ACK skipped");
  }

  ackFailures = isTxOk ? 0 : ackFailures + 1;

  // 송신 여부와 관계없이 항상 RX(0) 모드로 돌아가 폴링 대기
  rxDone = false;
  Radio.Rx(0);
}
