#include "graph.h"

#include <Arduino.h>
#include <Fonts/FreeSans9pt7b.h>
#include <GxEPD2_BW.h>

#include <algorithm>

static void get_min_max(size_t num_values, float values[], float *min_val,
                        float *max_val) {
    *min_val = 0.0;
    *max_val = 0.0;
    if (num_values > 0) {
        *min_val = values[0];
        *max_val = values[0];
        for (size_t i = 1; i < num_values; i++) {
            if (values[i] < *min_val) {
                *min_val = values[i];
            }
            if (values[i] > *max_val) {
                *max_val = values[i];
            }
        }
    }
    if (*min_val == *max_val) {
        float middle = *min_val;
        *min_val = middle - 1;
        *max_val = middle + 1;
    }
}

static void draw_sparkline(Adafruit_GFX *display, uint16_t line_color,
                           int16_t corner_x, int16_t corner_y, int16_t width,
                           int16_t height, size_t num_values, float values[]) {
    float min_val, max_val;
    get_min_max(num_values, values, &min_val, &max_val);

    // Draw the line.
    int16_t prev_x = 0;
    int16_t prev_y = 0;
    for (size_t i = 0; i < num_values; i++) {
        int16_t x = i * width / num_values + corner_x;
        int16_t y =
            height -
            round((values[i] - min_val) / (max_val - min_val) * height) +
            corner_y;
        if (i > 0) {
            display->drawLine(prev_x, prev_y, x, y, line_color);
        }
        prev_x = x;
        prev_y = y;
    }
}

void draw_graph(Adafruit_GFX *display, const String &label, uint16_t line_color,
                int16_t corner_x, int16_t corner_y, int16_t width,
                int16_t height, size_t num_values, float values[]) {
    const int16_t padding = 5;

    int16_t fx, fy;
    uint16_t fw, fh;
    display->setFont(&FreeSans9pt7b);
    display->getTextBounds(label, corner_x, corner_y, &fx, &fy, &fw, &fh);
    display->setCursor(corner_x, corner_y + height - padding);
    display->setTextColor(GxEPD_BLACK);
    float last_val = values[num_values - 1];
    if (last_val < 2) {
        display->printf("%s: %.4f", label.c_str(), last_val);
    } else if (last_val < 100) {
        display->printf("%s: %.3f", label.c_str(), last_val);
    } else if (last_val < 1000) {
        display->printf("%s: %.f", label.c_str(), last_val);
    } else {
        display->printf("%s: %.1fK", label.c_str(), last_val / 1000);
    }
    draw_sparkline(display, line_color, corner_x + padding, corner_y + padding,
                   width - padding * 2, height - fh - padding * 3, num_values,
                   values);
}

// Standard seven-segment encodings for digits 0-9. Bit order (LSB first):
// a=top, b=top-right, c=bottom-right, d=bottom, e=bottom-left, f=top-left,
// g=middle.
static const uint8_t SEVEN_SEG_DIGITS[10] = {
    0x3F,  // 0: a b c d e f
    0x06,  // 1: b c
    0x5B,  // 2: a b d e g
    0x4F,  // 3: a b c d g
    0x66,  // 4: b c f g
    0x6D,  // 5: a c d f g
    0x7D,  // 6: a c d e f g
    0x07,  // 7: a b c
    0x7F,  // 8: a b c d e f g
    0x6F,  // 9: a b c d f g
};

// This display is strictly 1-bit (see GxEPD2_BW::drawPixel: any non-black
// color is just treated as white) - there is no hardware grey level. We
// fake a light grey for inactive segments with a sparse dot dither instead.
static const int16_t DITHER_PERIOD = 2;  // draw 1 of every 2x2 pixels: ~25%

static bool dither_hit(int16_t x, int16_t y) {
    return (x % DITHER_PERIOD == 0) && (y % DITHER_PERIOD == 0);
}

static void dither_fill_rect(Adafruit_GFX *display, int16_t x, int16_t y,
                             int16_t w, int16_t h, uint16_t color) {
    for (int16_t yy = y; yy < y + h; yy++) {
        for (int16_t xx = x; xx < x + w; xx++) {
            if (dither_hit(xx, yy)) {
                display->drawPixel(xx, yy, color);
            }
        }
    }
}

