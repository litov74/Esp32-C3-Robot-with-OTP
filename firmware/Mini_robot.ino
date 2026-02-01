#include <Arduino.h>
#include "display_ui.h"
#include "time_sync.h"
#include "totp.h"

DeviceStatus status = STATUS_BOOT;
static DeviceStatus lastStatus = STATUS_NO_TIME;

uint32_t lastOtp = 0;

void setup() {
  Serial.begin(115200);
  delay(200);

  setenv("TZ", "UTC0", 1);
  tzset();

  displayInit();
  totpInit();

  status = STATUS_WAIT_PC;
}


void loop() {
  if (handleTimeFromSerial()) {
    status = STATUS_READY;
  }

  time_t now = time(nullptr);

  Serial.print("TIME NOW: ");
  Serial.println(now);

  if (!timeIsValid()) {
    status = STATUS_WAIT_PC;
  }

  if (status != lastStatus) {
    displayStatus(status);
    lastStatus = status;
  }

  if (status != STATUS_READY) {
    delay(100);
    return;
  }

  uint32_t otp = getTOTP(now);
  displayOTP(otp, now, status);

  delay(200);
}

