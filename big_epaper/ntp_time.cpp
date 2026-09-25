#include "ntp_time.h"

#include <time.h>

// America/Los_Angeles, including DST rules.
static const char* TIME_ZONE = "PST8PDT,M3.2.0,M11.1.0";

void setup_ntp_time() {
    configTzTime(TIME_ZONE, "pool.ntp.org", "time.nist.gov");

    struct tm timeinfo;
    if (!getLocalTime(&timeinfo, 10000)) {
        Serial.println("Failed to obtain time from NTP.");
    }
}

bool get_date(int* year, int* month, int* day) {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo, 1000)) {
        return false;
    }
    *year = timeinfo.tm_year + 1900;
    *month = timeinfo.tm_mon + 1;
    *day = timeinfo.tm_mday;
    return true;
}
