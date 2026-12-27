# GH5 무선 녹화 조종기 (LoRa)

![CI](https://github.com/enuzeas/gh5-lora-remote/actions/workflows/ci.yml/badge.svg)

조종기 1대로 Panasonic GH5를 **최대 8대**까지 무선으로 녹화하고, 각 카메라가 실제로 녹화 중인지 화면으로 확인하는 장비입니다. Heltec WiFi LoRa 32 V3 보드로 만듭니다.

*Wireless REC/STOP, exposure and one-shot AF control for up to 8 Panasonic GH5 cameras over LoRa, with recording status read back from each camera.*

```mermaid
graph LR
    M["조종기 (마스터)<br/>버튼 6개 + 화면"] <-- "LoRa 922.9MHz" --> S1["슬레이브 1"]
    M <--> S2["슬레이브 2"]
    M <--> S8["슬레이브 ... 8"]
    S1 -- USB --> C1["GH5"]
    S2 -- USB --> C2["GH5"]
    S8 -- USB --> C8["GH5"]
```

## 할 수 있는 일

- **녹화 시작 / 정지**: 전체 또는 카메라 한 대씩
- **노출 조절**: ISO, 셔터스피드, 조리개
- **초점**: AF 1회
- **녹화 확인**: 카메라에서 읽은 실제 상태를 표시하고, 녹화가 중단되면 경고
- **탈리 LED**: 카메라마다 녹화 중 표시

![조종기 화면 예시](./GH5_controller/docs/oled_ui_mockup.png)

## 문서

| 문서 | 내용 |
|---|---|
| [작동 매뉴얼](./GH5_controller/docs/MANUAL.md) ([PDF](./GH5_controller/docs/MANUAL.pdf)) | 촬영 준비, 버튼 조작, 화면 읽는 법 |
| [배선 설명서](./GH5_controller/docs/WIRING.md) ([PDF](./GH5_controller/docs/WIRING.pdf)) | 부품, 납땜, 켜기 전 점검 |
| [개발 문서](./GH5_controller/docs/README.md) ([PDF](./GH5_controller/docs/README.pdf)) | 통신 방식, 부품 가격, 시험 기록 |
| [기술 메모](./GH5_controller/TECHNICAL_DOC.md) (영어) | Heltec V3 관련 수정 내용, 무선 조정 |

## 처음 만들 때

**준비물**: Heltec WiFi LoRa 32 V3(863~928MHz) 보드를 조종기용 1개와 카메라마다 1개씩, 그리고 [배선 설명서](./GH5_controller/docs/WIRING.md)의 부품.

> ⚠️ **안테나를 끼우기 전에는 전원을 켜지 마세요.** 무선 칩이 손상될 수 있습니다.

1. [PlatformIO](https://platformio.org/)를 설치하고 이 저장소를 받습니다.
2. **조종기** 보드를 연결하고 펌웨어를 올립니다.
   ```bash
   cd GH5_controller
   pio run -e master -t upload
   ```
3. **슬레이브**는 보드마다 `GH5_controller/slave/platformio.ini`의 `MY_SLAVE_ID`를 1~8 중 겹치지 않는 번호로 바꾸고 올립니다.
   ```bash
   cd GH5_controller/slave
   pio run -e slave -t upload
   ```
4. [배선 설명서](./GH5_controller/docs/WIRING.md)대로 조립하고 점검합니다.
5. GH5의 USB 모드를 **`PC(Tether)`** 로 바꾸고, 슬레이브의 **USB-A 소켓**에 데이터 케이블로 연결합니다.

보드를 여러 개 연결했다면 `--upload-port`로 포트를 지정하세요. 조종기와 슬레이브에는 **같은 버전의 펌웨어**를 올려야 합니다.

### 다른 세트와 함께 쓴다면 세트 번호 바꾸기

세트 번호(`NET_ID`)가 같은 장비가 가까이 있으면 **서로의 카메라를 조작할 수 있습니다.** 조종기와 모든 슬레이브의 `platformio.ini`에서 `build_flags` 아래에 같은 줄을 추가하고 다시 올리세요. 값은 세트마다 다르게 정합니다.

```ini
    -D NET_ID=0x1234
```

혼선을 막는 번호이며, 고의적인 조작을 막는 보안 기능은 아닙니다.

## 전원

| | 전원 | 연결하는 곳 |
|---|---|---|
| 조종기 | LiPo 3.7V | 보드의 배터리 단자 (USB-C로 충전) |
| 슬레이브 | 외장 5V. 적은 전류에서도 꺼지지 않는 보조배터리 | 보드의 USB-C |

- **9V나 12V를 보드에 직접 넣지 마세요.** 보드가 망가질 수 있고, 슬레이브의 5V는 카메라 USB로도 이어집니다. 9V/12V 배터리를 쓰려면 5V로 낮추는 컨버터를 거쳐 USB-C에 연결합니다.
- **전압을 높여도 통신 거리는 늘지 않습니다.** 보드가 3.3V로 낮춰 쓰고, 송신 출력은 펌웨어 설정으로 정해집니다.
- 슬레이브에는 LiPo를 꽂지 마세요. 카메라 쪽에 5V가 나오지 않습니다.
- LiPo는 꽂기 전에 극성(+ / −)을 확인하세요.

## 통신 거리와 안정성

실외 **약 100m에서 49회 모두 응답**했습니다(-82dBm). 설계 목표인 300m는 아직 시험하지 않았습니다. 조종기에 표시되는 신호가 **-80dB보다 강한 자리**에서 쓰는 것을 권합니다.

명령이 빠지지 않도록 다음을 적용했습니다.

- **에러 정정(FEC 4/7)**: 전송 중 깨진 일부 비트를 수신 쪽에서 복구
- **오류 검사(CRC)**: 복구하지 못한 패킷은 버려 잘못된 명령을 막음
- **3회 반복 전송**: 하나만 도착해도 실행하고, 중복 실행은 하지 않음
- **REC / STOP 재전송**: 카메라 상태가 명령과 다르면 약 15초 동안 다시 전송
- **송신 전 채널 확인(LBT)**: 다른 강한 신호가 있으면 기다렸다가 전송

무선이 끊겨도 카메라는 녹화를 계속합니다. 거리를 늘리려면 먼저 안테나를 높이 달고 몸이나 금속에서 떼어 보세요. 송신 출력은 국내 기준(안테나 포함 약 14dBm)에 맞춘 값이므로 올리지 마세요.

## 슬레이브에 `NO CAM`이 계속 나올 때

1. **조종기가 켜져 있는지** 확인합니다. 슬레이브 화면은 조종기 신호를 받을 때만 바뀝니다.
2. GH5가 켜져 있고 USB 모드가 **`PC(Tether)`** 인지 확인합니다.
3. 충전 전용이 아닌 **데이터 케이블**인지 확인합니다.
4. GH5를 보드의 USB-C가 아닌 **USB-A 소켓**에 꽂았는지 확인합니다.
5. 그래도 안 되면 소켓의 5V와 D+(GPIO20) / D−(GPIO19) 배선을 점검합니다.

다른 증상은 [작동 매뉴얼 7장](./GH5_controller/docs/MANUAL.md#7-문제가-생겼을-때)에 있습니다.

## 시험 현황 (2026년 12월)

조종기 1대, 슬레이브 1대, GH5 1대로 시험했습니다.

| 항목 | 상태 |
|---|---|
| 녹화 시작 / 정지, 상태 확인, 탈리 LED | ✅ 확인 |
| ISO, 셔터스피드, 조리개, AF 1회 | ✅ 확인 |
| 카메라 2대 이상 동시 사용 | ⬜ 미확인 |
| 2시간 이상 연속 녹화 | ⬜ 미확인 |
| 300m 거리 | ⬜ 미확인 |
| 조종기 배터리 사용 시간 | ⬜ 미확인 |

> ⚠️ **녹화 중에는 REC을 다시 누르지 마세요.** 시험 중 녹화가 멈춘 기록이 있으며 원인은 아직 모릅니다. 중요한 촬영에서는 카메라나 모니터로도 녹화를 확인하세요.

## License

[MIT License](./LICENSE)
