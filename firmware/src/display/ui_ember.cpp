#include "ui_ember.h"
#include "ui_state.h"
#include "ui_colors.h"
#include <math.h>

namespace Ember {
// Reuse Inter's bitmaps. Center each digit in the width of the widest
// numeral, with unkerned colons so the separators never move.
const lv_font_t* timerFont() {
    static const lv_font_t font = [] {
        lv_font_t result = ember_text;
        result.get_glyph_dsc = [](const lv_font_t*, lv_font_glyph_dsc_t* glyph,
                                  uint32_t letter, uint32_t) {
            if (!ember_text.get_glyph_dsc(&ember_text, glyph, letter, 0)) return false;
            if (letter >= '0' && letter <= '9') {
                glyph->adv_w = 11;
                glyph->ofs_x = (11 - glyph->box_w) / 2;
            }
            return true;
        };
        return result;
    }();
    return &font;
}

// Draw directly into LVGL's partial display buffer, with no dial-sized canvas.
void drawDial(lv_event_t* event) {
    auto obj = static_cast<lv_obj_t*>(lv_event_get_target(event));
    auto layer = lv_event_get_layer(event);
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    const bool compact = lv_area_get_height(&area) < 200;
    const int radius = compact ? 79 : 104;
    const lv_point_t center = {area.x1 + 115, area.y1 + (compact ? 88 : 116)};
    constexpr int start = 138, sweep = 264;
    // Use the same Fahrenheit scale for both unit modes. Leave headroom for overshoot.
    const float limit = fmaxf(325, ceilf((ui_state.setpoint + 25) / 50) * 50);
    const int measured = ui_state.connected[0] ?
        lroundf(sweep * fminf(1, fmaxf(0, ui_state.temps[0] / limit))) : 0;
    const int target = lroundf(sweep * ui_state.setpoint / limit);
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.center = center;
    arc.width = compact ? 7 : 10;
    arc.radius = radius + arc.width / 2;
    arc.rounded = true;
    arc.color = lv_color_hex(0x37393D);
    arc.start_angle = start;
    arc.end_angle = start + sweep;
    lv_draw_arc(layer, &arc);

    // A full swipe frame is rendered in eight strips. Don't submit arc and
    // tick draw tasks for parts of the dial outside this strip.
    const auto& strip = layer->buf_area;
    auto visible = [&](const lv_area_t& bounds) {
        return bounds.y1 <= strip.y2 && bounds.y2 >= strip.y1 &&
               bounds.x1 <= strip.x2 && bounds.x2 >= strip.x1;
    };
    // Overlapping round caps hide seams between successive shades.
    for (int offset = 0; offset < measured; offset += 10) {
        arc.start_angle = start + offset;
        arc.end_angle = start + LV_MIN(offset + 10, measured);
        lv_area_t bounds;
        lv_draw_arc_get_area(center.x, center.y, arc.radius, arc.start_angle,
                             arc.end_angle, arc.width, arc.rounded, &bounds);
        if (!visible(bounds)) continue;
        arc.color = lv_color_mix(lv_color_hex(0xFFBB66), lv_color_hex(0xFA5529),
                                 LV_MIN(255, offset * 255 / 190));
        lv_draw_arc(layer, &arc);
    }
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    auto radial = [&](int angle, int inner, int outer) {
        const int x = lv_trigo_cos(angle), y = lv_trigo_sin(angle);
        line.p1 = {center.x + inner * x / LV_TRIGO_SIN_MAX, center.y + inner * y / LV_TRIGO_SIN_MAX};
        line.p2 = {center.x + outer * x / LV_TRIGO_SIN_MAX, center.y + outer * y / LV_TRIGO_SIN_MAX};
        lv_area_t bounds = {LV_MIN(line.p1.x, line.p2.x) - line.width,
                            LV_MIN(line.p1.y, line.p2.y) - line.width,
                            LV_MAX(line.p1.x, line.p2.x) + line.width,
                            LV_MAX(line.p1.y, line.p2.y) + line.width};
        if (visible(bounds)) lv_draw_line(layer, &line);
    };
    for (int i = 0; i <= 50; ++i) {
        const int offset = (i * sweep + 25) / 50;
        const bool major = i % 5 == 0;
        line.width = major ? 2 : 1;
        line.color = measured && offset <= measured ? lv_color_hex(0xE8935D) : lv_color_hex(0x56595D);
        const int outer = radius - (compact ? 8 : 11);
        radial(start + offset, outer - (major ? 8 : 4), outer);
    }
    line.color = lv_color_hex(0xFFF4DF);
    line.width = 3;
    line.round_start = line.round_end = true;
    radial(start + target, radius - 8, radius + 8);
}
} // namespace Ember