static bool point_in_triangle(int16_t px, int16_t py, int16_t x0, int16_t y0,
                              int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
    int32_t d1 = (int32_t)(px - x1) * (y0 - y1) - (int32_t)(x0 - x1) * (py - y1);
    int32_t d2 = (int32_t)(px - x2) * (y1 - y2) - (int32_t)(x1 - x2) * (py - y2);
    int32_t d3 = (int32_t)(px - x0) * (y2 - y0) - (int32_t)(x2 - x0) * (py - y0);
    bool has_neg = (d1 < 0) || (d2 < 0) || (d3 < 0);
    bool has_pos = (d1 > 0) || (d2 > 0) || (d3 > 0);
    return !(has_neg && has_pos);
}

static void dither_fill_triangle(Adafruit_GFX *display, int16_t x0, int16_t y0,
                                 int16_t x1, int16_t y1, int16_t x2, int16_t y2,
                                 uint16_t color) {
    int16_t min_x = std::min(x0, std::min(x1, x2));
    int16_t max_x = std::max(x0, std::max(x1, x2));
    int16_t min_y = std::min(y0, std::min(y1, y2));
    int16_t max_y = std::max(y0, std::max(y1, y2));
    for (int16_t yy = min_y; yy <= max_y; yy++) {
        for (int16_t xx = min_x; xx <= max_x; xx++) {
            if (dither_hit(xx, yy) &&
                point_in_triangle(xx, yy, x0, y0, x1, y1, x2, y2)) {
                display->drawPixel(xx, yy, color);
            }
        }
    }
}

// Draws a horizontal "LED" segment: a bar with pointed (hexagonal) ends,
// centered at (cx, cy), tip-to-tip length `length`, and the given
// thickness. This is the classic digital-clock segment shape, not a plain
// rectangle. Inactive segments are drawn as a light dot-dither "ghost" of
// the segment (see the dither note above), matching how real LED/LCD
// displays show their unlit segments faintly.
static void draw_h_segment(Adafruit_GFX *display, int16_t cx, int16_t cy,
                           int16_t length, int16_t thickness, bool active,
                           uint16_t color) {
    const int16_t ht = thickness / 2;
    const int16_t half_len = length / 2;
    const int16_t x_left_tip = cx - half_len;
    const int16_t x_right_tip = cx + half_len;
    const int16_t x_left_flat = x_left_tip + ht;
    const int16_t x_right_flat = x_right_tip - ht;

    if (active) {
        if (x_right_flat > x_left_flat) {
            display->fillRect(x_left_flat, cy - ht, x_right_flat - x_left_flat,
                              thickness, color);
        }
        display->fillTriangle(x_left_tip, cy, x_left_flat, cy - ht, x_left_flat,
                              cy + ht, color);
        display->fillTriangle(x_right_tip, cy, x_right_flat, cy - ht,
                              x_right_flat, cy + ht, color);
    } else {
        if (x_right_flat > x_left_flat) {
            dither_fill_rect(display, x_left_flat, cy - ht,
                             x_right_flat - x_left_flat, thickness, color);
        }
        dither_fill_triangle(display, x_left_tip, cy, x_left_flat, cy - ht,
                             x_left_flat, cy + ht, color);
        dither_fill_triangle(display, x_right_tip, cy, x_right_flat, cy - ht,
                             x_right_flat, cy + ht, color);
    }
}

