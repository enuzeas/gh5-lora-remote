// ============================================================
// GH5 녹화/노출 제어 — USB 호스트 PTP 구현
// ============================================================

#include "trigger.h"
#include "../../src/watchdog.h"
#include "ptp_packet.h"
#include <Arduino.h>
#include <string.h>
#include <usb/usb_host.h>

#define PANASONIC_VID 0x04DA
#define USB_BUF_SIZE 512 // Full-Speed bulk 패킷(64)의 배수
#define STATUS_INTERVAL_MS 1000
#define REC_READ_FAILURES_MAX 3 // 연속 실패 시 녹화 상태를 확인 불가로 본다
#define USB_TIMEOUT_MS 2000
#define BUSY_RETRIES 5
#define BUSY_RETRY_MS 200
#define MAX_RESPONSE_READS 4
#define RECLAIM_TIMEOUT_MS 2000
#define RECONNECT_INTERVAL_MS 3000 // 연결 실패 후 다시 시도하는 간격
#define LINK_FAILURES_MAX 3        // 상태 읽기가 연속으로 끊기면 다시 연결
#define OPEN_ATTEMPTS 3 // 연결 직후 첫 명령은 유실될 수 있다

static QueueHandle_t commandQueue = nullptr; // 길이 1: 최신 명령만 유지
static QueueHandle_t exposureQueues[EXPOSURE_COUNT]; // 각 길이 1
static QueueHandle_t autofocusQueue = nullptr;       // 길이 1

// USB 태스크가 쓰고 LoRa 루프가 읽는다 (항목별로는 원자적)
static volatile bool isConnected = false;
static volatile bool isRecording = false;
static volatile bool isRecVerified = false;
static volatile bool isRecInterrupted = false;
static volatile uint16_t exposureValues[EXPOSURE_COUNT];

// 아래는 USB 태스크에서만 접근
static usb_host_client_handle_t client = nullptr;
static usb_device_handle_t device = nullptr;
static usb_transfer_t *xferOut = nullptr;
static usb_transfer_t *xferIn = nullptr;
static uint8_t attachedAddr = 0; // 꽂혀 있는 장치 주소 (0 = 없음)
static bool isNewlyAttached = false;
static uint8_t linkFailures = 0;
static uint8_t interfaceNum = 0;
static bool isClaimed = false;
static bool isDeviceGone = false;
static bool isTransferDone = false;
static uint32_t transactionId = 0;

static void onClientEvent(const usb_host_client_event_msg_t *msg, void *) {
  if (msg->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
    attachedAddr = msg->new_dev.address;
    isNewlyAttached = true;
  } else if (msg->event == USB_HOST_CLIENT_EVENT_DEV_GONE) {
    attachedAddr = 0;
    isDeviceGone = true;
  }
}

static void onTransferDone(usb_transfer_t *) { isTransferDone = true; }

static void pumpUsb() {
  feedWatchdog(); // USB 대기는 모두 이 함수를 반복하며 각각 제한 시간이 있다
  uint32_t flags;
  usb_host_lib_handle_events(0, &flags);
  usb_host_client_handle_events(client, pdMS_TO_TICKS(10));
}

static bool runTransfer(usb_transfer_t *xfer) {
  isTransferDone = false;
  if (isDeviceGone)
    return false;
  esp_err_t err = xfer->bEndpointAddress == 0
                      ? usb_host_transfer_submit_control(client, xfer)
                      : usb_host_transfer_submit(xfer);
  if (err != ESP_OK)
    return false;

  uint32_t startMs = millis();
  while (!isTransferDone && !isDeviceGone &&
         millis() - startMs < USB_TIMEOUT_MS)
    pumpUsb();
  if (isTransferDone && xfer->status == USB_TRANSFER_STATUS_COMPLETED)
    return true;

  // 실패한 전송을 회수해야 버퍼를 다시 쓰거나 해제할 수 있다
  usb_host_endpoint_halt(device, xfer->bEndpointAddress);
  usb_host_endpoint_flush(device, xfer->bEndpointAddress);
  startMs = millis();
  while (!isTransferDone) {
    pumpUsb();
    if (millis() - startMs >= RECLAIM_TIMEOUT_MS) {
      // 드라이버가 버퍼를 돌려주지 않으면 계속 쓸 수 없다
      Serial.println("[FATAL] USB transfer stuck, restarting");
      esp_restart();
    }
  }
  usb_host_endpoint_clear(device, xfer->bEndpointAddress);
  return false;
}

