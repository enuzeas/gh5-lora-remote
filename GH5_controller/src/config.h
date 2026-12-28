#pragma once
// ============================================================
// GH5 멀티캠 무선 녹화 제어 시스템 — 공통 설정
// ============================================================

#ifdef ARDUINO // 호스트 테스트에서도 상수를 쓸 수 있게
#include <Arduino.h>
#endif

// ---------- LoRa 설정 ----------
#define LORA_FREQUENCY      922.9E6   // KR920 대역 중 14dBm EIRP 구간 (922.1~923.3 MHz)
#define LORA_BANDWIDTH      125E3     // 125 kHz
#define LORA_SPREADING      9         // SF9 (거리 vs 속도 균형)
#define LORA_CODING_RATE    7         // 4/7
#define LORA_TX_POWER       12        // dBm (안테나 이득 약 2dBi를 더해 14dBm EIRP)
#define LORA_SYNC_WORD      0x34      // 사설 네트워크 동기 워드

// ---------- 마스터 GPIO (조종기) ----------
#define PIN_BTN_REC         2         // REC 버튼 (풀업, LOW=눌림)
#define PIN_BTN_STOP        3         // STOP 버튼
#define PIN_BTN_SEL         4         // SEL 버튼 (카메라 선택)
#define PIN_BTN_MODE        5         // MODE 버튼 (ISO/셔터/조리개/색온도 선택)
#define PIN_BTN_PLUS        6         // + 버튼
#define PIN_BTN_MINUS       7         // - 버튼
#define PIN_STATUS_LED      35        // 내장 LED

// ---------- 배터리 측정 (보드 내장 회로) ----------
#define PIN_BATTERY_ADC     1         // VBAT 분압 입력
#define PIN_BATTERY_CTRL    37        // 분압 회로 ON/OFF
#define BATTERY_DIVIDER_X10 49        // 390k/100k 분압 → 4.9배
#define BATTERY_SAMPLES     16
#define BATTERY_SETTLE_MS   50        // 분압 전압 안정 대기
#define BATTERY_INTERVAL_MS 30000     // 측정 주기
#define BATTERY_LOW_PERCENT 20        // 이하면 부족 경고
#define BATTERY_WARN_CYCLE_MS 10000   // 경고를 이 주기마다
#define BATTERY_WARN_VIEW_MS  2000    // 이 시간 동안 표시 (카메라 상태를 계속 가리지 않도록)

// ---------- 통신 프로토콜 ----------
#define PKT_HEADER_CMD      0xAA      // 명령 패킷 헤더

#define CMD_REC             0x01      // 녹화 시작
#define CMD_STOP            0x02      // 녹화 중지
#define CMD_POLL            0x03      // 상태 폴링
#define CMD_SET_ISO         0x04      // 노출 설정
#define CMD_SET_SHUTTER     0x05
#define CMD_SET_APERTURE    0x06
#define CMD_AUTOFOCUS       0x07      // AF 1회
#define CMD_SET_WHITE_BALANCE 0x08    // 색온도 (K)
#define CMD_REPEATS         3         // 폴링 외 명령 반복 전송 (같은 seq)

#define TARGET_ALL          0x00      // 전체 브로드캐스트
// TARGET 0x01~0x08 = 개별 슬레이브

#define CMD_PKT_SIZE        6         // 명령 패킷 크기 (bytes)
#define SET_PKT_SIZE        10        // 노출 설정 패킷 크기 (값 4바이트 포함)
// 응답 패킷 형식은 ack_packet.h

// ---------- 송신 전 채널 확인 (channel_sense.h) ----------
#define LBT_COMMAND_WAIT_MS 1000      // REC/STOP/노출: 채널이 빌 때까지 최대 대기
#define LBT_POLL_WAIT_MS    100       // 폴링과 반복 전송
#define LBT_POLL_SKIPS_MAX  3         // 폴링을 연속 N회 못 보내면 BUSY 표시
#define BUSY_VIEW_MS        2000      // BUSY 표시 유지 시간

// ---------- LoRa 자동 복구 ----------
// 폴링을 계속 보내므로 이 시간 동안 결과가 없으면 LoRa를 다시 초기화한다
#define RADIO_TX_STALE_MS   10000     // 송신이 한 번도 끝나지 않음
#define RADIO_RX_STALE_MS   30000     // 응답이 하나도 없음 (슬레이브가 모두 꺼진 경우 포함)

// ---------- 폴링 ----------
#define NUM_SLAVES          8         // 슬레이브 수
#define ACK_TIMEOUT_MS      300       // 응답 대기 (ACK 전송만 SF9에서 약 170ms)

// ---------- LOST 판정 ----------
#define LOST_THRESHOLD      3         // 연속 N회 실패 → LOST

// ---------- 버튼 ----------
#define DEBOUNCE_MS         50        // 디바운스
#define LONG_PRESS_MS       1000      // 길게 누름 판정

// ---------- UI ----------
#define AF_VIEW_MS          1500      // AF 전송 표시 유지 시간
#define EXPOSURE_VIEW_MS    8000      // 마지막 조작 후 노출 화면 유지 시간 (GH5 확인까지 표시)
#define WIFI_VIEW_MS        30000     // Wi-Fi 접속 정보 표시 시간 (버튼을 누르면 바로 닫힘)
#define EXPOSURE_SETTLE_MS  3000      // 변경 직후 이 시간 동안은 이전 값일 수 있어 보고를 무시
#define BLINK_INTERVAL_MS   500       // LOST 깜빡임 주기
#define OLED_WIDTH          128
#define OLED_HEIGHT         64
#define GRID_COLS           4
#define GRID_ROWS           2
#define CELL_W              (OLED_WIDTH / GRID_COLS)   // 32px
#define CELL_H              (OLED_HEIGHT / GRID_ROWS)  // 32px

// ---------- 셀렉터 ----------
#define SEL_ALL             0         // 전체 모드
// SEL 1~8 = 개별 카메라
#define SEL_MAX             (NUM_SLAVES)  // 순환 최대값
