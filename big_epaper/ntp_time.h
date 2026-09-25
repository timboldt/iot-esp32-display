#pragma once

#include <Arduino.h>

// Fetches the current local date via NTP. Returns true on success.
bool get_date(int* year, int* month, int* day);

// Configures the ESP32's local clock via NTP for the given timezone. Call
// once after WiFi has connected.
void setup_ntp_time();
