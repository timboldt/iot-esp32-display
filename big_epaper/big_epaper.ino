#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <GxEPD2_BW.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WiFiMulti.h>
#include <stdint.h>

#include <algorithm>

#include "twelvedata.h"
#include "arduino_secrets.h"
#include "graph.h"

const int SLEEP_SECONDS = 6 * 3600;

#define MAX_DISPLAY_BUFFER_SIZE 15000ul  // ~15k is a good compromise
#define MAX_HEIGHT(EPD)                                        \
    (EPD::HEIGHT <= MAX_DISPLAY_BUFFER_SIZE / (EPD::WIDTH / 8) \
         ? EPD::HEIGHT                                         \
         : MAX_DISPLAY_BUFFER_SIZE / (EPD::WIDTH / 8))

#define EPD_BUSY 14
#define EPD_RESET 32
#define EPD_DC 33
#define EPD_CS 15

// Waveshare 4.2" B/W EPD.
GxEPD2_BW<GxEPD2_420, MAX_HEIGHT(GxEPD2_420)> display(GxEPD2_420(EPD_CS, EPD_DC,
                                                                 EPD_RESET,
                                                                 EPD_BUSY));

WiFiMulti wifi;

// Target date for the countdown.
const int TARGET_YEAR = 2027;
const int TARGET_MONTH = 3;
const int TARGET_DAY = 26;

// Days since the civil epoch (1970-01-01) for a given Gregorian date.
// http://howardhinnant.github.io/date_algorithms.html#days_from_civil
static long days_from_civil(int y, int m, int d) {
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}

float battery_voltage() {
    float raw = analogRead(BATT_MONITOR);
    // 50% voltage divider with a 3.3V reference and 4096 divisions.
    return raw * 2.0 * 3.3 / 4096;
}

void setup() {
    Serial.begin(115200);

    Serial.println("Connecting to WiFi...");
    WiFi.mode(WIFI_STA);
    wifi.addAP(SECRET_WIFI_SSID, SECRET_WIFI_PASSWORD);
    // wifi.addAP(OPEN_WIFI_SSID);
    while (wifi.run() != WL_CONNECTED) {
        Serial.print(">");
        delay(1000);
    }
    Serial.println("Connected.");

    Serial.println("Initializing display...");
    display.init();

    Serial.println("Syncing time via NTP...");
    setup_ntp_time();

    pinMode(LED_BUILTIN, OUTPUT);
}

void loop() {
    digitalWrite(LED_BUILTIN, HIGH);

    WiFiClientSecure* client = new WiFiClientSecure;
    if (client) {
        client->setInsecure();  // skip verification
    } else {
        Serial.println("Failed to create TCP client.");
    }

    Serial.println("Writing to display...");
    display.firstPage();
    display.fillScreen(GxEPD_WHITE);

    int32_t days_remaining = 0;
    int year, month, day;
    if (get_date(&year, &month, &day)) {
        days_remaining = days_from_civil(TARGET_YEAR, TARGET_MONTH, TARGET_DAY) -
                         days_from_civil(year, month, day);
    }
    Serial.printf("Days remaining: %ld\r\n", (long)days_remaining);

    const char* target_months[] = {"", "January", "February", "March", "April",
                                   "May",  "June",  "July",   "August",
                                   "September", "October", "November", "December"};
    String caption = "days until " + String(target_months[TARGET_MONTH]) + " " +
                     String(TARGET_DAY) + ", " + String(TARGET_YEAR);
    draw_counter(&display, days_remaining, caption, 0, 0, display.width(),
                display.height());

    show_battery_icon(&display, battery_voltage());

    if (display.nextPage()) {
        Serial.println(
            "Display buffer is too small. Doesn't fit on single page.");
    }
    display.hibernate();
    Serial.println("Write to display complete.");

    digitalWrite(LED_BUILTIN, LOW);

    //
    // Power down.
    //
    pinMode(NEOPIXEL_I2C_POWER, OUTPUT);
    digitalWrite(NEOPIXEL_I2C_POWER, LOW);
    esp_sleep_enable_timer_wakeup(SLEEP_SECONDS * 1000000ULL);
    esp_deep_sleep_start();

    // we never reach here
    delay(3 * 60 * 1000);
}
