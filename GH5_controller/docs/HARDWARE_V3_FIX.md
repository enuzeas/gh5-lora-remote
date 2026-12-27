# Heltec V3 (ESP32-S3) OLED & Serial definitive Fix Guide

마스터(조종기)와 슬레이브(수신기) 모두 안정적인 부팅과 통신을 위해 아래 설정을 공통 적용합니다.

## 1. 전역 설정 (platformio.ini)
시리얼 로그가 무선 업로드 포트(Native USB)가 아닌 CP2102 UART 브릿지로 나오게 강제합니다.
```ini
build_flags =
    -D Class_Wifi_LoRa      ; 라이브러리 매크로 버그 수정
    -D ARDUINO_USB_MODE=0   ; 0: UART 모드, 1: Native USB 모드
    -D ARDUINO_USB_CDC_ON_BOOT=0
```

## 2. 필수 하드웨어 초기화 시퀀스 (main.cpp)
`Heltec.begin()` 함수가 V3 보드에서 먹통을 유발하는 경우가 많으므로, 이를 우회하고 직접 초기화합니다.

### A. OLED 객체 선언 (전역)
```cpp
// 매개변수 순서: 주소, 주파수(400kHz), SDA, SCL, 지오메트리, RST
SSD1306Wire screen(0x3c, 400000, 17, 18, GEOMETRY_128_64, 21);
```

### B. setup() 내 초기화 순서
```cpp
void setup() {
  // 1. 시리얼 시작 (UART0)
  Serial.begin(115200);

  // 2. OLED 하드웨어 깨우기
  pinMode(36, OUTPUT); digitalWrite(36, LOW); // Vext 전원 ON
  pinMode(21, OUTPUT); digitalWrite(21, LOW); delay(50); digitalWrite(21, HIGH); // RST 리셋
  delay(100);

  // 3. OLED 소프트웨어 초기화
  screen.init();
  screen.flipScreenVertically();
  
  // 4. LoRa 수동 초기화 (Heltec.begin 대신)
  Heltec.LoRa.begin(LORA_FREQUENCY, true);
  
  // 기타 서브시스템 초기화...
}
```

## 3. 요약 내용 기록
- **Vext (GPIO 36)**: 슬레이브에 OLED가 없더라도 회로 전력 안정화를 위해 `LOW`(ON)로 설정하는 것을 권장함.
- **RST (GPIO 21)**: OLED 안정적 구동을 위한 필수 트리거.
- **I2C Freq**: 400000(400kHz)을 명시하지 않으면 통신 에러가 발생할 수 있음.
