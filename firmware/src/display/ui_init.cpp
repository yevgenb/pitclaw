#include "ui_init.h"
#include "ui_update.h"
#include "ui_setup_wizard.h"
#include "ui_damper_setup.h"
#include "ui_colors.h"

#if !defined(NATIVE_BUILD) || defined(SIMULATOR_BUILD)

#include <lvgl.h>
#include <stdio.h>
#include <string.h>
#include <cstring>

static TouchCalibration saved_touch_calibration, active_touch_calibration;
static UiTouchCalibrationCb cb_touch_calibration = nullptr;
void ui_set_touch_calibration(const TouchCalibration& calibration) {
    saved_touch_calibration = calibration.valid() ? calibration : TouchCalibration{};
    active_touch_calibration = saved_touch_calibration;
}
void ui_set_touch_calibration_callback(UiTouchCalibrationCb callback) { cb_touch_calibration = callback; }

#ifndef SIMULATOR_BUILD
#include <PanelLan.h>
#include <esp_heap_caps.h>

// --------------------------------------------------------------------------
// Display driver (hardware)
// --------------------------------------------------------------------------

static PanelLan tft(BOARD_SC01_PLUS);

// Keep both RGB565 strips in aligned, DMA-capable internal RAM.
alignas(4) static uint16_t draw_buf1[DISPLAY_WIDTH * 40];
alignas(4) static uint16_t draw_buf2[DISPLAY_WIDTH * 40];

static void disp_flush_wait_cb(lv_display_t*) {
    tft.waitDMA();
    tft.endWrite();
}

static void disp_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
    uint32_t w = area->x2 - area->x1 + 1;
    uint32_t h = area->y2 - area->y1 + 1;

    // Partial buffers are redrawn before reuse. Swap once in place so the
    // panel can read the strip directly while LVGL renders the other one.
    lv_draw_sw_rgb565_swap(px_map, w * h);
    tft.startWrite();
    tft.pushImageDMA(area->x1, area->y1, w, h,
                     reinterpret_cast<lgfx::swap565_t*>(px_map));
    // LVGL calls the wait callback before the next strip. Close the last
    // transaction here so the display is idle between frames.
    if (lv_display_flush_is_last(disp)) {
        disp_flush_wait_cb(disp);
        lv_display_flush_ready(disp);
    }
}