// Vertical counterpart of draw_h_segment.
static void draw_v_segment(Adafruit_GFX *display, int16_t cx, int16_t cy,
                           int16_t length, int16_t thickness, bool active,
                           uint16_t color) {
    const int16_t ht = thickness / 2;
    const int16_t half_len = length / 2;
    const int16_t y_top_tip = cy - half_len;
    const int16_t y_bot_tip = cy + half_len;
    const int16_t y_top_flat = y_top_tip + ht;
    const int16_t y_bot_flat = y_bot_tip - ht;

    if (active) {
        if (y_bot_flat > y_top_flat) {
            display->fillRect(cx - ht, y_top_flat, thickness,
                              y_bot_flat - y_top_flat, color);
        }
        display->fillTriangle(cx, y_top_tip, cx - ht, y_top_flat, cx + ht,
                              y_top_flat, color);
        display->fillTriangle(cx, y_bot_tip, cx - ht, y_bot_flat, cx + ht,
                              y_bot_flat, color);
    } else {
        if (y_bot_flat > y_top_flat) {
            dither_fill_rect(display, cx - ht, y_top_flat, thickness,
                             y_bot_flat - y_top_flat, color);
        }
        dither_fill_triangle(display, cx, y_top_tip, cx - ht, y_top_flat,
                             cx + ht, y_top_flat, color);
        dither_fill_triangle(display, cx, y_bot_tip, cx - ht, y_bot_flat,
                             cx + ht, y_bot_flat, color);
    }
}

// Digit proportions, calibrated against the reference 7-segment SVG
// (width 127, height 194.557, segment thickness 31, horizontal segment
// tip-to-tip length 89.73, vertical tip overlapping ~41% of the segment
// thickness past the neighboring horizontal segment's near edge). Segment
// *thickness* is a fraction of digit WIDTH, not height - the vertical and
// horizontal segment lengths, and how far each tucks into its neighbor,
// all follow from that, so digits stay correctly proportioned no matter
// how narrow/wide SEG_WIDTH_FRAC makes them.
static const float SEG_WIDTH_FRAC = 0.42f;       // digit width / height
static const float SEG_THICKNESS_FRAC = 0.244f;  // segment thickness / width
static const float SEG_HORIZ_LEN_FRAC = 0.70f;   // horiz segment len / width
static const float SEG_TUCK_FRAC = 0.41f;  // vert tip overlap into horiz / t

// Draws one seven-segment digit (or '-' for a minus sign) with its top-left
// corner at (x, y) and the given digit height (width follows automatically
// from SEG_WIDTH_FRAC).
static void draw_seven_segment_char(Adafruit_GFX *display, char c, int16_t x,
                                    int16_t y, int16_t digit_h,
                                    uint16_t color) {
    const int16_t w = (int16_t)round(digit_h * SEG_WIDTH_FRAC);
    const int16_t t =
        std::max((int16_t)2, (int16_t)round(w * SEG_THICKNESS_FRAC));

    const int16_t mid_x = x + w / 2;
    const int16_t left_x = x + t / 2;
    const int16_t right_x = x + w - t / 2;

    // Top and bottom horizontal segments sit flush with the digit's top
    // and bottom edges; the middle one is centered.
    const int16_t top_y = y + t / 2;
    const int16_t mid_y = y + digit_h / 2;
    const int16_t bot_y = y + digit_h - t / 2;

    // Each vertical segment's tip overlaps SEG_TUCK_FRAC of the segment
    // thickness past the near edge of the horizontal segment it meets, so
    // the two halves (e.g. top-right and bottom-right) interlock at the
    // middle segment without crossing each other.
    const int16_t tuck = (int16_t)round(t * SEG_TUCK_FRAC);
    const int16_t vert_top_top_tip = top_y + t / 2 - tuck;
    const int16_t vert_top_bot_tip = mid_y - t / 2 + tuck;
    const int16_t vert_bot_top_tip = mid_y + t / 2 - tuck;
    const int16_t vert_bot_bot_tip = bot_y - t / 2 + tuck;
    const int16_t v_len = vert_top_bot_tip - vert_top_top_tip;
    const int16_t vert_top_y = (vert_top_top_tip + vert_top_bot_tip) / 2;
    const int16_t vert_bot_y = (vert_bot_top_tip + vert_bot_bot_tip) / 2;

    const int16_t h_len = (int16_t)round(w * SEG_HORIZ_LEN_FRAC);

    if (c == '-') {
        draw_h_segment(display, mid_x, mid_y, h_len, t, true, color);
        return;
    }
    if (c < '0' || c > '9') {
        return;
    }
    uint8_t segs = SEVEN_SEG_DIGITS[c - '0'];

    // Every segment is drawn - lit ones solid, unlit ones as a faint
    // "ghost", the way a real LED/LCD digit shows its unlit segments.
    draw_h_segment(display, mid_x, top_y, h_len, t, segs & 0x01, color);
    draw_v_segment(display, right_x, vert_top_y, v_len, t, segs & 0x02, color);
    draw_v_segment(display, right_x, vert_bot_y, v_len, t, segs & 0x04, color);
    draw_h_segment(display, mid_x, bot_y, h_len, t, segs & 0x08, color);
    draw_v_segment(display, left_x, vert_bot_y, v_len, t, segs & 0x10, color);
    draw_v_segment(display, left_x, vert_top_y, v_len, t, segs & 0x20, color);
    draw_h_segment(display, mid_x, mid_y, h_len, t, segs & 0x40, color);
}