struct PropertyValue {
  uint32_t property;
  uint32_t value;
  uint8_t size;
};

// PTP 명령 1회 전송. send가 있으면 속성 값을 보내고, received가 있으면
// param 속성 값을 읽는다. 응답 코드 반환, USB 오류면 0
static uint16_t ptpCommand(uint16_t opcode, uint32_t param,
                           const PropertyValue *send = nullptr,
                           uint32_t *received = nullptr) {
  uint32_t id = transactionId++;
  ptpBuildRequest(xferOut->data_buffer, opcode, id, param);
  xferOut->num_bytes = PTP_REQ_SIZE;
  if (!runTransfer(xferOut))
    return 0;

  if (send) {
    xferOut->num_bytes =
        ptpBuildSetProperty(xferOut->data_buffer, opcode, id, send->property,
                            send->value, send->size);
    if (!runTransfer(xferOut))
      return 0;
  }

  // 타임아웃됐던 이전 명령의 늦은 응답은 건너뛴다
  bool hasValue = false;
  for (uint8_t i = 0; i < MAX_RESPONSE_READS; i++) {
    xferIn->num_bytes = USB_BUF_SIZE;
    if (!runTransfer(xferIn))
      return 0;
    if (received && ptpParseProperty(xferIn->data_buffer,
                                     xferIn->actual_num_bytes, id, param,
                                     *received)) {
      hasValue = true;
      continue;
    }
    uint16_t code =
        ptpParseResponse(xferIn->data_buffer, xferIn->actual_num_bytes, id);
    if (code == PTP_RC_OK && received && !hasValue)
      return PTP_RC_GENERAL_ERROR; // 값을 해석하지 못함
    if (code != 0)
      return code;
  }
  return 0;
}

static void closeCamera() {
  if (xferOut)
    usb_host_transfer_free(xferOut);
  if (xferIn)
    usb_host_transfer_free(xferIn);
  if (isClaimed)
    usb_host_interface_release(client, device, interfaceNum);
  if (device)
    usb_host_device_close(client, device);
  xferOut = xferIn = nullptr;
  device = nullptr;
  isClaimed = false;
  isDeviceGone = false;
  linkFailures = 0;
  if (isRecording)
    isRecInterrupted = true; // 재연결될 때까지 유지 (카메라는 계속 녹화 중일 수 있다)
  isConnected = false;
  isRecording = false;
  isRecVerified = false;
  for (volatile uint16_t &value : exposureValues)
    value = CAMERA_VALUE_UNKNOWN;
}

// PTP(Still Image) 인터페이스와 bulk 엔드포인트 탐색
static bool findPtpInterface(uint8_t &epIn, uint8_t &epOut) {
  const usb_config_desc_t *config;
  if (usb_host_get_active_config_descriptor(device, &config) != ESP_OK)
    return false;

  for (uint8_t n = 0; n < config->bNumInterfaces; n++) {
    int offset = 0;
    const usb_intf_desc_t *intf =
        usb_parse_interface_descriptor(config, n, 0, &offset);
    if (!intf || intf->bInterfaceClass != USB_CLASS_STILL_IMAGE)
      continue;

    epIn = epOut = 0;
    for (uint8_t i = 0; i < intf->bNumEndpoints; i++) {
      int epOffset = offset;
      const usb_ep_desc_t *ep = usb_parse_endpoint_descriptor_by_index(
          intf, i, config->wTotalLength, &epOffset);
      if (!ep || USB_EP_DESC_GET_XFERTYPE(ep) != USB_TRANSFER_TYPE_BULK)
        continue;
      (USB_EP_DESC_GET_EP_DIR(ep) ? epIn : epOut) = ep->bEndpointAddress;
    }
    interfaceNum = n;
    return epIn && epOut;
  }
  return false;
}

static bool runSetupCommand(uint16_t opcode, uint32_t param,
                            const PropertyValue *send = nullptr) {
  for (uint8_t i = 0; i < OPEN_ATTEMPTS && !isDeviceGone; i++) {
    if (opcode == PTP_OC_OPEN_SESSION)
      transactionId = 0;
    uint16_t code = ptpCommand(opcode, param, send);
    Serial.printf("[USB] Setup 0x%04X: 0x%04X\n", opcode, code);
    if (code == PTP_RC_OK || code == PTP_RC_SESSION_ALREADY_OPEN)
      return true;
    vTaskDelay(pdMS_TO_TICKS(BUSY_RETRY_MS));
  }
  return false;
}

