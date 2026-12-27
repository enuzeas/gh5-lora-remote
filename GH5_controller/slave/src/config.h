#pragma once
// ============================================================
// GH5 슬레이브 설정
// ============================================================

#include <Arduino.h>

// ---------- 슬레이브 ID ----------
#ifndef MY_SLAVE_ID
#define MY_SLAVE_ID 1 // 빌드플래그로 오버라이드: -D MY_SLAVE_ID=N
#endif

// ---------- LoRa 설정 (마스터와 동일) ----------
#define LORA_FREQUENCY 922.9E6
#define LORA_BANDWIDTH 125E3
#define LORA_SPREADING 9
#define LORA_CODING_RATE 7
#define LORA_TX_POWER 12
#define LORA_SYNC_WORD 0x34

// 송신 전 채널 확인 (../../src/channel_sense.h)
// 마스터가 300ms만 기다리고 ACK 전송에 약 170ms가 걸리므로 짧게 잡는다
#define LBT_ACK_WAIT_MS 60

// LoRa 자동 복구: 마스터는 쉬지 않고 폴링하므로 오래 조용하면 다시 초기화한다
#define RADIO_RX_STALE_MS 30000 // 마스터가 꺼진 경우에도 이 주기로 반복된다
#define ACK_FAILURES_MAX 5      // ACK를 연속으로 보내지 못한 횟수

// ---------- GPIO ----------
// GPIO19/20은 GH5 USB 호스트 전용 (trigger.cpp)
#define PIN_STATUS_LED 35 // 내장 LED
#define PIN_TALLY_LED 6   // 외부 탈리 LED (J3-17, 220Ω 직렬, HIGH=켜짐)
#define TALLY_BLINK_MS 500      // 녹화 상태를 확인할 수 없을 때 깜빡임 간격
#define TALLY_FAST_BLINK_MS 200 // 녹화 중 USB가 끊겼을 때 깜빡임 간격

// ---------- 프로토콜 ----------
#define PKT_HEADER_CMD 0xAA
#define CMD_REC 0x01
#define CMD_STOP 0x02
#define CMD_POLL 0x03
#define CMD_SET_ISO 0x04
#define CMD_SET_SHUTTER 0x05
#define CMD_SET_APERTURE 0x06
#define CMD_AUTOFOCUS 0x07
#define CMD_SET_WHITE_BALANCE 0x08
#define DUPLICATE_WINDOW_MS 1000 // 이 시간 안의 같은 seq는 반복 전송으로 본다
#define TARGET_ALL 0x00
#define CMD_PKT_SIZE 6
#define SET_PKT_SIZE 10 // 값 4바이트 포함
// 응답 패킷 형식은 마스터와 공용: ../../src/ack_packet.h
