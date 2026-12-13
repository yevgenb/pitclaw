#pragma once

#include <lvgl.h>

// Small, flash-resident glyph subsets shared by the device and SDL simulator.
LV_FONT_DECLARE(ember_digits_66)
LV_FONT_DECLARE(ember_digits_44)
LV_FONT_DECLARE(ember_digits_38)
LV_FONT_DECLARE(ember_text)
LV_FONT_DECLARE(ember_caption)
LV_FONT_DECLARE(ember_symbols)

namespace Ember {
constexpr auto Flame = "\uE0D2";
constexpr auto Timer = "\uE1E0";
constexpr auto Wifi = "\uE1AE";
constexpr auto WifiOff = "\uE1AF";
constexpr auto Right = "\uE06F";
constexpr auto Settings = "\uE154";
constexpr auto Chart = "\uE2A5";
constexpr auto Thermometer = "\uE186";
constexpr auto Sliders = "\uE29A";
constexpr auto NewSession = "\uE081";
constexpr auto Info = "\uE0F9";
constexpr auto Pot = "\uE584";
constexpr auto Pause = "\uE07F";
constexpr auto Fan = "\uE379";
constexpr auto Wind = "\uE1B0";
constexpr auto Pencil = "\uE1F9";
constexpr auto Chevron = "\uE06F";

const lv_font_t* timerFont();
void drawDial(lv_event_t* event);
} // namespace Ember
