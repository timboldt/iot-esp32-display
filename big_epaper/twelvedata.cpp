#include "twelvedata.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <time.h>

#include "arduino_secrets.h"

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

size_t fetch_data(WiFiClientSecure* client, const String& symbol,
                  size_t hours, size_t num_vals, float vals[],
                  String* description) {
    *description = "NO DATA";
    if (!client) {
        return 0;
    }

    size_t val_count = 0;
    DynamicJsonDocument doc(32768);

    // Determine appropriate interval based on hours requested
    String interval;
    int outputsize = num_vals;

    if (hours <= 24) {
        interval = "1h";
        outputsize = min((int)num_vals, (int)hours);
    } else if (hours <= 24 * 7) {
        interval = "4h";
        outputsize = min((int)num_vals, (int)(hours / 4));
    } else if (hours <= 24 * 30) {
        interval = "1day";
        outputsize = min((int)num_vals, (int)(hours / 24));
    } else {
        interval = "1day";
        outputsize = min((int)num_vals, (int)(hours / 24));
    }

    // Limit to reasonable size
    if (outputsize > 300) outputsize = 300;

    // Convert symbol format if needed (e.g., "BTC/USD" stays as is, "TSLA" stays as is)
    String api_symbol = symbol;

    HTTPClient https;
    const String url = "https://api.twelvedata.com/time_series?symbol=" +
                       api_symbol + "&interval=" + interval +
                       "&outputsize=" + String(outputsize) +
                       "&apikey=" TWELVEDATA_API_KEY;

    Serial.printf("HTTP GET %s\r\n", url.c_str());

    if (https.begin(*client, url)) {
        int httpCode = https.GET();
        if (httpCode > 0) {
            Serial.printf("HTTP GET... code: %d\r\n", httpCode);

            if (httpCode == HTTP_CODE_OK ||
                httpCode == HTTP_CODE_MOVED_PERMANENTLY) {
                DeserializationError error =
                    deserializeJson(doc, https.getString());

                if (error) {
                    Serial.print("Could not parse data from HTTP request: ");
                    Serial.println(error.c_str());
                    return 0;
                }

                // Check for API error
                if (doc.containsKey("status") && doc["status"] == "error") {
                    Serial.printf("API error: %s\r\n", doc["message"].as<const char*>());
                    return 0;
                }

                JsonArray values = doc["values"];
                if (!values.isNull()) {
                    val_count = min(num_vals, values.size());
                    // Reverse the array since TwelveData returns newest first
                    for (size_t i = 0; i < val_count; i++) {
                        JsonObject elem = values[val_count - 1 - i];
                        vals[i] = elem["close"].as<float>();
                    }

                    // Get description from metadata
                    if (doc.containsKey("meta")) {
                        *description = doc["meta"]["symbol"].as<String>();
                        if (doc["meta"].containsKey("currency")) {
                            *description += " (" + doc["meta"]["currency"].as<String>() + ")";
                        }
                    } else {
                        *description = api_symbol;
                    }
                }
            }
        } else {
            Serial.printf("HTTPS GET failed, error: %s\r\n",
                          https.errorToString(httpCode).c_str());
        }
        https.end();
    } else {
        Serial.printf("Failed to make HTTP call to %s\r\n", url.c_str());
    }

    return val_count;
}
