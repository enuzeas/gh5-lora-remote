# GH5 Multicam Wireless Sync System: Technical Documentation

## 1. System Overview
The GH5 Multicam Wireless Sync System is a polling-based remote control solution designed to synchronize the recording status of up to 8 Panasonic GH5 cameras. It uses LoRa (Long Range) wireless communication to ensure reliable trigger synchronization in challenging RF environments.

- **System Architecture**: Master-Slave (Star Topology)
- **Protocol**: Master-driven sequential polling
- **Host Hardware**: Heltec WiFi LoRa 32 V3 (ESP32-S3 + SX1262)

## 2. Hardware Specifications (Heltec V3)
- **MCU**: ESP32-S3-P4 (Dual-core, WiFi/BT)
- **LoRa Chip**: Semtech SX1262
- **Display**: 0.96 inch 128x64 OLED (SSD1306 via I2C)
- **GPIO Mapping**:
  - **VEXT Control**: GPIO 36 (Low = Power ON)
  - **OLED Reset**: GPIO 21
  - **OLED I2C**: SDA (17), SCL (18)
  - **LoRa DIO1 (IRQ)**: Standard mapped via `Mcu.begin()`

## 3. Communication Protocol
To avoid packet collisions, only the slave being polled replies.
- **Cycle Duration**: about 1.4 seconds with 3 active slaves, 2.5 seconds with 8 (calculated at SF9). Responding slaves are polled every cycle; only one silent slave is probed per cycle
- **Command Packet (Master -> Slave)**: 6 Bytes
  - Header (0xAA) | Command | Target ID | Sequence | CRC-16 (seeded with the set ID, `src/packet_crc.h`)
- **Exposure Packet (Master -> Slave)**: 10 Bytes
  - Header (0xAA) | Command (0x04 ISO, 0x05 Shutter, 0x06 Aperture, 0x08 White balance in K) | Target ID | Sequence | Value (4B LE) | CRC-16
- Commands other than POLL are sent 3 times with the same sequence; slaves run them once.
- **ACK Packet (Slave -> Master)**: 12 Bytes
  - Header (0x55) | Slave ID | Sequence | Flags (REC 0x01, USB 0x02, REC verified 0x04) | ISO (2B) | Shutter (2B) | Aperture (1B) | White balance (1B, K/100, 1 = auto, 2 = preset) | CRC-16 (shared definition: `src/ack_packet.h`)

## 4. Critical Technical Fixes (V3 Migration)

### 4.1 Radio API Migration
Previous versions used the legacy `Heltec.LoRa` API. Heltec V3 hardware requires the newer Semtech `Radio` API (`LoRaWan_APP.h`) to interface with the SX1262 chip.
- **Fix**: Refactored `lora_comm.cpp` to use the event-based `RadioEvents` callback architecture.

### 4.2 Mcu.begin() and IRQ Routing
The SX1262 requires explicit pin and interrupt routing.
- **ISSUE**: `Radio.IrqProcess()` never triggered because the DIO1 interrupt was not mapped.
- **FIX**: Added `Mcu.begin(HELTEC_BOARD, SLOW_CLK_TPYE);` as the first step of initialization.

### 4.3 Transmission Time-on-Air (SF9)
- **ISSUE**: Master/Slave would abort transmission after 50ms, but LoRa SF9 packets take ~80-160ms to transmit.
- **FIX**: Increased the `txDone` wait loop timeout to **300ms** to ensure complete physical layer transmission.

### 4.4 Physical Layer RSSI (Physical vs scans)
- **ISSUE**: RSSI displayed channel noise floor (-94dBm) instead of actual signal strength.
- **FIX**: Extracted `lastRxRssi` directly from the `OnRxDone` interrupt callback, providing accurate signal strength (e.g., -11dBm at short range).

## 5. UI & Features
### Master UI
- 8-cell grid displaying connection status (LIVE/LOST) and recording state for each slave.
- Global command buttons (REC/STOP).

### Slave UI
- **CH Number**: Displays assigned ID.
- **RSSI Indicator**: Real-time signal strength from the Master.
- **REC Status**: Large central indicator (● REC, STBY, REC?, NO CAM).

## 6. Build & Setup
Use **PlatformIO** with the following environment flags:
- `WIFI_LORA_32_V3`
- `ACTIVE_REGION=LORAMAC_REGION_KR920`

## 7. Slave Deployment Guide (Multiple Units)
To deploy multiple slave units (up to 8), you must assign a unique ID to each device before uploading the firmware.

### 7.1 Assigning Slave ID
The ID is set via a build flag in `slave/platformio.ini`. Change the `MY_SLAVE_ID` value for each unit:
```ini
build_flags =
    ...
    -D MY_SLAVE_ID=1  ; Unit 1
    ; -D MY_SLAVE_ID=2  ; Change to 2 for Unit 2, and so on up to 8
```

### 7.2 Verification after Upload
1. Open the Serial Monitor.
2. Confirm the boot message: `=== GH5 Slave #N ===` (where N is your assigned ID).
3. The Master will automatically start polling this ID in its polling cycle.
4. On the Slave OLED, "CH. N" should appear with the real-time RSSI once communication is established.

## 8. Interference Countermeasures (RF Tuning)
In shooting environments with significant RF noise (e.g., crowded sets, urban areas), use the following tuning strategies. For short ranges (5-60m), **minimizing Time-on-Air** is the best defense against interference.

### 8.1 Strategy: High-Speed & High-Robustness (Recommended for 60m)
- **SF (Spreading Factor): 9 → 7**
    - Reduces packet airtime by ~4x. Short packets are less likely to be hit by intermittent noise.
- **CR (Coding Rate): 4/7 → 4/8**
    - Increases parity bits to maximum. Allows the radio to recover packets even if parts of the data are corrupted by noise.
- **Preamble Length: 8 → 12 or 16**
    - Helps the receiver synchronize more reliably in a noisy background.

### 8.2 Strategy: Frequency Hopping
If consistent interference is found on the default frequency, move to a cleaner channel within 922.1–923.3 MHz (the 14 dBm EIRP part of KR920; 920.9–921.9 MHz is limited to 10 dBm). Change both `config.h` files:
- **Default**: 922.9 MHz
- **Option A**: 923.1 MHz
- **Option B**: 923.3 MHz

### 8.3 TX Power
- Keep **12 dBm** (about 14 dBm EIRP with a 2 dBi antenna). Do not raise it to gain range; improve antenna placement first.
- Listen-before-talk (`src/channel_sense.h`) uses the LoRaWAN KR920 defaults: -65 dBm threshold, 6 ms sensing. Weaker signals are not detected.
