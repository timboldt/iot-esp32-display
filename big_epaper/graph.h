#pragma once

#include <Adafruit_GFX.h>
#include <Arduino.h>
#include <stdint.h>

void draw_graph(Adafruit_GFX *display, const String &label, uint16_t line_color,
                int16_t corner_x, int16_t corner_y, int16_t width,
                int16_t height, size_t num_values, float values[]);

// Draws a large numeric counter, centered within the given rectangle, with
// a caption below it.
void draw_counter(Adafruit_GFX *display, int32_t number, const String &caption,
                  int16_t corner_x, int16_t corner_y, int16_t width,
                  int16_t height);

void show_battery_icon(Adafruit_GFX *display, float battery_voltage);