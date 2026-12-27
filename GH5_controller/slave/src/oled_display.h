#pragma once
#include "../../src/ack_packet.h"
#include <Arduino.h>

void initDisplay();
void updateDisplay(uint8_t channel, int16_t rssi, const CameraStatus &status);
