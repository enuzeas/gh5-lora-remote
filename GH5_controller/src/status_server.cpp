// ============================================================
// 휴대폰 상태 화면 — 구현
// HTTP는 별도 태스크(코어 0)에서 돌아 LoRa 폴링을 막지 않는다
// ============================================================

#include "status_server.h"
#include "battery.h"
#include "lora_comm.h"
#include "slave_manager.h"
#include "status_json.h"
#include "status_page.h"
#include <Preferences.h>
#include <WiFi.h>
#include <esp_http_server.h>

#define WIFI_CHANNEL 1
#define WIFI_MAX_PHONES 4
#define PASSWORD_LENGTH 12
#define HTTP_TIMEOUT_S 2 // 끊긴 휴대폰 때문에 끌 때 오래 기다리지 않게

static httpd_handle_t server = nullptr;
static SemaphoreHandle_t jsonLock = nullptr;
static char sharedJson[STATUS_JSON_SIZE] = "";
static char wifiName[16] = "";
static char wifiPassword[PASSWORD_LENGTH + 1] = "";

// 비밀번호는 보드마다 처음 한 번 무작위로 정해 저장한다.
// Wi-Fi가 켜진 뒤에 불러야 esp_random()이 진짜 난수다
static bool loadCredentials() {
  snprintf(wifiName, sizeof(wifiName), "GH5-%04X",
           (unsigned)(ESP.getEfuseMac() >> 32 & 0xFFFF));
  Preferences store;
  if (!store.begin("status", false))
    return false;
  bool isSaved =
      store.getString("password", wifiPassword, sizeof(wifiPassword)) > 0 &&
      strlen(wifiPassword) == PASSWORD_LENGTH;
  if (!isSaved) {
    // 헷갈리는 0 1 i l o는 뺀다
    static const char LETTERS[] = "abcdefghjkmnpqrstuvwxyz23456789";
    for (uint8_t i = 0; i < PASSWORD_LENGTH; i++)
      wifiPassword[i] = LETTERS[esp_random() % (sizeof(LETTERS) - 1)];
    wifiPassword[PASSWORD_LENGTH] = '\0';
    // 저장하지 못하면 다음에 비밀번호가 바뀌므로 켜지 않는다
    isSaved = store.putString("password", wifiPassword) == PASSWORD_LENGTH;
  }
  store.end();
  return isSaved;
}

static esp_err_t sendPage(httpd_req_t *req) {
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  return httpd_resp_send(req, STATUS_PAGE, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t sendStatus(httpd_req_t *req) {
  static char json[STATUS_JSON_SIZE]; // HTTP 태스크 하나만 쓴다
  xSemaphoreTake(jsonLock, portMAX_DELAY);
  memcpy(json, sharedJson, sizeof(json));
  xSemaphoreGive(jsonLock);
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
}

static bool startHttp() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.core_id = 0;
  config.lru_purge_enable = true;
  config.recv_wait_timeout = HTTP_TIMEOUT_S;
  config.send_wait_timeout = HTTP_TIMEOUT_S;
  if (httpd_start(&server, &config) != ESP_OK) {
    server = nullptr;
    return false;
  }
  const httpd_uri_t page = {"/", HTTP_GET, sendPage, nullptr};
  const httpd_uri_t status = {"/status", HTTP_GET, sendStatus, nullptr};
  return httpd_register_uri_handler(server, &page) == ESP_OK &&
         httpd_register_uri_handler(server, &status) == ESP_OK;
}

bool startStatusServer() {
  if (!jsonLock)
    jsonLock = xSemaphoreCreateMutex();
  WiFi.persistent(false);
  bool isStarted = jsonLock && WiFi.mode(WIFI_AP) && loadCredentials() &&
                   WiFi.softAP(wifiName, wifiPassword, WIFI_CHANNEL, 0,
                               WIFI_MAX_PHONES);
  if (isStarted) {
    WiFi.setTxPower(WIFI_POWER_11dBm); // 가까이서만 보므로 배터리를 아낀다
    isStarted = startHttp();
  }
  if (!isStarted)
    stopStatusServer();
  Serial.printf("[WIFI] %s\n", isStarted ? "Status page on" : "Start failed");
  return isStarted;
}

void stopStatusServer() {
  if (server)
    httpd_stop(server);
  server = nullptr;
  WiFi.mode(WIFI_OFF);
  Serial.println("[WIFI] Off");
}

bool isStatusServerOn() { return server != nullptr; }

void publishStatus(const EventLog &log) {
  if (!jsonLock)
    return;
  xSemaphoreTake(jsonLock, portMAX_DELAY);
  if (!statusJson(sharedJson, sizeof(sharedJson), getSlave(0), log,
                  batteryPercent(), isChannelBusy(), millis()))
    sharedJson[0] = '\0'; // 잘린 값 대신 비워 휴대폰이 연결 끊김으로 표시하게 한다
  xSemaphoreGive(jsonLock);
}

const char *statusWifiName() { return wifiName; }
const char *statusWifiPassword() { return wifiPassword; }