// 뽑지 않고 다시 열면 카메라의 패킷 순서 비트(data toggle)가 이전 상태로
// 남아 첫 전송이 버려질 수 있다. CLEAR_FEATURE(ENDPOINT_HALT)로 맞춘다
static bool resetEndpoint(uint8_t endpoint) {
  const uint8_t request[] = {0x02, 0x01, 0, 0, endpoint, 0, 0, 0};
  memcpy(xferOut->data_buffer, request, sizeof(request));
  xferOut->num_bytes = sizeof(request);
  xferOut->bEndpointAddress = 0;
  return runTransfer(xferOut);
}

static bool setupCamera(uint8_t addr, bool isReopen) {
  esp_err_t err = usb_host_device_open(client, addr, &device);
  if (err != ESP_OK) {
    device = nullptr;
    if (err == ESP_ERR_NOT_FOUND) // 닫혀 있는 동안 뽑힘
      attachedAddr = 0;
    return false;
  }

  const usb_device_desc_t *desc;
  if (usb_host_get_device_descriptor(device, &desc) != ESP_OK)
    return false;
  Serial.printf("[USB] Device %04X:%04X\n", desc->idVendor, desc->idProduct);

  uint8_t epIn, epOut;
  if (desc->idVendor != PANASONIC_VID || !findPtpInterface(epIn, epOut)) {
    Serial.println("[USB] Not a GH5 in PC(Tether) mode");
    return false;
  }
  if (usb_host_interface_claim(client, device, interfaceNum, 0) != ESP_OK)
    return false;
  isClaimed = true;
  if (usb_host_transfer_alloc(USB_BUF_SIZE, 0, &xferOut) != ESP_OK ||
      usb_host_transfer_alloc(USB_BUF_SIZE, 0, &xferIn) != ESP_OK)
    return false;

  xferOut->device_handle = xferIn->device_handle = device;
  xferOut->callback = xferIn->callback = onTransferDone;
  if (isReopen && (!resetEndpoint(epIn) || !resetEndpoint(epOut)))
    Serial.println("[USB] Endpoint reset failed");
  xferOut->bEndpointAddress = epOut;
  xferIn->bEndpointAddress = epIn;

  // 표준 세션 다음에 Panasonic 전용 세션을 열어야 제어 명령을 받는다
  if (!runSetupCommand(PTP_OC_OPEN_SESSION, 1) ||
      !runSetupCommand(PTP_OC_PANASONIC_OPEN_SESSION, PANASONIC_SESSION_ID))
    return false;

  const PropertyValue target = {PANASONIC_PROP_CAPTURE_TARGET,
                                PANASONIC_CAPTURE_TARGET_SD, 2};
  if (!runSetupCommand(PTP_OC_PANASONIC_SET_CAPTURE_TARGET, 0, &target))
    Serial.println("[USB] SD capture target rejected, check the SD card");
  return !isDeviceGone;
}

// 카메라가 바쁘면 재시도하되, 같은 종류의 새 명령이나 녹화 명령이 오면 양보한다
static bool runWithRetry(uint16_t opcode, uint32_t param, QueueHandle_t mailbox,
                         const PropertyValue *send = nullptr) {
  uint16_t code = 0;
  for (uint8_t i = 0; i < BUSY_RETRIES; i++) {
    code = ptpCommand(opcode, param, send);
    if (code != PTP_RC_DEVICE_BUSY || uxQueueMessagesWaiting(mailbox) ||
        uxQueueMessagesWaiting(commandQueue))
      break;
    vTaskDelay(pdMS_TO_TICKS(BUSY_RETRY_MS));
  }
  Serial.printf("[GH5] 0x%04X(0x%08lX) value=%lu: 0x%04X %s\n", opcode,
                (unsigned long)param, (unsigned long)(send ? send->value : 0), code,
                code == PTP_RC_OK ? "OK" : "FAILED");
  return code == PTP_RC_OK;
}

static void sendRecordCommand(bool start) {
  uint32_t param = start ? PANASONIC_MOVIE_START : PANASONIC_MOVIE_STOP;
  if (runWithRetry(PTP_OC_PANASONIC_MOVIE_REC, param, commandQueue))
    isRecording = start;
}

