#pragma once

#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <stdint.h>
#include <vector>

class Config {
   public:
    int16_t days;
    int16_t rows;
    int16_t cols;
    std::vector<String> feeds;
};

// Fetches the current local date via NTP. Returns true on success.
bool get_date(int* year, int* month, int* day);

// Configures the ESP32's local clock via NTP for the given timezone. Call
// once after WiFi has connected.
void setup_ntp_time();

size_t fetch_data(WiFiClientSecure* client, const String& symbol,
                  size_t hours, size_t num_vals, float vals[],
                  String* description);
