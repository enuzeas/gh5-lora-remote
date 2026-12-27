// ============================================================
// LoRa 통신 모듈 (마스터) — 구현 (SX1262 Radio API 버전)
// ============================================================

#include "lora_comm.h"
#include "LoRaWan_APP.h"
#include "channel_sense.h"
#include "packet_crc.h"
#include "radio_timers.h"

static uint8_t seqNum = 0;

// --- 통신 상태 관리 ---
static RadioEvents_t RadioEvents;
static bool txDone = false;
static bool rxDone = false;
static uint16_t rxSize = 0;
static uint8_t rxPacket[ACK_PKT_SIZE];
static int16_t lastRssi = 0;
static uint32_t lastTxDoneMs = 0;
static uint32_t lastAckMs = 0;

// --- 채널 점유 표시 ---
static bool hasBlocked = false;
static uint32_t lastBlockedMs = 0;
static uint8_t pollSkips = 0;

// --- 콜백 함수 ---
void OnTxDone(void) {
  txDone = true;
  lastTxDoneMs = millis();
}
void OnTxTimeout(void) { txDone = true; }
void OnRxDone(uint8_t *payload, uint16_t size, int16_t rssi, int8_t snr) {
  rxDone = true;
  rxSize = size;
  lastRssi = rssi;
  if (size <= ACK_PKT_SIZE) {
    memcpy(rxPacket, payload, size);
  }
}
void OnRxTimeout(void) { rxDone = false; }
void OnRxError(void) { rxDone = false; }

// --- LoRa 칩 리셋과 설정 (복구할 때도 사용) ---
static void configureRadio() {
  RadioEvents.TxDone = OnTxDone;
  RadioEvents.TxTimeout = OnTxTimeout;
  RadioEvents.RxDone = OnRxDone;
  RadioEvents.RxTimeout = OnRxTimeout;
  RadioEvents.RxError = OnRxError;

  Radio.Init(&RadioEvents);
  Radio.SetChannel(LORA_FREQUENCY);

  // TX 설정: SF9, 125kHz, CR 4/7 (3), Preamble 8
  Radio.SetTxConfig(MODEM_LORA, LORA_TX_POWER, 0, 0, LORA_SPREADING, 3, 8,
                    false, true, 0, 0, false, 3000);

  // RX 설정: SF9, 125kHz, CR 4/7 (3), Timeout 0 (연속)
  Radio.SetRxConfig(MODEM_LORA, 0, LORA_SPREADING, 3, 0, 8, 0, false, 0, true,
                    0, 0, false, true);
  lastTxDoneMs = lastAckMs = millis();
}

// --- 초기화 ---
bool initLoRa() {
  Serial.println("[LoRa] SX1262 Radio API Init...");

  // MCU 초기화 (SPI 및 인터럽트 핀 설정)
  Mcu.begin(HELTEC_BOARD, SLOW_CLK_TPYE);
  configureRadio();

  Serial.printf("[LoRa] SX1262 Initialized! Set ID=0x%04X\n", NET_ID);
  return true;
}

void recoverRadioIfStuck() {
  uint32_t now = millis();
  bool isTxStale = now - lastTxDoneMs >= RADIO_TX_STALE_MS;
  if (!isTxStale && now - lastAckMs < RADIO_RX_STALE_MS)
    return;
  Serial.printf("[LoRa] No %s, restarting radio\n", isTxStale ? "TX" : "ACK");
  stopRadioTimers();
  configureRadio();
}

static void transmit(uint8_t *pkt, uint8_t size) {
  txDone = false;
  Radio.Send(pkt, size);

  uint32_t startMs = millis();
  while (!txDone && (millis() - startMs < 300)) {
    Radio.IrqProcess();
    delay(1);
  }
  if (!txDone)
    Serial.println("[TX WARNING] txDone is false after 300ms wait!");
}

static void noteChannel(bool isSent, bool isPoll) {
  if (isSent) {
    pollSkips = 0;
    return;
  }
  // 폴링 한두 번을 건너뛴 것은 표시하지 않는다
  if (isPoll && ++pollSkips < LBT_POLL_SKIPS_MAX)
    return;
  pollSkips = 0;
  hasBlocked = true;
  lastBlockedMs = millis();
}

bool isChannelBusy() {
  return hasBlocked && millis() - lastBlockedMs < BUSY_VIEW_MS;
}

// --- 명령 패킷 전송 ---
// 폴링 외 명령은 응답이 없으므로 같은 seq로 반복하고 슬레이브가 중복을 거른다
bool sendCommand(uint8_t cmd, uint8_t targetId, uint32_t value) {
  bool hasValue = (cmd >= CMD_SET_ISO && cmd <= CMD_SET_APERTURE) ||
                  cmd == CMD_SET_WHITE_BALANCE;
  uint8_t size = hasValue ? SET_PKT_SIZE : CMD_PKT_SIZE;
  bool isPoll = cmd == CMD_POLL;
  uint8_t repeats = isPoll ? 1 : CMD_REPEATS;

  uint8_t pkt[SET_PKT_SIZE] = {PKT_HEADER_CMD, cmd, targetId, seqNum};
  if (hasValue) {
    for (uint8_t i = 0; i < 4; i++)
      pkt[4 + i] = (uint8_t)(value >> (8 * i));
  }
  packetSeal(pkt, size);

  uint8_t sentCount = 0;
  for (uint8_t i = 0; i < repeats; i++) {
    uint32_t waitMs =
        isPoll || i > 0 ? LBT_POLL_WAIT_MS : LBT_COMMAND_WAIT_MS;
    if (!waitForFreeChannel((uint32_t)LORA_FREQUENCY, waitMs))
      break;
    transmit(pkt, size);
    sentCount++;
  }
  noteChannel(sentCount > 0, isPoll);

  Serial.printf("[TX] CMD=0x%02X target=%d seq=%d value=%lu sent=%d/%d%s\n",
                cmd, targetId, seqNum, (unsigned long)value, sentCount, repeats,
                sentCount < repeats ? " CHANNEL BUSY" : "");
  seqNum++;
  return sentCount > 0;
}

// --- ACK 응답 대기 ---
AckData waitForAck(uint8_t expectedSlaveId, uint32_t timeoutMs) {
  AckData ack = {};
  rxDone = false;

  // RX 모드 진입
  Radio.Rx(timeoutMs);

  uint32_t startMs = millis();
  while ((millis() - startMs) < timeoutMs) {
    Radio.IrqProcess();

    if (rxDone) {
      if (ackParse(rxPacket, rxSize, expectedSlaveId, ack.camera)) {
        ack.received = true;
        lastAckMs = millis();
        ack.rssi = lastRssi;
        Serial.printf("[RX] Slave #%d: usb=%d rec=%d verified=%d iso=%u 1/%u f=%u wb=%u rssi=%d\n",
                      expectedSlaveId, ack.camera.isConnected,
                      ack.camera.isRecording, ack.camera.isRecVerified,
                      ack.camera.iso,
                      ack.camera.shutter, ack.camera.aperture,
                      ack.camera.whiteBalance, ack.rssi);
        return ack;
      }
      rxDone = false; // 기대한 패킷이 아니면 다시 대기
      Radio.Rx(timeoutMs - (millis() - startMs));
    }
    delay(1);
  }

  Serial.printf("[RX] Slave #%d: TIMEOUT\n", expectedSlaveId);
  return ack;
}

uint8_t getSeqNum() { return seqNum; }