// 색온도 설정 1로 바꾼 뒤 K 값을 넣는다
static void sendWhiteBalance(uint32_t kelvin) {
  QueueHandle_t mailbox = exposureQueues[EXPOSURE_WHITE_BALANCE];
  const PropertyValue mode = {PANASONIC_PROP_WB_MODE, PANASONIC_WB_KELVIN_1, 2};
  const PropertyValue value = {PANASONIC_PROP_WB_KELVIN, kelvin, 2};
  if (runWithRetry(PTP_OC_PANASONIC_SET_PROPERTY, mode.property, mailbox,
                   &mode))
    runWithRetry(PTP_OC_PANASONIC_SET_PROPERTY, value.property, mailbox,
                 &value);
}

static void sendExposure(uint8_t setting, uint32_t value) {
  if (setting == EXPOSURE_WHITE_BALANCE) {
    sendWhiteBalance(value);
    return;
  }
  static const struct {
    uint32_t property;
    uint8_t size;
  } PROPS[] = {{PANASONIC_PROP_ISO, 4},
               {PANASONIC_PROP_SHUTTER, 4},
               {PANASONIC_PROP_APERTURE, 2}};
  const PropertyValue send = {PROPS[setting].property, value,
                              PROPS[setting].size};
  runWithRetry(PTP_OC_PANASONIC_SET_PROPERTY, send.property,
               exposureQueues[setting], &send);
}

static uint16_t readWhiteBalance(uint16_t &value) {
  uint32_t raw = 0;
  uint16_t code = ptpCommand(PTP_OC_PANASONIC_GET_PROPERTY,
                             PANASONIC_PROP_WB_MODE, nullptr, &raw);
  if (code != PTP_RC_OK)
    return code;
  if (!panasonicIsKelvinMode(raw)) {
    value = panasonicWbMode(raw);
    return code;
  }
  code = ptpCommand(PTP_OC_PANASONIC_GET_PROPERTY, PANASONIC_PROP_WB_KELVIN,
                    nullptr, &raw);
  if (code == PTP_RC_OK)
    value = panasonicKelvin(raw);
  return code;
}

// GH5의 실제 상태를 읽는다. 녹화 명령이 오면 중단하고 양보한다
static void refreshStatus() {
  uint32_t raw = 0;
  // 읽지 못하면 마지막으로 수락된 녹화 명령 기준을 유지한다
  uint16_t code = ptpCommand(PTP_OC_PANASONIC_GET_STATUS,
                             PANASONIC_PROP_REC_STATUS, nullptr, &raw);
  linkFailures = ptpIsLinkLost(code) ? linkFailures + 1 : 0;
  static uint8_t failures = 0;
  if (code == PTP_RC_OK && raw <= PANASONIC_REC_STATUS_MAX) {
    isRecording = panasonicIsRecording(raw);
    isRecVerified = true;
    failures = 0;
  } else if (failures + 1 < REC_READ_FAILURES_MAX) {
    failures++;
  } else {
    isRecVerified = false;
  }

  static const struct {
    uint32_t property;
    uint16_t (*decode)(uint32_t);
  } READS[] = {{PANASONIC_PROP_ISO, panasonicIso},
               {PANASONIC_PROP_SHUTTER, panasonicShutter},
               {PANASONIC_PROP_APERTURE, panasonicAperture}};
  for (uint8_t i = 0; i < EXPOSURE_COUNT; i++) {
    if (isDeviceGone || uxQueueMessagesWaiting(commandQueue))
      return;
    uint16_t value = CAMERA_VALUE_UNKNOWN;
    if (code != 0) { // USB 오류 뒤에는 더 기다리지 않는다
      if (i == EXPOSURE_WHITE_BALANCE) {
        code = readWhiteBalance(value);
      } else {
        code = ptpCommand(PTP_OC_PANASONIC_GET_PROPERTY, READS[i].property,
                          nullptr, &raw);
        value = READS[i].decode(raw);
      }
    }
    if (code == PTP_RC_OK)
      exposureValues[i] = value;
    else if (code != PTP_RC_DEVICE_BUSY)
      exposureValues[i] = CAMERA_VALUE_UNKNOWN;
  }
}

