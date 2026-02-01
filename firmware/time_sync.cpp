#include "time_sync.h"
#include <time.h>
#include <sys/time.h>

bool handleTimeFromSerial() {
  static String buffer;

  while (Serial.available()) {
    char c = Serial.read();

    if (c == '\n' || c == '\r') {
      buffer.trim();

      if (buffer == "PING") {
        Serial.println("PONG");
        buffer = "";
        continue;
      }

      if (buffer.startsWith("TIME:")) {
        Serial.println("TIME_OK");
        time_t ts = buffer.substring(5).toInt();

        if (ts > 1700000000) {
          timeval tv = { ts, 0 };
          settimeofday(&tv, nullptr);

          time_t check;
          time(&check);

          Serial.print("TIME SET TO: ");
          Serial.println(check);

          buffer = "";
          return true;
        }
      }
      buffer = "";
    } else {
      buffer += c;
    }
  }
  return false;
}

bool timeIsValid() {
  time_t now = time(nullptr);
  return now > 1700000000;
}
