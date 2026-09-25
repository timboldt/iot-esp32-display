#pragma once

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <stdint.h>

// Draws a large numeric counter, centered within the given rectangle.
void draw_counter(Adafruit_GFX *display, int32_t number, int16_t corner_x,
                  int16_t corner_y, int16_t width, int16_t height);

void show_battery_icon(Adafruit_GFX *display, float battery_voltage);