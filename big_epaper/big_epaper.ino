#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <GxEPD2_BW.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WiFiMulti.h>
#include <stdint.h>
#include <time.h>

#include <algorithm>

#include "twelvedata.h"
#include "arduino_secrets.h"
#include "graph.h"

// Local hour (0-23) at which the display should refresh once per day.
const int REFRESH_HOUR = 3;
// If we wake up within this many seconds of today's REFRESH_HOUR, treat
// today's refresh as already handled and schedule for tomorrow instead.
// Guards against clock/timer jitter causing a second wake shortly after
// the first (e.g. waking at 2:59:50 and then again at 3:00:00).
const long REFRESH_JITTER_GUARD_SECONDS = 30 * 60;
// If the update fails (e.g. couldn't get the time/date), retry sooner
// instead of waiting a full day.
const long RETRY_SECONDS = 3600;

// Seconds to sleep until the next REFRESH_HOUR:00:00 local time.
// Falls back to a plain 24h interval if the local clock isn't available.
static long seconds_until_next_refresh() {
    struct tm now_tm;
    if (!getLocalTime(&now_tm, 1000)) {
        return 24 * 3600;
    }

    time_t now = mktime(&now_tm);

    struct tm target_tm = now_tm;
    target_tm.tm_hour = REFRESH_HOUR;
    target_tm.tm_min = 0;
    target_tm.tm_sec = 0;
    time_t target = mktime(&target_tm);

    if (target - now < REFRESH_JITTER_GUARD_SECONDS) {
        target_tm.tm_mday += 1;
        target = mktime(&target_tm);
    }

    return (long)(target - now);
}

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
    bool update_ok = get_date(&year, &month, &day);
    if (update_ok) {
        days_remaining = days_from_civil(TARGET_YEAR, TARGET_MONTH, TARGET_DAY) -
                         days_from_civil(year, month, day);
    }
    Serial.printf("Days remaining: %ld\r\n", (long)days_remaining);

    draw_counter(&display, days_remaining, 0, 0, display.width(),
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
    long sleep_seconds =
        update_ok ? seconds_until_next_refresh() : RETRY_SECONDS;
    Serial.printf("Sleeping for %ld seconds.\r\n", sleep_seconds);
    esp_sleep_enable_timer_wakeup((uint64_t)sleep_seconds * 1000000ULL);
    esp_deep_sleep_start();

    // we never reach here
    delay(3 * 60 * 1000);
}