static void usbTask(void *) {
  watchThisTask();
  uint32_t lastStatusMs = 0;
  uint32_t lastOpenMs = 0;
  for (;;) {
    pumpUsb();

    if (isDeviceGone) {
      Serial.println("[USB] GH5 disconnected");
      closeCamera();
    }
    if (linkFailures >= LINK_FAILURES_MAX) {
      Serial.println("[USB] Camera stopped responding, reconnecting");
      closeCamera();
      lastOpenMs = millis();
    }
    if (attachedAddr != 0 && !device &&
        (isNewlyAttached || millis() - lastOpenMs >= RECONNECT_INTERVAL_MS)) {
      bool isReopen = !isNewlyAttached;
      isNewlyAttached = false;
      if (setupCamera(attachedAddr, isReopen)) {
        // 연결 준비 중에 쌓인 명령이 뒤늦게 실행되지 않게 버린다
        xQueueReset(commandQueue);
        for (QueueHandle_t queue : exposureQueues)
          xQueueReset(queue);
        xQueueReset(autofocusQueue);
        isConnected = true;
        isRecInterrupted = false;
      } else {
        Serial.println("[USB] Setup failed, will retry");
        closeCamera();
      }
      lastOpenMs = millis();
    }

    // 미연결 시 버린다: 나중에 연결됐을 때 갑자기 녹화되면 안 된다
    bool start;
    if (xQueueReceive(commandQueue, &start, 0) == pdTRUE) {
      if (device)
        sendRecordCommand(start);
      else
        Serial.println("[GH5] Not connected, REC/STOP dropped");
      lastStatusMs = millis(); // GH5가 전환할 시간을 준 뒤 상태를 읽는다
      continue;
    }
    for (uint8_t i = 0; i < EXPOSURE_COUNT; i++) {
      uint32_t value;
      if (uxQueueMessagesWaiting(commandQueue) ||
          xQueueReceive(exposureQueues[i], &value, 0) != pdTRUE)
        continue;
      if (device)
        sendExposure(i, value);
      else
        Serial.println("[GH5] Not connected, exposure dropped");
    }

    bool request;
    if (!uxQueueMessagesWaiting(commandQueue) &&
        xQueueReceive(autofocusQueue, &request, 0) == pdTRUE) {
      if (device)
        runWithRetry(PTP_OC_PANASONIC_AF_AE, PANASONIC_AF_ONE_SHOT,
                     autofocusQueue);
      else
        Serial.println("[GH5] Not connected, AF dropped");
    }

    if (device && millis() - lastStatusMs >= STATUS_INTERVAL_MS) {
      refreshStatus();
      lastStatusMs = millis();
    }
  }
}

void initTrigger() {
  const usb_host_config_t hostConfig = {.skip_phy_setup = false,
                                        .intr_flags = ESP_INTR_FLAG_LEVEL1};
  ESP_ERROR_CHECK(usb_host_install(&hostConfig));

  usb_host_client_config_t clientConfig = {};
  clientConfig.max_num_event_msg = 5;
  clientConfig.async.client_event_callback = onClientEvent;
  ESP_ERROR_CHECK(usb_host_client_register(&clientConfig, &client));

  commandQueue = xQueueCreate(1, sizeof(bool));
  autofocusQueue = xQueueCreate(1, sizeof(bool));
  bool hasQueues = commandQueue && autofocusQueue;
  for (QueueHandle_t &queue : exposureQueues) {
    queue = xQueueCreate(1, sizeof(uint32_t));
    hasQueues = hasQueues && queue;
  }
  if (!hasQueues ||
      xTaskCreate(usbTask, "gh5_usb", 4096, nullptr, 5, nullptr) != pdPASS) {
    Serial.println("[FATAL] USB task init failed!");
    abort();
  }
  Serial.println("[Trigger] USB host ready");
}

static void queueCommand(bool start) { xQueueOverwrite(commandQueue, &start); }

void triggerOn() { queueCommand(true); }
void triggerOff() { queueCommand(false); }
void triggerAutofocus() {
  const bool request = true;
  xQueueOverwrite(autofocusQueue, &request);
}
CameraStatus getCameraStatus() {
  return {isConnected,
          isRecording,
          isRecVerified,
          exposureValues[EXPOSURE_ISO],
          exposureValues[EXPOSURE_SHUTTER],
          (uint8_t)exposureValues[EXPOSURE_APERTURE],
          (uint8_t)exposureValues[EXPOSURE_WHITE_BALANCE]};
}
bool isRecordingInterrupted() { return isRecInterrupted; }
void setExposure(ExposureSetting setting, uint32_t value) {
  xQueueOverwrite(exposureQueues[setting], &value);
}
