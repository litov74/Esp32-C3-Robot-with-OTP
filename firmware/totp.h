#pragma once
#include <Arduino.h>

void totpInit();
uint32_t getTOTP(uint64_t unixTime);
