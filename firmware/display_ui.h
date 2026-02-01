#pragma once
#include <Arduino.h>

enum DeviceStatus {
  STATUS_BOOT,
  STATUS_WAIT_PC,
  STATUS_READY,
  STATUS_NO_TIME
};

void displayInit();
void displayStatus(DeviceStatus s);
void displayOTP(uint32_t otp, uint64_t now, DeviceStatus s);
