#pragma once

// Shared color constants for LVGL touchscreen UI.
// Included by ui_init.cpp, ui_update.cpp, and ui_setup_wizard.cpp.

#if !defined(NATIVE_BUILD) || defined(SIMULATOR_BUILD)
#include <lvgl.h>

#define COLOR_BG          lv_color_hex(0x121315)

// Dark grays look brighter on the SC01 Plus than in the SDL preview.
// Keep these fills one RGB565 gray step apart, above the page background.
#if !defined(SIMULATOR_BUILD) || defined(PITCLAW_PANEL_COLORS)
#define COLOR_CARD_BG     lv_color_hex(0x181818)
#define COLOR_SETPOINT_BG lv_color_hex(0x202020)
#define COLOR_BUTTON_BG   lv_color_hex(0x282828)
#else
#define COLOR_CARD_BG     lv_color_hex(0x242527)
#define COLOR_SETPOINT_BG lv_color_hex(0x292A2D)
#define COLOR_BUTTON_BG   lv_color_hex(0x383838)
#endif

#define COLOR_NAV_KEY     lv_color_hex(0x332E40)
#define COLOR_LID_PAUSE   lv_color_hex(0xFFB052)
#define COLOR_NAV_BG      lv_color_hex(0x111111)
#define COLOR_TEXT         lv_color_hex(0xFAF9F7)
#define COLOR_TEXT_DIM     lv_color_hex(0xB8B7B6)
#define COLOR_TEXT_MUTED   lv_color_hex(0x909498)
#define COLOR_TEXT_IDLE    lv_color_hex(0x808488)
#define COLOR_TEXT_VDIM    lv_color_hex(0xB3B3B3)
#define COLOR_ORANGE       lv_color_hex(0xFF873E)
#define COLOR_MEAT1        lv_color_hex(0xFF9986)
#define COLOR_MEAT2        lv_color_hex(0x7CCCCD)
#define COLOR_RED          lv_color_hex(0xFF6B62)
#define COLOR_BLUE         lv_color_hex(0x75B6FF)
#define COLOR_GREEN        lv_color_hex(0x55DD66)
#define COLOR_PURPLE       lv_color_hex(0xB499FF)
#define COLOR_BAR_BG      lv_color_hex(0x333333)
#define COLOR_DANGER      lv_color_hex(0xB3261E)

#endif