void draw_counter(Adafruit_GFX *display, int32_t number, int16_t corner_x,
                  int16_t corner_y, int16_t width, int16_t height) {
    // Build the digit string, e.g. "-3" or "42". Every character (digits
    // and the minus sign) occupies the same digit-sized slot.
    bool negative = number < 0;
    String digits = String(negative ? -number : number);
    String chars = negative ? "-" + digits : digits;
    size_t num_chars = chars.length();

    const int16_t margin = 10;
    int16_t avail_w = width - 2 * margin;
    int16_t avail_h = height - 2 * margin;

    const float SPACING_FRAC = 0.12f;  // gap between digits / digit height
    float unit_width =
        num_chars * SEG_WIDTH_FRAC + (num_chars - 1) * SPACING_FRAC;

    int16_t digit_h = avail_h;
    if (unit_width * digit_h > avail_w) {
        digit_h = (int16_t)(avail_w / unit_width);
    }
    int16_t digit_w = (int16_t)round(digit_h * SEG_WIDTH_FRAC);
    int16_t spacing = (int16_t)round(digit_h * SPACING_FRAC);

    float total_width = unit_width * digit_h;
    int16_t cursor_x = corner_x + (int16_t)((width - total_width) / 2);
    int16_t start_y = corner_y + (height - digit_h) / 2;

    for (size_t i = 0; i < num_chars; i++) {
        draw_seven_segment_char(display, chars[i], cursor_x, start_y, digit_h,
                                GxEPD_BLACK);
        cursor_x += digit_w + spacing;
    }
}

void show_battery_icon(Adafruit_GFX *display, float battery_voltage) {
    const uint16_t BATTERY_WIDTH = 10;
    const uint16_t BATTERY_HEIGHT = 15;
    const uint16_t BATTERY_KNOB_WIDTH = 5;
    const uint16_t BATTERY_KNOB_HEIGHT = 3;
    const uint16_t EDGE_OFFSET = 1;

    const float FILL_MAX = BATTERY_HEIGHT;
    const float VOLTAGE_MIN = 3.3f;
    const float VOLTAGE_MAX = 3.8f;
    const uint16_t fill_size =
        min(FILL_MAX, (battery_voltage - VOLTAGE_MIN) /
                          (VOLTAGE_MAX - VOLTAGE_MIN) * FILL_MAX);

    display->fillRect(EDGE_OFFSET, display->height() - fill_size - EDGE_OFFSET,
                      BATTERY_WIDTH, fill_size, GxEPD_BLACK);
    display->drawRect(EDGE_OFFSET, display->height() - FILL_MAX - EDGE_OFFSET,
                      BATTERY_WIDTH, BATTERY_HEIGHT, GxEPD_BLACK);
    display->drawRect(
        EDGE_OFFSET + BATTERY_WIDTH / 2 - BATTERY_KNOB_WIDTH / 2,
        display->height() - BATTERY_HEIGHT - BATTERY_KNOB_HEIGHT - EDGE_OFFSET,
        BATTERY_KNOB_WIDTH, BATTERY_KNOB_HEIGHT, GxEPD_BLACK);
}