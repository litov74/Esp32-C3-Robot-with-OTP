#include "display_ui.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

static Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

void displayInit() {
  Wire.begin(7, 8);
  Wire.setClock(400000);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    while (true) {
      delay(1000);
    }
  }

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.display();
}


static const char* statusToStr(DeviceStatus s) {
  switch (s) {
    case STATUS_BOOT:    return "BOOT";
    case STATUS_WAIT_PC:return "WAIT PC";
    case STATUS_READY:  return "READY";
    case STATUS_NO_TIME:return "NO TIME";
    default:            return "UNKNOWN";
  }
}

void displayStatus(DeviceStatus s) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 10);
  display.println("OTP TOKEN");

  display.setCursor(0, 26);
  display.print("Status: ");
  display.println(statusToStr(s));

  if (s == STATUS_WAIT_PC) {
    display.setCursor(0, 42);
    display.println("Send time via USB");
    display.println("TIME:<unix>");
  }

  display.display();
}

void displayOTP(uint32_t otp, uint64_t now, DeviceStatus s) {
  int secondsLeft = 30 - (now % 30);
  int barWidth = map(secondsLeft, 0, 30, 0, SCREEN_WIDTH);

  display.clearDisplay();

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("OTP TOKEN");

  display.setCursor(0, 12);
  display.print("Status: ");
  display.println(statusToStr(s));

  display.setTextSize(2);
  display.setCursor(18, 32);
  display.printf("%06lu", otp);

  display.fillRect(0, 62, barWidth, 2, SSD1306_WHITE);
  display.display();
}
