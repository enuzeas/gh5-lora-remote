#include "oled_display.h"
#include "config.h"
#include "heltec.h"

extern SSD1306Wire screen;

void initDisplay() {
  screen.init();
  screen.flipScreenVertically();
  screen.setFont(ArialMT_Plain_16);
  screen.clear();
  screen.drawString(0, 0, "Initializing...");
  screen.display();
}

void updateDisplay(uint8_t channel, int16_t rssi, const CameraStatus &status) {
  screen.clear();

  // 1. CH 표시
  screen.setFont(ArialMT_Plain_24);
  screen.drawString(0, 0, "CH" + String(channel));

  // 2. RSSI 표시
  screen.setFont(ArialMT_Plain_10);
  screen.drawString(70, 0, "RSSI:");
  screen.setFont(ArialMT_Plain_16);
  screen.drawString(70, 16, String(rssi) + "dB");

  // 3. REC 상태 중앙 크게 표시
  screen.setFont(ArialMT_Plain_24);
  if (!status.isConnected) {
    screen.drawString(0, 40, "NO CAM");
  } else if (!status.isRecVerified) {
    screen.drawString(0, 40, "REC?");
  } else if (status.isRecording) {
    screen.fillCircle(9, 54, 7); // 확인된 녹화만 점을 붙여 REC?와 구분
    screen.drawString(24, 40, "REC");
  } else {
    screen.drawString(0, 40, "STBY");
  }

  screen.display();
}