static void touchpad_read_cb(lv_indev_t* indev, lv_indev_data_t* data) {
    uint16_t touchX, touchY;
    bool touched = tft.getTouch(&touchX, &touchY);

    if (touched) {
        data->state = LV_INDEV_STATE_PRESSED;
        data->point.x = touchX;
        data->point.y = active_touch_calibration.mapY(touchY, DISPLAY_HEIGHT);
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}
#endif // !SIMULATOR_BUILD

#include "ui_styles.h"
#include "ui_ember.h"
#include "ui_state.h"
#include <math.h>
#include <initializer_list>
using UiStyle::Button;

static lv_obj_t* scr_dashboard = nullptr;
static lv_obj_t* scr_graph = nullptr;
static lv_obj_t* scr_settings = nullptr;
static Screen current_screen = Screen::DASHBOARD;
static lv_obj_t *main_screen = nullptr, *pages = nullptr;
static lv_obj_t* lid_progress = nullptr;
static lv_obj_t* pit_card = nullptr;
static lv_obj_t* meat_cards[2] = {};
static lv_obj_t *meat_names[2] = {}, *meat_dots[2] = {}, *meat_chevrons[2] = {};
static lv_obj_t* temp_degrees[3] = {};
static lv_obj_t* settings_content = nullptr;
// All three pages share a narrow, non-interactive swipe indicator.
static constexpr int FOOTER_HEIGHT = 18;
static constexpr int CONTENT_BOTTOM = DISPLAY_HEIGHT - FOOTER_HEIGHT;
static constexpr int ALERT_Y = CONTENT_BOTTOM - 3 - UiStyle::ACTION_HEIGHT;
static constexpr int PAGE_TOP = 46;
static constexpr int PIT_TOP = 47;
static constexpr int SETTINGS_HEIGHT = CONTENT_BOTTOM - PAGE_TOP;
static constexpr int SETTINGS_ROW = SETTINGS_HEIGHT / 4;
static constexpr int SETTINGS_CONTROL = SETTINGS_ROW - 14;
static constexpr int GRAPH_LEGEND_Y = CONTENT_BOTTOM - 3 - 48;
static constexpr int GRAPH_HEIGHT = GRAPH_LEGEND_Y - 7 - PAGE_TOP;
static constexpr int PLOT_WIDTH = 386;
static constexpr int PLOT_HEIGHT = GRAPH_HEIGHT - 44;
static lv_obj_t* graph_panel = nullptr;
static lv_obj_t* graph_legend = nullptr;
static bool alert_active = false;
static bool lid_notice = false;
static lv_obj_t *pit_title = nullptr, *pit_target = nullptr, *outputs = nullptr;
static lv_obj_t *touch_test = nullptr, *touch_dot = nullptr, *touch_coordinates = nullptr, *touch_countdown = nullptr;
static lv_indev_t* touch_test_input = nullptr;
static lv_timer_t* touch_test_timer = nullptr;
static uint32_t touch_test_started = 0;
static unsigned touch_test_taps = 0;
static bool touch_calibration_preview = false;
static lv_obj_t *touch_calibration_button = nullptr, *touch_close_button = nullptr, *touch_hint = nullptr;

lv_obj_t *lbl_wifi_icon = nullptr, *lbl_elapsed = nullptr;
lv_obj_t *lbl_pit_temp = nullptr, *lbl_setpoint = nullptr;
lv_obj_t *lbl_meat1_temp = nullptr, *lbl_meat2_temp = nullptr;
lv_obj_t *lbl_meat1_target = nullptr, *lbl_meat2_target = nullptr;
lv_obj_t *lbl_meat1_est = nullptr, *lbl_meat2_est = nullptr;
lv_obj_t* meat_progress[2] = {};
lv_obj_t *lbl_fan_pct = nullptr, *lbl_damper_pct = nullptr;
lv_obj_t *alert_banner = nullptr, *lbl_alert_text = nullptr, *btn_alert_ack = nullptr;
lv_obj_t *lid_hint = nullptr, *lid_icon = nullptr, *lbl_lid_compact = nullptr;
lv_obj_t *lbl_lid_enabled = nullptr, *btn_lid_toggle = nullptr, *btn_lid_timeout_minus = nullptr, *btn_lid_timeout_plus = nullptr, *lbl_lid_timeout = nullptr;
lv_obj_t *chart_temps = nullptr, *lbl_graph_title = nullptr, *lbl_graph_target = nullptr;
lv_obj_t *graph_target_key = nullptr, *graph_empty = nullptr;
lv_obj_t *graph_keys[3] = {}, *graph_values[3] = {}, *graph_endpoints[3] = {};
lv_chart_series_t *ser_pit = nullptr, *ser_meat1 = nullptr, *ser_meat2 = nullptr, *ser_setpoint = nullptr;
lv_obj_t* graph_y_labels[5] = {};
lv_obj_t* graph_x_labels[3] = {};
lv_obj_t *btn_units_f = nullptr, *btn_units_c = nullptr;
lv_obj_t *btn_fan_only = nullptr, *btn_fan_damper = nullptr, *btn_damper_pri = nullptr;
lv_obj_t *lbl_settings_wifi = nullptr, *lbl_wifi_status = nullptr, *lbl_wifi_ssid = nullptr, *lbl_wifi_ip = nullptr, *lbl_wifi_signal = nullptr;
lv_obj_t *btn_wifi_action = nullptr, *lbl_wifi_action = nullptr;

static lv_obj_t *modal_setpoint = nullptr, *modal_meat = nullptr, *modal_confirm = nullptr;
static lv_obj_t *lbl_modal_sp_value = nullptr, *lbl_modal_meat_value = nullptr;
static lv_obj_t *lbl_modal_meat_title = nullptr, *lbl_sp_range = nullptr, *lbl_meat_range = nullptr;
static constexpr int presets[2][4] = {{225, 250, 275, 300}, {145, 165, 190, 203}};
static lv_obj_t* preset_labels[2][4] = {};
static lv_obj_t *lbl_confirm_title = nullptr, *lbl_confirm_msg = nullptr;
static float modal_sp_value = 225, modal_meat_value = 195;
static uint8_t modal_meat_probe = 1;
static void (*confirm_action_cb)() = nullptr;
static UiSetpointCb cb_setpoint = nullptr;
static UiMeatTargetCb cb_meat_target = nullptr;
static UiAlarmAckCb cb_alarm_ack = nullptr;
static UiLidEnabledCb cb_lid_enabled = nullptr;
static UiLidTimeoutCb cb_lid_timeout = nullptr;
static UiResumeLidCb cb_lid_resume = nullptr;
static UiResumeLidCb cb_lid_open = nullptr;
static UiUnitsCb cb_units = nullptr;
static UiFanModeCb cb_fan_mode = nullptr;
static UiNewSessionCb cb_new_session = nullptr;
static UiFactoryResetCb cb_factory_reset = nullptr;
static UiWifiActionCb cb_wifi_action = nullptr;

void ui_set_callbacks(UiSetpointCb sp, UiMeatTargetCb meat, UiAlarmAckCb ack) {
    cb_setpoint = sp; cb_meat_target = meat; cb_alarm_ack = ack;
}
void ui_set_settings_callbacks(UiUnitsCb units, UiFanModeCb fan, UiNewSessionCb session, UiFactoryResetCb reset) {
    cb_units = units; cb_fan_mode = fan; cb_new_session = session; cb_factory_reset = reset;
}
void ui_set_wifi_callback(UiWifiActionCb cb) { cb_wifi_action = cb; }
void ui_set_lid_callbacks(UiLidEnabledCb enabled, UiResumeLidCb resume, UiResumeLidCb open) {
    cb_lid_enabled = enabled; cb_lid_resume = resume; cb_lid_open = open;
}
void ui_set_lid_timeout_callback(UiLidTimeoutCb callback) { cb_lid_timeout = callback; }

// A single horizontally snapping viewport keeps native vertical scrolling in Settings.
static lv_obj_t* create_page(int column) {
    auto page = lv_tileview_add_tile(pages, column, 0, LV_DIR_HOR);
    lv_obj_remove_style_all(page);
    lv_obj_set_size(page, DISPLAY_WIDTH, DISPLAY_HEIGHT);
    lv_obj_set_pos(page, column * DISPLAY_WIDTH, 0);
    lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(page, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(page, COLOR_BG, 0);
    // The markers show page position. Swipes work across the whole screen.
    constexpr int dotSize = 5, activeWidth = 16, gap = 6;
    int x = (DISPLAY_WIDTH - activeWidth - 2 * (dotSize + gap)) / 2;
    for (int i = 0; i < 3; ++i) {
        const int width = i == column ? activeWidth : dotSize;
        auto dot = UiStyle::box(page, x, CONTENT_BOTTOM + (FOOTER_HEIGHT - dotSize) / 2,
                                width, dotSize, i == column ? COLOR_ORANGE : lv_color_hex(0x68686D), 3);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        x += width + gap;
    }
    return page;
}

static void page_changed(lv_event_t*) {
    auto page = lv_tileview_get_tile_active(pages);
    current_screen = page == scr_graph ? Screen::GRAPH :
                     page == scr_settings ? Screen::SETTINGS : Screen::DASHBOARD;
    ui_refresh_alert_layout();
}

static void page_scroll_begin(lv_event_t* event) {
    // A finger drag has no animation. Only adjust the horizontal snap on release.
    if (auto snap = lv_event_get_scroll_anim(event))
        lv_anim_set_duration(snap, lv_anim_speed_clamped(1000, 150, 280));
}

static void refresh_plot_cache();
static bool plot_valid = false;

// Only two tiles can be visible during a horizontal drag. Render each once,
// then move the pictures instead of running every widget's draw code for
// each LCD strip. The tileview still handles input, snapping and nested lists.
namespace Swipe {
static lv_obj_t* surface;
static lv_draw_buf_t frames[2];
static lv_obj_t* cached[2];
static int offset;
static uint32_t lastMove;

static bool allocate() {
    constexpr size_t size = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t);
#ifdef SIMULATOR_BUILD
    alignas(16) static uint8_t pixels[2 * size];
#else
    auto pixels = static_cast<uint8_t*>(heap_caps_malloc(2 * size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!pixels) return false;
#endif
    for (int i = 0; i < 2; ++i) {
        if (lv_draw_buf_init(&frames[i], DISPLAY_WIDTH, DISPLAY_HEIGHT, LV_COLOR_FORMAT_RGB565,
                             LV_STRIDE_AUTO, pixels + i * size, size) != LV_RESULT_OK) {
#ifndef SIMULATOR_BUILD
            heap_caps_free(pixels);
#endif
            return false;
        }
    }
    return true;
}

static void reset() {
    cached[0] = cached[1] = nullptr;
    if (surface) lv_obj_add_flag(surface, LV_OBJ_FLAG_HIDDEN);
}

static bool capture(int index, lv_obj_t* tile) {
    if (cached[index] == tile) return true;
    if (lv_snapshot_take_to_draw_buf(tile, LV_COLOR_FORMAT_RGB565, &frames[index]) != LV_RESULT_OK)
        return false;
    cached[index] = tile;
    return true;
}

// Prepare at most one expensive image per idle pass. Home participates in
// every swipe. Keep the other buffer free for either neighboring page.
static void warm(lv_timer_t*) {
    if (lv_screen_active() != main_screen || lv_obj_is_scrolling(pages) ||
        lv_obj_is_scrolling(settings_content) || lv_tick_elaps(lastMove) < 120) return;
    for (auto input = lv_indev_get_next(nullptr); input; input = lv_indev_get_next(input))
        if (lv_indev_get_state(input) == LV_INDEV_STATE_PRESSED) return;
    if (!cached[0]) capture(0, scr_dashboard);
    else if (!plot_valid && !lv_obj_has_flag(chart_temps, LV_OBJ_FLAG_HIDDEN)) refresh_plot_cache();
}

static void prepare(lv_event_t*) {
    const int x = lv_obj_get_scroll_x(pages);
    if (lv_screen_active() != main_screen || x <= 0 || x >= 2 * DISPLAY_WIDTH ||
        x == DISPLAY_WIDTH || !lv_obj_is_scrolling(pages) || lv_tick_elaps(lastMove) > 100) {
        if (cached[1]) reset();
        return;
    }
    if (!capture(0, scr_dashboard) || !capture(1, x > DISPLAY_WIDTH ? scr_graph : scr_settings)) {
        reset();
        return;
    }
    offset = DISPLAY_WIDTH - x;
    lv_obj_remove_flag(surface, LV_OBJ_FLAG_HIDDEN);
}

static void draw(lv_event_t* event) {
    auto layer = lv_event_get_layer(event);
    const auto& strip = layer->buf_area;
    for (int i = 0; i < 2; ++i) {
        const int left = i == 0 ? offset : offset + (offset < 0 ? DISPLAY_WIDTH : -DISPLAY_WIDTH);
        // This opaque, full-screen surface is the first object in the strip.
        // Copy its visible spans directly on the panel. SDL can also use a
        // 32-bit display, in which case LVGL handles the color conversion.
        if (layer->color_format == LV_COLOR_FORMAT_RGB565 && !layer->draw_task_head) {
            const int x1 = LV_MAX(left, strip.x1);
            const int x2 = LV_MIN(left + DISPLAY_WIDTH - 1, strip.x2);
            if (x2 < x1) continue;
            const lv_area_t from = {x1 - left, strip.y1, x2 - left, strip.y2};
            const lv_area_t to = {x1 - strip.x1, 0, x2 - strip.x1, strip.y2 - strip.y1};
            lv_draw_buf_copy(layer->draw_buf, &to, &frames[i], &from);
        } else {
            lv_draw_image_dsc_t image;
            lv_draw_image_dsc_init(&image);
            const lv_area_t area = {left, 0, left + DISPLAY_WIDTH - 1, DISPLAY_HEIGHT - 1};
            image.src = &frames[i];
            lv_draw_image(layer, &image, &area);
        }
    }
    lv_event_stop_processing(event);
}

static void init() {
    if (!allocate()) return; // The live tileview remains usable without PSRAM.
    surface = UiStyle::box(main_screen, 0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT, COLOR_BG, 0);
    lv_obj_remove_flag(surface, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(surface, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(surface, draw, static_cast<lv_event_code_t>(LV_EVENT_DRAW_MAIN | LV_EVENT_PREPROCESS), nullptr);
    lv_obj_add_event_cb(pages, [](lv_event_t*) { lastMove = lv_tick_get(); }, LV_EVENT_SCROLL, nullptr);
    lv_display_add_event_cb(lv_obj_get_display(pages), prepare, LV_EVENT_REFR_START, nullptr);
    lv_timer_create(warm, 120, nullptr);
}
} // namespace Swipe

void ui_invalidate_dashboard() {
    // Finish an in-flight swipe with a consistent pair. The live widgets
    // underneath are updated immediately and reappear as soon as it settles.
    if (!Swipe::cached[1]) Swipe::cached[0] = nullptr;
}

// LVGL advances include side bearings. Align the visible digits and degree
// glyph as one reading, including when a narrow "1" is first or last.
static void position_reading(lv_obj_t* value, lv_obj_t* degree, bool connected,
                             int center, int y, const lv_font_t* font) {
    const bool large = font == &ember_digits_66;
    const auto small = large ? &ember_digits_38 : &ember_symbols;
    const int spacing = large ? -3 : -1;
    const char* text = lv_label_get_text(value);
    lv_point_t size;
    lv_text_get_size(&size, text, font, spacing, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_font_glyph_dsc_t first{}, last{}, mark{};
    lv_font_get_glyph_dsc(font, &first, text[0], text[1]);
    lv_font_get_glyph_dsc(font, &last, text[strlen(text) - 1], 0);
    lv_font_get_glyph_dsc(small, &mark, 0xB0, 0);
    const int right = size.x - last.adv_w + last.ofs_x + last.box_w;
    const int gap = large ? 4 : 3;
    const int width = right - first.ofs_x + (connected ? gap + mark.box_w : 0);
    const int x = center - width / 2 - first.ofs_x;
    lv_obj_set_style_text_font(value, font, 0);
    lv_obj_set_style_text_letter_space(value, spacing, 0);
    lv_obj_set_width(value, size.x);
    lv_obj_set_pos(value, x, y);
    if (!connected) {
        lv_obj_add_flag(degree, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    const int digit_top = font->line_height - font->base_line - last.ofs_y - last.box_h;
    const int degree_top = small->line_height - small->base_line - mark.ofs_y - mark.box_h;
    lv_obj_set_style_text_font(degree, small, 0);
    lv_obj_set_pos(degree, x + right + gap - mark.ofs_x, y + digit_top - degree_top);
    lv_obj_remove_flag(degree, LV_OBJ_FLAG_HIDDEN);
}

// Change the appearance without disabling the card. A target can be set
// before the probe is plugged in.
void ui_set_meat_connected(unsigned index, bool connected) {
    const auto color = index == 0 ? COLOR_MEAT1 : COLOR_MEAT2;
    auto target = index == 0 ? lbl_meat1_target : lbl_meat2_target;
    auto estimate = index == 0 ? lbl_meat1_est : lbl_meat2_est;
    lv_obj_set_style_bg_opa(meat_dots[index], connected ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_color(meat_names[index], connected ? color : COLOR_TEXT_MUTED, 0);
    for (auto label : {target, meat_chevrons[index]})
        lv_obj_set_style_text_color(label, connected ? COLOR_TEXT_MUTED : COLOR_TEXT_IDLE, 0);
    lv_obj_set_flag(estimate, LV_OBJ_FLAG_HIDDEN, !connected);
}

void ui_refresh_temperature_layout() {
    lv_obj_t* values[] = {lbl_pit_temp, lbl_meat1_temp, lbl_meat2_temp};
    const bool compact = alert_active && !lid_notice;
    for (int i = 0; i < 3; ++i) {
        auto value = values[i];
        auto degree = temp_degrees[i];
        if (!value || !degree) continue;
        const int y = i ? (compact ? 34 : 45) : (compact ? 65 : 89);
        const auto font = i ? (compact ? &ember_digits_38 : &ember_digits_44)
                            : (compact ? &ember_digits_44 : &ember_digits_66);
        position_reading(value, degree, ui_state.connected[i], i ? 57 : 115, y, font);
    }
}

static bool modal_open(lv_obj_t* obj) { return obj && !lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN); }
void ui_refresh_alert_layout() {
    if (!alert_banner) return;
    const bool main = lv_screen_active() == main_screen;
    bool editing = modal_open(modal_setpoint) || modal_open(modal_meat) || modal_open(modal_confirm);
    // The Home countdown and hold prompt already indicate a pause.
    if (!alert_active || !main || (lid_notice && current_screen == Screen::DASHBOARD && !editing))
        lv_obj_add_flag(alert_banner, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_remove_flag(alert_banner, LV_OBJ_FLAG_HIDDEN);
    if (lbl_lid_compact) {
        if (main && !editing && ui_state.lidOpen) lv_obj_remove_flag(lbl_lid_compact, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(lbl_lid_compact, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_x(lbl_lid_compact, current_screen == Screen::DASHBOARD ? 340 : 194);
    }
    // A modal leaves a full-width alarm row above it. Silence stays accessible.
    lv_obj_set_y(alert_banner, editing ? 4 : ALERT_Y);
    for (auto m : {modal_setpoint, modal_meat, modal_confirm}) {
        if (!m) continue;
        auto card = lv_obj_get_child(m, 0);
        lv_obj_set_pos(card, 32, alert_active ? 64 : 32);
        lv_obj_set_height(card, alert_active ? 248 : 256);
    }
    if (alert_active && main) lv_obj_move_foreground(alert_banner);
}
static void layout_dashboard(bool compact) {
    const int bottom = compact ? ALERT_Y - 4 : CONTENT_BOTTOM;
    const int statusY = bottom - 22;
    lv_obj_set_height(pit_card, bottom - PIT_TOP);
    lv_obj_set_y(pit_title, compact ? 35 : 55);
    const int targetWidth = compact ? 106 : 122;
    lv_obj_set_width(pit_target, targetWidth);
    // Center the 34 px pill on the dial's rounded ends in both layouts.
    lv_obj_set_pos(pit_target, 115 - targetWidth / 2, compact ? 124 : 169);
    lv_obj_set_y(outputs, statusY - 12);
    lv_obj_set_y(lid_hint, statusY - PIT_TOP - ember_text.line_height / 2);
    lv_obj_set_y(lid_icon, statusY - PIT_TOP - ember_symbols.line_height / 2);
    lv_obj_set_y(lid_progress, bottom - PIT_TOP - 8);
    const int cardHeight = compact ? 73 : 100;
    for (int i = 0; i < 2; ++i) {
        lv_obj_set_height(meat_cards[i], cardHeight);
        lv_obj_set_y(meat_cards[i], 49 + i * (cardHeight + 8));
        lv_obj_set_y(meat_progress[i], compact ? 56 : 73);
        lv_obj_set_y(i == 0 ? lbl_meat1_est : lbl_meat2_est, compact ? 33 : 45);
    }
    ui_refresh_temperature_layout();
}

void ui_layout_alert(bool active, bool lidOnly) {
    if (alert_active != active || lid_notice != lidOnly) {
        Swipe::reset();
        alert_active = active;
        lid_notice = lidOnly;
        layout_dashboard(active && !lidOnly);
        const int reserved = active ? CONTENT_BOTTOM - ALERT_Y + 4 : 0;
        if (settings_content) lv_obj_set_height(settings_content, SETTINGS_HEIGHT - reserved);
        if (chart_temps) {
            lv_obj_set_height(graph_panel, GRAPH_HEIGHT - reserved);
            lv_obj_set_height(chart_temps, PLOT_HEIGHT - reserved);
            lv_obj_set_y(graph_legend, GRAPH_LEGEND_Y - reserved);
            lv_chart_set_div_line_count(chart_temps, active ? 3 : 5, 0);
            ui_graph_refresh_layout();
        }
    }
    ui_refresh_alert_layout();
}
static lv_obj_t* create_modal_overlay() {
    auto obj = UiStyle::box(lv_layer_top(), 0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_60, 0);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    return obj;
}
static void show_modal(lv_obj_t* obj) {
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(obj);
    ui_refresh_alert_layout();
}
static void hide_modal(lv_obj_t* obj) {
    if (obj) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    ui_refresh_alert_layout();
}

static void update_sp_modal_display() {
    if (lbl_modal_sp_value) UiStyle::text_fmt(lbl_modal_sp_value, "%.0f°", ui_display_temp(modal_sp_value));
    if (lbl_sp_range) UiStyle::text_fmt(lbl_sp_range, "%.0f - %.0f°  |  Hold for 5° steps", ui_display_temp(100), ui_display_temp(500));
}
static void update_meat_modal_display() {
    if (lbl_modal_meat_value) {
        UiStyle::text_fmt(lbl_modal_meat_value, "%.0f°", ui_display_temp(modal_meat_value));
        lv_obj_set_style_text_color(lbl_modal_meat_value, modal_meat_probe == 1 ? COLOR_MEAT1 : COLOR_MEAT2, 0);
    }
    if (lbl_modal_meat_title) UiStyle::text_fmt(lbl_modal_meat_title, "Meat %u target", modal_meat_probe);
    if (lbl_meat_range) UiStyle::text_fmt(lbl_meat_range, "%.0f - %.0f°  |  Hold for 5° steps", ui_display_temp(100), ui_display_temp(212));
}
void ui_refresh_editors() {
    update_sp_modal_display();
    update_meat_modal_display();
    for (int row = 0; row < 2; ++row) {
        for (int i = 0; i < 4; ++i) {
            if (preset_labels[row][i])
                UiStyle::text_fmt(preset_labels[row][i], "%.0f°", ui_display_temp(presets[row][i]));
        }
    }
}

static void select_preset(lv_event_t* event) {
    const int value = int(intptr_t(lv_event_get_user_data(event)));
    if (modal_open(modal_meat)) {
        modal_meat_value = value;
        update_meat_modal_display();
    } else {
        modal_sp_value = value;
        update_sp_modal_display();
    }
}
static float adjusted_value(float original, int direction, lv_event_t* e, float maximum) {
    float step = e && lv_event_get_code(e) == LV_EVENT_LONG_PRESSED_REPEAT ? 5 : 1;
    float value = roundf(ui_display_temp(original)) + direction * step;
    if (!ui_state.fahrenheit) value = celsiusToFahrenheit(value);
    return fminf(maximum, fmaxf(100, value));
}
static void sp_minus_cb(lv_event_t* e) { modal_sp_value = adjusted_value(modal_sp_value, -1, e, 500); update_sp_modal_display(); }
static void sp_plus_cb(lv_event_t* e) { modal_sp_value = adjusted_value(modal_sp_value, 1, e, 500); update_sp_modal_display(); }
static void meat_minus_cb(lv_event_t* e) { modal_meat_value = adjusted_value(modal_meat_value, -1, e, 212); update_meat_modal_display(); }
static void meat_plus_cb(lv_event_t* e) { modal_meat_value = adjusted_value(modal_meat_value, 1, e, 212); update_meat_modal_display(); }
static void sp_cancel_cb(lv_event_t*) { hide_modal(modal_setpoint); }
static void meat_cancel_cb(lv_event_t*) { hide_modal(modal_meat); }
static void sp_apply_cb(lv_event_t*) {
    ui_update_setpoint(modal_sp_value);
    hide_modal(modal_setpoint);
    if (cb_setpoint) cb_setpoint(modal_sp_value);
}
static void meat_set_cb(lv_event_t*) {
    if (modal_meat_probe == 1) ui_update_meat1_target(modal_meat_value);
    else ui_update_meat2_target(modal_meat_value);
    hide_modal(modal_meat);
    if (cb_meat_target) cb_meat_target(modal_meat_probe, modal_meat_value);
}
static void meat_clear_cb(lv_event_t*) {
    if (modal_meat_probe == 1) ui_update_meat1_target(0);
    else ui_update_meat2_target(0);
    hide_modal(modal_meat);
    if (cb_meat_target) cb_meat_target(modal_meat_probe, 0);
}
static void open_meat(uint8_t probe) {
    modal_meat_probe = probe;
    modal_meat_value = ui_state.targets[probe - 1] > 0 ? ui_state.targets[probe - 1] : 195;
    update_meat_modal_display(); show_modal(modal_meat);
}
static void meat1_card_click_cb(lv_event_t*) { open_meat(1); }
static void meat2_card_click_cb(lv_event_t*) { open_meat(2); }
static lv_obj_t* modal_action(lv_obj_t* card, const char* text, int x, int w, Button role, lv_event_cb_t cb) {
    auto btn = UiStyle::button(card, text, x, 188, w, 52, role);
    lv_obj_align(btn, LV_ALIGN_BOTTOM_LEFT, x, -16);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, nullptr);
    return btn;
}
static void create_temperature_modal(bool meat) {
    auto overlay = create_modal_overlay();
    auto card = UiStyle::box(overlay, 32, 32, 416, 256, COLOR_CARD_BG, UiStyle::DIALOG_RADIUS);
    auto title = UiStyle::label(card, meat ? "Meat 1 target" : "Pit target", 16, 10, &lv_font_montserrat_18, COLOR_TEXT, 384, LV_TEXT_ALIGN_CENTER);
    auto minus = UiStyle::button(card, "-1", 16, 39, 80, 60, Button::Secondary, &lv_font_montserrat_24);
    auto value = UiStyle::label(card, "", 108, 54, &ember_digits_38, COLOR_ORANGE, 200, LV_TEXT_ALIGN_CENTER);
    auto plus = UiStyle::button(card, "+1", 320, 39, 80, 60, Button::Secondary, &lv_font_montserrat_24);
    for (auto code : {LV_EVENT_SHORT_CLICKED, LV_EVENT_LONG_PRESSED_REPEAT}) {
        lv_obj_add_event_cb(minus, meat ? meat_minus_cb : sp_minus_cb, code, nullptr);
        lv_obj_add_event_cb(plus, meat ? meat_plus_cb : sp_plus_cb, code, nullptr);
    }
    auto range = UiStyle::label(card, "", 16, 104, &lv_font_montserrat_14, COLOR_TEXT_DIM, 384, LV_TEXT_ALIGN_CENTER);
    for (int i = 0; i < 4; ++i) {
        auto btn = UiStyle::button(card, "", 16 + 98 * i, 127, 90, 44, Button::Secondary, &ember_text);
        preset_labels[meat][i] = lv_obj_get_child(btn, 0);
        lv_obj_add_event_cb(btn, select_preset, LV_EVENT_CLICKED, reinterpret_cast<void*>(intptr_t(presets[meat][i])));
    }
    if (meat) {
        modal_meat = overlay; lbl_modal_meat_title = title; lbl_modal_meat_value = value; lbl_meat_range = range;
        modal_action(card, "Clear", 16, 120, Button::Secondary, meat_clear_cb);
        modal_action(card, "Cancel", 148, 120, Button::Secondary, meat_cancel_cb);
        modal_action(card, "Set", 280, 120, Button::Primary, meat_set_cb);
    } else {
        modal_setpoint = overlay; lbl_modal_sp_value = value; lbl_sp_range = range;
        modal_action(card, "Cancel", 16, 186, Button::Secondary, sp_cancel_cb);
        modal_action(card, "Apply", 214, 186, Button::Primary, sp_apply_cb);
    }
    ui_refresh_editors();
}
static void create_setpoint_modal() { create_temperature_modal(false); }
static void create_meat_target_modal() { create_temperature_modal(true); }
static void confirm_cancel_cb(lv_event_t*) { hide_modal(modal_confirm); }
static void confirm_ok_cb(lv_event_t*) { hide_modal(modal_confirm); if (confirm_action_cb) confirm_action_cb(); }
static void show_confirm(const char* title, const char* message, void (*action)()) {
    confirm_action_cb = action;
    lv_label_set_text(lbl_confirm_title, title); lv_label_set_text(lbl_confirm_msg, message);
    show_modal(modal_confirm);
}
static void create_confirm_modal() {
    modal_confirm = create_modal_overlay();
    auto card = UiStyle::box(modal_confirm, 32, 32, 416, 256, COLOR_CARD_BG, UiStyle::DIALOG_RADIUS);
    lbl_confirm_title = UiStyle::label(card, "Confirm", 16, 18, &lv_font_montserrat_24, COLOR_TEXT, 384, LV_TEXT_ALIGN_CENTER);
    lbl_confirm_msg = UiStyle::label(card, "", 24, 80, &lv_font_montserrat_18, COLOR_TEXT_DIM, 368, LV_TEXT_ALIGN_CENTER);
    modal_action(card, "Cancel", 16, 186, Button::Secondary, confirm_cancel_cb);
    modal_action(card, "Confirm", 214, 186, Button::Danger, confirm_ok_cb);
}

static void alert_tap_cb(lv_event_t*) { if (cb_alarm_ack) cb_alarm_ack(); }
// Only a stationary hold on the dial toggles airflow. LVGL keeps the regular
// long-press timing for the repeat controls in the temperature editors.
static constexpr uint32_t LID_HOLD_MS = 850;
static void dial_touch(lv_event_t* event) {
    static lv_point_t origin;
    static uint32_t started;
    static bool tracking, wasOpen, onLidRow;
    const auto code = lv_event_get_code(event);
    if (code == LV_EVENT_PRESSED) {
        lv_indev_get_point(lv_event_get_indev(event), &origin);
        // The area below the setpoint pill is hold-only, including the icon
        // and padding. Use the actual pill bounds in both alarm layouts.
        lv_area_t pill;
        lv_obj_get_coords(pit_target, &pill);
        onLidRow = origin.y > pill.y2;
        started = lv_tick_get();
        wasOpen = ui_state.lidOpen;
        tracking = current_screen == Screen::DASHBOARD && !lv_obj_is_scrolling(pages);
    } else if (code == LV_EVENT_PRESSING && tracking) {
        auto input = lv_event_get_indev(event);
        lv_point_t point;
        lv_indev_get_point(input, &point);
        const uint32_t elapsed = lv_tick_elaps(started);
        if (lv_indev_get_scroll_obj(input) || abs(point.x - origin.x) > 12 ||
            abs(point.y - origin.y) > 12 || wasOpen != ui_state.lidOpen) {
            tracking = false;
        } else if (elapsed >= LID_HOLD_MS) {
            tracking = false;
            auto action = wasOpen ? cb_lid_resume : cb_lid_open;
            if (action) action();
        } else if (elapsed >= 150) {
            lv_bar_set_value(lid_progress, elapsed * 100 / LID_HOLD_MS, LV_ANIM_OFF);
            lv_obj_remove_flag(lid_progress, LV_OBJ_FLAG_HIDDEN);
        }
        if (!tracking) lv_obj_add_flag(lid_progress, LV_OBJ_FLAG_HIDDEN);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        lv_obj_add_flag(lid_progress, LV_OBJ_FLAG_HIDDEN);
        if (code == LV_EVENT_PRESS_LOST) tracking = false;
    } else if (code == LV_EVENT_SHORT_CLICKED && tracking && !onLidRow) {
        modal_sp_value = ui_state.setpoint;
        update_sp_modal_display();
        show_modal(modal_setpoint);
    }
}
static void lid_toggle_click(lv_event_t*) { if (cb_lid_enabled) cb_lid_enabled(!ui_state.lidEnabled); }
static void lid_timeout_click(lv_event_t* e) {
    const int next = ui_state.lidTimeoutSeconds + int(intptr_t(lv_event_get_user_data(e)));
    if (cb_lid_timeout && isValidLidTimeoutSeconds(next)) cb_lid_timeout(next);
}
static lv_obj_t* probe_progress(lv_obj_t* parent, lv_color_t color) {
    auto bar = lv_bar_create(parent);
    lv_obj_remove_style_all(bar);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_x(bar, 112);
    lv_obj_set_size(bar, 98, 5);
    lv_obj_set_style_bg_color(bar, lv_color_mix(color, COLOR_CARD_BG, 41), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, color, LV_PART_INDICATOR);
    for (auto part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, part);
        lv_obj_set_style_radius(bar, 3, part);
    }
    return bar;
}

static lv_obj_t* output_reading(int x, const char* icon, const char* name) {
    UiStyle::label(outputs, icon, x, 4, &ember_caption, COLOR_TEXT_MUTED);
    auto label = UiStyle::label(outputs, name, x + 18, 4, &ember_text, COLOR_TEXT_MUTED);
    auto percent = UiStyle::label(outputs, "0%", 0, 0, &ember_text, COLOR_TEXT);
    lv_obj_align_to(percent, label, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    return percent;
}

static void create_dashboard_screen() {
    main_screen = UiStyle::box(nullptr, 0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT, COLOR_BG, 0);
    pages = lv_tileview_create(main_screen);
    lv_obj_remove_style_all(pages);
    lv_obj_set_size(pages, DISPLAY_WIDTH, DISPLAY_HEIGHT);
    lv_obj_set_scrollbar_mode(pages, LV_SCROLLBAR_MODE_OFF);
    lv_obj_remove_flag(pages, LV_OBJ_FLAG_SCROLL_ELASTIC);
    lv_obj_set_scroll_snap_y(pages, LV_SCROLL_SNAP_NONE);
    scr_settings = create_page(0);
    scr_dashboard = create_page(1);
    scr_graph = create_page(2);
    lv_obj_add_event_cb(pages, page_changed, LV_EVENT_VALUE_CHANGED, nullptr);
    lv_obj_add_event_cb(pages, page_scroll_begin, LV_EVENT_SCROLL_BEGIN, nullptr);
    auto header = UiStyle::box(scr_dashboard, 0, 0, 480, PIT_TOP, COLOR_BG, 0);
    UiStyle::label(header, Ember::Flame, 17, 13, &ember_symbols, COLOR_ORANGE);
    UiStyle::label(header, "Pit", 43, 11, &ember_symbols);
    UiStyle::label(header, "Claw", 69, 11, &ember_symbols, COLOR_ORANGE);
    UiStyle::label(header, Ember::Timer, 190, 13, &ember_symbols, COLOR_TEXT_DIM);
    lbl_elapsed = UiStyle::label(header, "00:00:00", 216, 16, Ember::timerFont());
    lbl_wifi_icon = UiStyle::label(header, Ember::Wifi, 443, 13, &ember_symbols, COLOR_TEXT_DIM);
    lbl_lid_compact = UiStyle::label(lv_layer_top(), "", 340, 1, &lv_font_montserrat_14, COLOR_LID_PAUSE, 84, LV_TEXT_ALIGN_CENTER);
    lv_obj_add_flag(lbl_lid_compact, LV_OBJ_FLAG_HIDDEN);

    pit_card = UiStyle::box(scr_dashboard, 5, PIT_TOP, 230, 0, COLOR_BG);
    lv_obj_set_style_bg_color(pit_card, COLOR_CARD_BG, LV_STATE_PRESSED);
    lv_obj_add_event_cb(pit_card, Ember::drawDial, LV_EVENT_DRAW_MAIN, nullptr);
    for (auto code : {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED,
                      LV_EVENT_PRESS_LOST, LV_EVENT_SHORT_CLICKED})
        lv_obj_add_event_cb(pit_card, dial_touch, code, nullptr);
    pit_title = UiStyle::label(pit_card, "PIT", 0, 0, &ember_text, COLOR_ORANGE, 230, LV_TEXT_ALIGN_CENTER);
    lv_obj_set_style_text_letter_space(pit_title, 2, 0);
    lbl_pit_temp = UiStyle::label(pit_card, "---", 0, 0, &ember_digits_66);
    temp_degrees[0] = UiStyle::label(pit_card, "°", 0, 0, &ember_digits_38);
    pit_target = UiStyle::box(pit_card, 0, 0, 0, 34, COLOR_SETPOINT_BG, 17);
    lv_obj_remove_flag(pit_target, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_flex_flow(pit_target, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(pit_target, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(pit_target, 8, 0);
    lbl_setpoint = UiStyle::label(pit_target, "", 0, 0, &ember_text);
    UiStyle::label(pit_target, Ember::Pencil, 0, 0, &ember_caption, COLOR_TEXT_DIM);

    for (int i = 0; i < 2; ++i) {
        const auto color = i == 0 ? COLOR_MEAT1 : COLOR_MEAT2;
        auto card = UiStyle::box(scr_dashboard, 244, 0, 224, 0, COLOR_CARD_BG, 14);
        meat_cards[i] = card;
        lv_obj_set_style_bg_color(card, COLOR_NAV_KEY, LV_STATE_PRESSED);
        lv_obj_add_event_cb(card, i == 0 ? meat1_card_click_cb : meat2_card_click_cb, LV_EVENT_CLICKED, nullptr);
        meat_names[i] = UiStyle::label(card, i == 0 ? "Meat 1" : "Meat 2", 28, 10, &ember_text, color);
        auto dot = UiStyle::box(card, 14, 15, 8, 8, color, 4);
        meat_dots[i] = dot;
        lv_obj_set_style_border_color(dot, color, 0);
        lv_obj_set_style_border_width(dot, 2, 0);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        auto temp = UiStyle::label(card, "---", 0, 0, &ember_digits_44);
        temp_degrees[i+1] = UiStyle::label(card, "°", 0, 0, &ember_symbols);
        auto target = UiStyle::label(card, "", 95, 10, &ember_text, COLOR_TEXT_MUTED, 96, LV_TEXT_ALIGN_RIGHT);
        meat_chevrons[i] = UiStyle::label(card, Ember::Chevron, 196, 10, &ember_caption, COLOR_TEXT_MUTED);
        auto est = UiStyle::label(card, "", 112, 0, &ember_text, COLOR_TEXT_DIM, 98, LV_TEXT_ALIGN_RIGHT);
        meat_progress[i] = probe_progress(card, color);
        if (i == 0) { lbl_meat1_temp = temp; lbl_meat1_target = target; lbl_meat1_est = est; }
        else { lbl_meat2_temp = temp; lbl_meat2_target = target; lbl_meat2_est = est; }
        ui_set_meat_connected(i, ui_state.connected[i + 1]);
    }
    for (auto degree : temp_degrees) lv_obj_add_flag(degree, LV_OBJ_FLAG_HIDDEN);
    outputs = UiStyle::box(scr_dashboard, 235, 0, 239, 24, COLOR_BG, 0);
    lbl_fan_pct = output_reading(0, Ember::Fan, "Fan");
    lbl_damper_pct = output_reading(104, Ember::Wind, "Damper");
    lid_hint = UiStyle::label(pit_card, "Hold to open lid", 68, 0, &ember_text, COLOR_TEXT_MUTED);
    lid_icon = UiStyle::label(pit_card, Ember::Pot, 39, 0, &ember_symbols, COLOR_TEXT_MUTED);
    lid_progress = probe_progress(pit_card, COLOR_LID_PAUSE);
    lv_obj_set_x(lid_progress, 42);
    lv_obj_set_size(lid_progress, 146, 4);
    lv_obj_add_flag(lid_progress, LV_OBJ_FLAG_HIDDEN);
    layout_dashboard(false);
    alert_banner = UiStyle::box(lv_layer_top(), 8, ALERT_Y, 464, UiStyle::ACTION_HEIGHT, COLOR_DANGER);
    lv_obj_add_flag(alert_banner, LV_OBJ_FLAG_HIDDEN);
    lbl_alert_text = UiStyle::label(alert_banner, "", 12, 0, &lv_font_montserrat_18, COLOR_TEXT, 314);
    lv_obj_align(lbl_alert_text, LV_ALIGN_LEFT_MID, 12, 0);
    btn_alert_ack = UiStyle::button(alert_banner, "Silence", 338, 0, 126, 52, Button::Danger);
    lv_obj_set_style_bg_color(btn_alert_ack, lv_color_hex(0x801A15), 0);
    lv_obj_add_event_cb(btn_alert_ack, alert_tap_cb, LV_EVENT_CLICKED, nullptr);
}

// LVGL otherwise rebuilds every scatter segment for each 40-row display
// strip on every swipe frame. Keep just the plot in PSRAM. Axes, live values,
// touch handling and alarms remain normal LVGL widgets.
static lv_draw_buf_t plot_cache;

void ui_invalidate_plot() { plot_valid = false; }

static void prepare_plot(lv_event_t*) {
    if (plot_valid || lv_obj_has_flag(chart_temps, LV_OBJ_FLAG_HIDDEN)) return;
    // A page snapshot includes the whole chart, even before the plot itself
    // crosses the visible edge of the screen.
    if (!lv_obj_is_visible(scr_graph)) return;
    refresh_plot_cache();
}

static void refresh_plot_cache() {
    if (!plot_cache.data) {
        constexpr size_t bytes = PLOT_WIDTH * PLOT_HEIGHT * sizeof(uint16_t);
#ifdef SIMULATOR_BUILD
        alignas(16) static uint8_t pixels[bytes];
#else
        // Keep internal memory available for networking and display DMA.
        // Without PSRAM the chart falls back to its ordinary draw path.
        static void* pixels = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!pixels) return;
#endif
        if (lv_draw_buf_init(&plot_cache, PLOT_WIDTH, PLOT_HEIGHT, LV_COLOR_FORMAT_RGB565,
                             LV_STRIDE_AUTO, pixels, bytes) != LV_RESULT_OK) return;
    }
    // Capture before the refresh starts drawing, never from a draw callback.
    plot_valid = lv_snapshot_take_to_draw_buf(chart_temps, LV_COLOR_FORMAT_RGB565, &plot_cache) == LV_RESULT_OK;
}

static void draw_cached_plot(lv_event_t* event) {
    if (!plot_valid) return;
    lv_area_t area;
    lv_obj_get_coords(chart_temps, &area);
    lv_draw_image_dsc_t image;
    lv_draw_image_dsc_init(&image);
    image.src = &plot_cache;
    lv_draw_image(lv_event_get_layer(event), &image, &area);
    lv_event_stop_processing(event);
}

static void graph_draw_cb(lv_event_t* e) {
    auto task = (lv_draw_task_t*)lv_event_get_param(e);
    auto line = lv_draw_task_get_line_dsc(task);
    if (!line || line->base.part != LV_PART_ITEMS) return;
    // LVGL renumbers draw tasks when a series is hidden.
    if (lv_color_eq(line->color, COLOR_TEXT_DIM)) {
        line->dash_width = 6;
        line->dash_gap = 5;
    } else {
        line->round_start = line->round_end = true;
        if (lv_color_eq(line->color, COLOR_ORANGE)) line->width = 3;
    }
}

static void graph_key_click(lv_event_t* event) {
    ui_graph_toggle_probe(static_cast<unsigned>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(event))));
}

static void create_graph_screen() {
    UiStyle::label(scr_graph, Ember::Chart, 16, 13, &ember_symbols, COLOR_ORANGE);
    lbl_graph_title = UiStyle::label(scr_graph, "Cook history", 46, 10, &ember_symbols);
    graph_target_key = UiStyle::box(scr_graph, 321, 0, 143, 46, COLOR_BG, 0);
    lv_obj_set_flex_flow(graph_target_key, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(graph_target_key, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(graph_target_key, 5, 0);
    for (int i = 0; i < 3; ++i)
        UiStyle::box(graph_target_key, 0, 0, 6, 2, COLOR_TEXT_DIM, 1);
    lbl_graph_target = UiStyle::label(graph_target_key, "", 0, 0, &ember_text, COLOR_TEXT_DIM);

    graph_panel = UiStyle::box(scr_graph, 12, PAGE_TOP, 456, GRAPH_HEIGHT, COLOR_CARD_BG, 14);
    chart_temps = lv_chart_create(graph_panel);
    lv_obj_remove_style_all(chart_temps);
    lv_obj_remove_flag(chart_temps, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(chart_temps, 54, 15);
    lv_obj_set_size(chart_temps, PLOT_WIDTH, PLOT_HEIGHT);
    lv_obj_set_style_bg_color(chart_temps, COLOR_CARD_BG, 0);
    lv_obj_set_style_bg_opa(chart_temps, LV_OPA_COVER, 0);
    lv_display_add_event_cb(lv_obj_get_display(chart_temps), prepare_plot, LV_EVENT_REFR_START, nullptr);
    Swipe::init();
    lv_obj_add_event_cb(chart_temps, draw_cached_plot,
                        static_cast<lv_event_code_t>(LV_EVENT_DRAW_MAIN | LV_EVENT_PREPROCESS), nullptr);
    lv_obj_set_style_line_color(chart_temps, lv_color_hex(0x3E4043), LV_PART_MAIN);
    lv_obj_set_style_line_width(chart_temps, 1, LV_PART_MAIN);
    lv_obj_set_style_line_width(chart_temps, 2, LV_PART_ITEMS);
    lv_obj_set_style_size(chart_temps, 0, 0, LV_PART_INDICATOR);
    // Scatter lines use elapsed seconds for X, including unevenly condensed history.
    lv_chart_set_type(chart_temps, LV_CHART_TYPE_SCATTER);
    lv_chart_set_point_count(chart_temps, 2);
    lv_chart_set_div_line_count(chart_temps, 5, 0);
    lv_obj_add_flag(chart_temps, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
    lv_obj_add_event_cb(chart_temps, graph_draw_cb, LV_EVENT_DRAW_TASK_ADDED, nullptr);
    ser_pit = lv_chart_add_series(chart_temps, COLOR_ORANGE, LV_CHART_AXIS_PRIMARY_Y);
    ser_meat1 = lv_chart_add_series(chart_temps, COLOR_MEAT1, LV_CHART_AXIS_PRIMARY_Y);
    ser_meat2 = lv_chart_add_series(chart_temps, COLOR_MEAT2, LV_CHART_AXIS_PRIMARY_Y);
    ser_setpoint = lv_chart_add_series(chart_temps, COLOR_TEXT_DIM, LV_CHART_AXIS_PRIMARY_Y);
    for (auto& label : graph_y_labels)
        label = UiStyle::label(graph_panel, "", 3, 0, &ember_caption, COLOR_TEXT_DIM, 42, LV_TEXT_ALIGN_RIGHT);
    graph_x_labels[0] = UiStyle::label(graph_panel, "", 54, 0, &ember_caption, COLOR_TEXT_DIM, 110);
    graph_x_labels[1] = UiStyle::label(graph_panel, "", 187, 0, &ember_caption, COLOR_TEXT_DIM, 120, LV_TEXT_ALIGN_CENTER);
    graph_x_labels[2] = UiStyle::label(graph_panel, "", 330, 0, &ember_caption, COLOR_TEXT_DIM, 110, LV_TEXT_ALIGN_RIGHT);
    graph_empty = UiStyle::label(graph_panel, "", 0, 0, &ember_text, COLOR_TEXT_DIM);
    lv_obj_center(graph_empty);

    graph_legend = UiStyle::box(scr_graph, 12, GRAPH_LEGEND_Y, 456, 48, COLOR_BG, 0);
    const char* names[] = {"Pit", "Meat 1", "Meat 2"};
    const lv_color_t colors[] = {COLOR_ORANGE, COLOR_MEAT1, COLOR_MEAT2};
    for (int i = 0; i < 3; ++i) {
        auto point = UiStyle::box(graph_panel, 0, 0, 10, 10, colors[i], 5);
        lv_obj_set_style_border_width(point, 1, 0);
        lv_obj_set_style_border_color(point, COLOR_CARD_BG, 0);
        lv_obj_remove_flag(point, LV_OBJ_FLAG_CLICKABLE);
        graph_endpoints[i] = point;

        auto key = UiStyle::box(graph_legend, i * 154, 0, 148, 48, COLOR_CARD_BG);
        lv_obj_set_style_bg_color(key, COLOR_BUTTON_BG, LV_STATE_PRESSED);
        lv_obj_add_event_cb(key, graph_key_click, LV_EVENT_CLICKED, reinterpret_cast<void*>(uintptr_t(i)));
        auto dot = UiStyle::box(key, 11, 20, 8, 8, colors[i], 4);
        lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_border_width(dot, 2, 0);
        lv_obj_set_style_border_color(dot, colors[i], 0);
        UiStyle::label(key, names[i], 25, 15, &ember_caption, colors[i]);
        graph_values[i] = UiStyle::label(key, "---", 78, 11, &ember_symbols, COLOR_TEXT, 59, LV_TEXT_ALIGN_RIGHT);
        graph_keys[i] = key;
    }
}

static void units_f_click(lv_event_t*) { ui_set_units(true); if (cb_units) cb_units(true); }
static void units_c_click(lv_event_t*) { ui_set_units(false); if (cb_units) cb_units(false); }
static void select_fan(const char* mode) { ui_update_settings_state(ui_state.fahrenheit, mode); if (cb_fan_mode) cb_fan_mode(mode); }
static void fan_only_click(lv_event_t*) { select_fan("fan_only"); }
static void fan_damper_click(lv_event_t*) { select_fan("fan_and_damper"); }
static void damper_pri_click(lv_event_t*) { select_fan("damper_primary"); }
static void new_session_click(lv_event_t*) { show_confirm("New session", "Start a new cook session?\nCurrent data will be lost.", []() { if (cb_new_session) cb_new_session(); }); }
static void factory_reset_click(lv_event_t*) { show_confirm("Factory reset", "Erase all settings and data?\nDevice will restart.", []() { if (cb_factory_reset) cb_factory_reset(); }); }
static void wifi_action_click(lv_event_t*) {
    if (strcmp(lv_label_get_text(lbl_wifi_action), "Disconnect") == 0)
        show_confirm("Disconnect Wi-Fi", "Web clients will lose connection.\nDisconnect?", []() { if (cb_wifi_action) cb_wifi_action("disconnect"); });
    else if (cb_wifi_action) cb_wifi_action("reconnect");
}
static void wifi_setup_click(lv_event_t*) { show_confirm("Setup mode", "Start Wi-Fi setup AP?\nCurrent connection will drop.", []() { if (cb_wifi_action) cb_wifi_action("setup_ap"); }); }
static void close_touch_test(lv_event_t*) {
    active_touch_calibration = saved_touch_calibration;
    touch_calibration_preview = false;
    lv_obj_add_flag(touch_test, LV_OBJ_FLAG_HIDDEN);
    lv_timer_pause(touch_test_timer);
    // A finger held through timeout must not press the Settings controls below.
    lv_indev_wait_release(touch_test_input);
}
static void refresh_touch_calibration_controls() {
    const char* action = touch_calibration_preview ? "Save calibration" :
        saved_touch_calibration.enabled ? "Reset calibration" :
        saved_touch_calibration.hasCorrection() ? "Try calibration" : "Calibration not set";
    lv_label_set_text(lv_obj_get_child(touch_calibration_button, 0), action);
    lv_label_set_text(lv_obj_get_child(touch_close_button, 0), touch_calibration_preview ? "Cancel" : "Close test");
    lv_label_set_text(touch_hint, touch_calibration_preview ?
        "Check all targets, then Save. Cancel keeps the old mapping." :
        "Tap each +, then lift. Orange dot = detected touch.");
    if (saved_touch_calibration.hasCorrection() && cb_touch_calibration)
        lv_obj_remove_state(touch_calibration_button, LV_STATE_DISABLED);
    else lv_obj_add_state(touch_calibration_button, LV_STATE_DISABLED);
}
static void touch_calibration_click(lv_event_t*) {
    if (!saved_touch_calibration.hasCorrection() || !cb_touch_calibration) return;
    if (touch_calibration_preview || saved_touch_calibration.enabled) {
        auto requested = saved_touch_calibration;
        requested.enabled = touch_calibration_preview; // Save preview, or reset an active correction.
        if (!cb_touch_calibration(requested)) {
            lv_label_set_text(touch_coordinates, "Could not save. Try again.");
            return;
        }
        saved_touch_calibration = requested;
        active_touch_calibration = requested;
        touch_calibration_preview = false;
    } else {
        active_touch_calibration = saved_touch_calibration;
        active_touch_calibration.enabled = true;
        touch_calibration_preview = true;
    }
    lv_indev_wait_release(touch_test_input);
    lv_obj_add_flag(touch_dot, LV_OBJ_FLAG_HIDDEN);
    touch_test_taps = 0;
    lv_label_set_text(touch_coordinates, touch_calibration_preview ? "Preview: tap the targets to check alignment" :
        saved_touch_calibration.enabled ? "Calibration saved" : "Original mapping restored");
    touch_test_started = lv_tick_get();
    lv_timer_reset(touch_test_timer);
    lv_label_set_text(touch_countdown, "Closes in 60s");
    refresh_touch_calibration_controls();
}
static void touch_test_event(lv_event_t* e) {
    const auto code = lv_event_get_code(e);
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING && code != LV_EVENT_RELEASED) return;
    if (code == LV_EVENT_PRESSED) ++touch_test_taps;
    lv_point_t p;
    lv_indev_get_point(touch_test_input, &p);
    lv_obj_set_pos(touch_dot, p.x - 6, p.y - 6);
    lv_obj_remove_flag(touch_dot, LV_OBJ_FLAG_HIDDEN);
    UiStyle::text_fmt(touch_coordinates, "Touch %u:  X %ld  Y %ld", touch_test_taps, (long)p.x, (long)p.y);
    // Leave the actual reported position visible after lifting the finger.
}
static void create_touch_test(lv_indev_t* input) {
    touch_test_input = input;
    // A full-screen diagnostic intercepts touches without changing cook settings.
    touch_test = UiStyle::box(lv_layer_sys(), 0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT, COLOR_BG, 0);
    lv_obj_add_flag(touch_test, LV_OBJ_FLAG_HIDDEN);
    UiStyle::label(touch_test, "Touch test", 12, 6, &lv_font_montserrat_24);
    touch_countdown = UiStyle::label(touch_test, "Closes in 60s", 320, 10, &lv_font_montserrat_14, COLOR_TEXT_DIM, 148, LV_TEXT_ALIGN_RIGHT);
    touch_hint = UiStyle::label(touch_test, "", 12, 36, &lv_font_montserrat_14, COLOR_TEXT, 456);
    touch_coordinates = UiStyle::label(touch_test, "No touch yet", 12, 58, &lv_font_montserrat_16, COLOR_ORANGE, 456, LV_TEXT_ALIGN_CENTER);
    const lv_point_t targets[] = {{48,100}, {432,100}, {240,160}, {48,236}, {432,236}};
    for (unsigned i = 0; i < 5; ++i) {
        const auto p = targets[i];
        for (auto line : {UiStyle::box(touch_test, p.x - 12, p.y - 1, 25, 3, COLOR_TEXT, 0),
                          UiStyle::box(touch_test, p.x - 1, p.y - 12, 3, 25, COLOR_TEXT, 0)})
            lv_obj_remove_flag(line, LV_OBJ_FLAG_CLICKABLE);
        char number[2] = {static_cast<char>('1' + i), 0};
        UiStyle::label(touch_test, number, p.x - 12, p.y + 15, &lv_font_montserrat_14, COLOR_TEXT_DIM, 25, LV_TEXT_ALIGN_CENTER);
    }
    touch_calibration_button = UiStyle::button(touch_test, "Try calibration", 8, 268, 228, 44, Button::Secondary, &lv_font_montserrat_16);
    lv_obj_add_event_cb(touch_calibration_button, touch_calibration_click, LV_EVENT_CLICKED, nullptr);
    touch_close_button = UiStyle::button(touch_test, "Close test", 244, 268, 228, 44);
    lv_obj_add_event_cb(touch_close_button, close_touch_test, LV_EVENT_CLICKED, nullptr);
    touch_dot = UiStyle::box(touch_test, 0, 0, 13, 13, COLOR_ORANGE, LV_RADIUS_CIRCLE);
    lv_obj_remove_flag(touch_dot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(touch_dot, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(touch_dot, COLOR_ORANGE, 0);
    lv_obj_set_style_border_width(touch_dot, 2, 0);
    lv_obj_add_flag(touch_dot, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(touch_test, touch_test_event, LV_EVENT_ALL, nullptr);
    touch_test_timer = lv_timer_create([](lv_timer_t*) {
        const uint32_t elapsed = lv_tick_elaps(touch_test_started);
        if (elapsed >= 60000) { close_touch_test(nullptr); return; }
        UiStyle::text_fmt(touch_countdown, "Closes in %lus", (unsigned long)((60000 - elapsed + 999) / 1000));
    }, 250, nullptr);
    lv_timer_pause(touch_test_timer);
}
static void show_touch_test(lv_event_t*) {
    active_touch_calibration = saved_touch_calibration;
    touch_calibration_preview = false;
    touch_test_started = lv_tick_get(); touch_test_taps = 0;
    lv_label_set_text(touch_coordinates, "No touch yet");
    lv_label_set_text(touch_countdown, "Closes in 60s");
    lv_obj_add_flag(touch_dot, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(touch_test, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(touch_test);
    refresh_touch_calibration_controls();
    lv_indev_wait_release(touch_test_input);
    lv_timer_reset(touch_test_timer); lv_timer_resume(touch_test_timer);
}

static lv_obj_t* settings_row(int index, const char* icon, const char* title) {
    auto row = UiStyle::box(settings_content, 12, index * SETTINGS_ROW + 3, 456, SETTINGS_ROW - 6, COLOR_CARD_BG, 14);
    UiStyle::label(row, icon, 13, 17, &ember_symbols, COLOR_TEXT_DIM);
    UiStyle::label(row, title, 42, 21, &ember_text);
    return row;
}

static lv_obj_t* setting_choice(lv_obj_t* group, const char* name, int x, int width,
                                lv_event_cb_t callback, const lv_font_t* font = &ember_text) {
    auto option = UiStyle::button(group, name, x, 4, width, SETTINGS_CONTROL, Button::Secondary, font);
    lv_obj_set_style_bg_color(option, COLOR_CARD_BG, 0);
    lv_obj_set_style_text_color(option, COLOR_TEXT_DIM, 0);
    lv_obj_set_style_bg_color(option, COLOR_BUTTON_BG, LV_STATE_CHECKED);
    lv_obj_set_style_text_color(option, COLOR_TEXT, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(option, lv_color_hex(0x48484B), LV_STATE_CHECKED | LV_STATE_PRESSED);
    auto mark = lv_obj_get_child(option, 1);
    lv_obj_set_size(mark, 22, 3);
    lv_obj_align(mark, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_obj_set_style_radius(mark, 2, 0);
    lv_obj_set_style_bg_color(mark, COLOR_ORANGE, 0);
    lv_obj_set_style_radius(option, 9, 0);
    lv_obj_add_event_cb(option, callback, LV_EVENT_CLICKED, nullptr);
    return option;
}

static lv_obj_t* settings_action(int index, const char* icon, const char* title, lv_event_cb_t callback) {
    auto row = settings_row(index, icon, title);
    lv_obj_set_style_bg_color(row, COLOR_BUTTON_BG, LV_STATE_PRESSED);
    UiStyle::label(row, Ember::Right, 424, 17, &ember_symbols, COLOR_TEXT_DIM);
    lv_obj_add_event_cb(row, callback, LV_EVENT_CLICKED, nullptr);
    return row;
}

static void create_settings_screen() {
    UiStyle::label(scr_settings, Ember::Settings, 16, 13, &ember_symbols, COLOR_ORANGE);
    UiStyle::label(scr_settings, "Settings", 46, 10, &ember_symbols);
    lbl_wifi_status = UiStyle::label(scr_settings, "Disconnected", 274, 14, &ember_caption,
                                     COLOR_TEXT_DIM, 163, LV_TEXT_ALIGN_RIGHT);
    lbl_settings_wifi = UiStyle::label(scr_settings, Ember::WifiOff, 445, 13, &ember_symbols, COLOR_TEXT_DIM);

    settings_content = UiStyle::box(scr_settings, 0, PAGE_TOP, 478, SETTINGS_HEIGHT, COLOR_BG, 0);
    lv_obj_add_flag(settings_content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(settings_content, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(settings_content, LV_SCROLLBAR_MODE_ON);
    lv_obj_set_style_bg_color(settings_content, lv_color_hex(0x68686D), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(settings_content, LV_OPA_COVER, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(settings_content, 3, LV_PART_SCROLLBAR);
    auto row = settings_row(0, Ember::Thermometer, "Temperature");
    btn_units_f = setting_choice(row, "Fahrenheit", 216, 125, units_f_click);
    btn_units_c = setting_choice(row, "Celsius", 344, 108, units_c_click);
    UiStyle::selected(btn_units_f, true);

    row = settings_row(1, Ember::Fan, "Airflow");
    btn_fan_only = setting_choice(row, "Fan only", 116, 80, fan_only_click, &ember_caption);
    btn_fan_damper = setting_choice(row, "Fan + damper", 199, 119, fan_damper_click, &ember_caption);
    btn_damper_pri = setting_choice(row, "Damper priority", 321, 131, damper_pri_click, &ember_caption);
    UiStyle::selected(btn_fan_damper, true);

    row = settings_row(2, Ember::Pot, "Auto lid detection");
    lbl_lid_enabled = UiStyle::label(row, "On", 315, 21, &ember_text, COLOR_TEXT_DIM, 62, LV_TEXT_ALIGN_RIGHT);
    btn_lid_toggle = lv_switch_create(row);
    lv_obj_set_pos(btn_lid_toggle, 390, 13);
    lv_obj_set_size(btn_lid_toggle, 58, 32);
    lv_obj_set_ext_click_area(btn_lid_toggle, 7);
    lv_obj_set_style_bg_color(btn_lid_toggle, COLOR_BUTTON_BG, LV_PART_MAIN);
    lv_obj_set_style_bg_color(btn_lid_toggle, lv_color_hex(0x305555), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(btn_lid_toggle, COLOR_TEXT, LV_PART_KNOB);
    lv_obj_set_style_bg_color(btn_lid_toggle, COLOR_MEAT2, LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_pad_all(btn_lid_toggle, -4, LV_PART_KNOB);
    lv_obj_set_state(btn_lid_toggle, LV_STATE_CHECKED, ui_state.lidEnabled);
    lv_obj_add_event_cb(btn_lid_toggle, lid_toggle_click, LV_EVENT_CLICKED, nullptr);

    row = settings_row(3, Ember::Timer, "Lid timeout");
    btn_lid_timeout_minus = UiStyle::button(row, "-", 244, 4, 50, SETTINGS_CONTROL, Button::Secondary, &lv_font_montserrat_24);
    lbl_lid_timeout = UiStyle::label(row, "2:00", 294, 9, &ember_text, COLOR_TEXT, 108, LV_TEXT_ALIGN_CENTER);
    UiStyle::label(row, "min:sec", 294, 31, &ember_caption, COLOR_TEXT_DIM, 108, LV_TEXT_ALIGN_CENTER);
    btn_lid_timeout_plus = UiStyle::button(row, "+", 402, 4, 50, SETTINGS_CONTROL, Button::Secondary, &lv_font_montserrat_24);
    for (auto btn : {btn_lid_timeout_minus, btn_lid_timeout_plus}) {
        const int delta = btn == btn_lid_timeout_minus ? -LID_TIMEOUT_STEP_SECONDS : LID_TIMEOUT_STEP_SECONDS;
        lv_obj_add_event_cb(btn, lid_timeout_click, LV_EVENT_CLICKED, reinterpret_cast<void*>(intptr_t(delta)));
    }

    auto damper_setup = settings_action(4, Ember::Sliders, "Damper setup", [](lv_event_t*) { ui_damper_setup_show(); });
    if (!ui_damper_setup_available()) {
        lv_obj_add_state(damper_setup, LV_STATE_DISABLED);
        lv_obj_set_style_opa(damper_setup, LV_OPA_50, LV_STATE_DISABLED);
    }
    settings_action(5, Ember::NewSession, "New session", new_session_click);
    auto network = UiStyle::box(settings_content, 12, 6 * SETTINGS_ROW + 3, 456, 2 * SETTINGS_ROW - 6, COLOR_CARD_BG, 14);
    UiStyle::label(network, Ember::Wifi, 14, 13, &ember_symbols, COLOR_TEXT_DIM);
    lbl_wifi_ssid = UiStyle::label(network, "SSID: ---", 46, 13, &lv_font_montserrat_16, COLOR_TEXT, 388);
    lv_label_set_long_mode(lbl_wifi_ssid, LV_LABEL_LONG_DOT);
    lbl_wifi_ip = UiStyle::label(network, "IP: ---", 46, 49, &lv_font_montserrat_16, COLOR_TEXT_DIM, 388);
    lv_label_set_long_mode(lbl_wifi_ip, LV_LABEL_LONG_DOT);
    lbl_wifi_signal = UiStyle::label(network, "Signal: ---", 46, 85, &ember_caption, COLOR_TEXT_DIM);
    btn_wifi_action = UiStyle::button(settings_content, "Reconnect", 12, 8 * SETTINGS_ROW + 3, 224, SETTINGS_ROW - 6, Button::Secondary, &ember_text);
    lbl_wifi_action = lv_obj_get_child(btn_wifi_action, 0);
    lv_obj_add_event_cb(btn_wifi_action, wifi_action_click, LV_EVENT_CLICKED, nullptr);
    auto setup = UiStyle::button(settings_content, "Setup mode", 244, 8 * SETTINGS_ROW + 3, 224, SETTINGS_ROW - 6, Button::Secondary, &ember_text);
    lv_obj_add_event_cb(setup, wifi_setup_click, LV_EVENT_CLICKED, nullptr);
    row = settings_row(9, Ember::Info, "Firmware v" FIRMWARE_VERSION);
    auto reset = UiStyle::button(row, "Factory reset", 285, 4, 167, SETTINGS_CONTROL, Button::Secondary, &ember_text);
    lv_obj_set_style_bg_color(reset, lv_color_hex(0x3C211F), 0);
    lv_obj_set_style_text_color(reset, COLOR_MEAT1, 0);
    lv_obj_add_event_cb(reset, factory_reset_click, LV_EVENT_CLICKED, nullptr);
#if defined(PITCLAW_SHOW_TOUCH_TEST) && PITCLAW_SHOW_TOUCH_TEST
    settings_action(10, Ember::Sliders, "Touch test", show_touch_test);
#endif
}

static void configure_ui_timers(lv_display_t* display, lv_indev_t* input) {
    // Refresh both the drag and the release animation on the same cadence.
    constexpr uint32_t frameMs = 16;
    lv_timer_set_period(lv_display_get_refr_timer(display), frameMs);
    lv_timer_set_period(lv_anim_get_timer(), frameMs);
    lv_timer_set_period(lv_indev_get_read_timer(input), frameMs / 2);
}

void ui_init() {
    lv_init();

#ifdef SIMULATOR_BUILD
    lv_display_t* disp = lv_sdl_window_create(DISPLAY_WIDTH, DISPLAY_HEIGHT);
    lv_indev_t* indev = lv_sdl_mouse_create();
    lv_sdl_window_set_title(disp, "Pit Claw Simulator");
#else
    // Include rendering and other loop work in LVGL's elapsed time.
    lv_tick_set_cb([]() -> uint32_t { return millis(); });
    Serial.println("[DISPLAY] Initializing WT32-SC01 Plus i8080 LCD and FT6336U touch...");
    // LCD and touch share RESET. Pulse it once before either driver starts.
    pinMode(4, OUTPUT);
    digitalWrite(4, LOW);
    delay(20);
    digitalWrite(4, HIGH);
    delay(150);
    if (!tft.begin()) {
        Serial.println("[DISPLAY] Driver initialization reported a failure.");
    }
    tft.setColorDepth(16);
    tft.setRotation(1);
    tft.fillScreen(TFT_BLACK);
    tft.setBrightness(255);

    lv_display_t* disp = lv_display_create(DISPLAY_WIDTH, DISPLAY_HEIGHT);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, draw_buf1, draw_buf2, sizeof(draw_buf1), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(disp, disp_flush_cb);
    lv_display_set_flush_wait_cb(disp, disp_flush_wait_cb);

    lv_indev_t* indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(indev, disp);
    lv_indev_set_read_cb(indev, touchpad_read_cb);
    Serial.printf("[DISPLAY] %dx%d RGB565, backlight GPIO45, touch I2C1 GPIO6/5\n",
                  tft.width(), tft.height());
#endif

    configure_ui_timers(disp, indev);

    create_dashboard_screen();
    create_graph_screen();
    create_settings_screen();

    create_setpoint_modal();
    create_meat_target_modal();
    create_confirm_modal();
#if defined(PITCLAW_SHOW_TOUCH_TEST) && PITCLAW_SHOW_TOUCH_TEST
    create_touch_test(indev);
#endif
    ui_damper_setup_init();

    // Bind external arrays to chart series for adaptive condensing
    ui_graph_init();

    ui_switch_screen(Screen::DASHBOARD);

    ui_set_units(ui_state.fahrenheit);
    lv_timer_handler();
}

void ui_switch_screen(Screen screen) {
    lv_obj_t* target = screen == Screen::DASHBOARD ? scr_dashboard : screen == Screen::GRAPH ? scr_graph : scr_settings;
    if (!target) return;
    if (lv_screen_active() != main_screen) lv_screen_load(main_screen);
    lv_obj_update_layout(pages);
    lv_tileview_set_tile(pages, target, LV_ANIM_OFF);
    current_screen = screen;
    ui_refresh_alert_layout();
    // The warning lives on the shared top layer; redraw its text over the new screen.
    if (alert_active) lv_obj_invalidate(alert_banner);
}
Screen ui_get_current_screen() { return current_screen; }
uint32_t ui_handler() { return lv_timer_handler(); }

#else // NATIVE_BUILD && !SIMULATOR_BUILD
// Native test stubs
void ui_set_touch_calibration(const TouchCalibration&) {}
void ui_set_touch_calibration_callback(UiTouchCalibrationCb) {}
void ui_set_lid_timeout_callback(UiLidTimeoutCb) {}
void ui_init() {}
void ui_switch_screen(Screen) {}
Screen ui_get_current_screen() { return Screen::DASHBOARD; }
uint32_t ui_handler() { return 10; }
void ui_set_callbacks(UiSetpointCb, UiMeatTargetCb, UiAlarmAckCb) {}
void ui_set_settings_callbacks(UiUnitsCb, UiFanModeCb, UiNewSessionCb, UiFactoryResetCb) {}
void ui_set_wifi_callback(UiWifiActionCb) {}
void ui_set_lid_callbacks(UiLidEnabledCb, UiResumeLidCb, UiResumeLidCb) {}
#endif
