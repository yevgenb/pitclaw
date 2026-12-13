#include "ui_update.h"
#if !defined(NATIVE_BUILD) || defined(SIMULATOR_BUILD)
#include "ui_styles.h"
#include "ui_ember.h"
#include "ui_state.h"
#include "graph_history.h"
#include <stdio.h>
#include <initializer_list>
#include <string.h>
#include <time.h>
#include <math.h>

extern lv_obj_t *lbl_wifi_icon, *lbl_elapsed;
extern lv_obj_t *lbl_pit_temp, *lbl_setpoint;
extern lv_obj_t *lbl_meat1_temp, *lbl_meat2_temp, *lbl_meat1_target, *lbl_meat2_target, *lbl_meat1_est, *lbl_meat2_est;
extern lv_obj_t *meat_progress[2];
extern lv_obj_t *lbl_fan_pct, *lbl_damper_pct;
extern lv_obj_t *alert_banner, *lbl_alert_text, *btn_alert_ack;
extern lv_obj_t *lid_hint, *lid_icon, *btn_lid_toggle, *lbl_lid_enabled, *btn_lid_timeout_minus, *btn_lid_timeout_plus, *lbl_lid_timeout, *lbl_lid_compact;
extern lv_obj_t *chart_temps, *lbl_graph_target, *graph_target_key, *graph_empty;
extern lv_obj_t *graph_keys[3], *graph_values[3], *graph_endpoints[3];
extern lv_chart_series_t *ser_pit, *ser_meat1, *ser_meat2, *ser_setpoint;
extern lv_obj_t *graph_y_labels[5], *graph_x_labels[3];
extern lv_obj_t *btn_units_f, *btn_units_c, *btn_fan_only, *btn_fan_damper, *btn_damper_pri;
extern lv_obj_t *lbl_settings_wifi, *lbl_wifi_status, *lbl_wifi_ssid, *lbl_wifi_ip, *lbl_wifi_signal, *btn_wifi_action, *lbl_wifi_action;

UiState ui_state;
static GraphHistory s_history;
static bool graph_visible[3] = {true, true, true};
// LVGL's scatter series use integers. Keep tenths so slowly rising probes
// retain their slope when the graph zooms to one channel.
static constexpr int GRAPH_SCALE = 10;
static int32_t s_values[4][GRAPH_HISTORY_SIZE];
static int32_t s_times[GRAPH_HISTORY_SIZE];
static void sync_graph_arrays();

static void update_progress(int probe) {
    auto bar = meat_progress[probe];
    if (!bar) return;
    const float target = ui_state.targets[probe];
    if (!ui_state.connected[probe + 1] || target <= 32) {
        lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    // Use freezing as the common baseline in both display units.
    const float fraction = (ui_state.temps[probe + 1] - 32) / (target - 32);
    lv_bar_set_value(bar, lroundf(100 * fminf(1, fmaxf(0, fraction))), LV_ANIM_OFF);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_HIDDEN);
}

void ui_update_temps(float pit, float m1, float m2, bool pc, bool m1c, bool m2c) {
    ui_invalidate_dashboard();
    float values[] = {pit, m1, m2}; bool connected[] = {pc, m1c, m2c};
    lv_obj_t* labels[] = {lbl_pit_temp, lbl_meat1_temp, lbl_meat2_temp};
    const bool redraw = ui_state.connected[0] != (pc && isfinite(pit)) ||
                        (pc && isfinite(pit) && roundf(pit) != roundf(ui_state.temps[0]));
    for (int i = 0; i < 3; ++i) {
        const bool wasConnected = ui_state.connected[i];
        ui_state.temps[i] = values[i]; ui_state.connected[i] = connected[i] && isfinite(values[i]);
        if (!labels[i]) continue;
        if (i > 0 && wasConnected != ui_state.connected[i])
            ui_set_meat_connected(i - 1, ui_state.connected[i]);
        if (ui_state.connected[i]) UiStyle::text_fmt(labels[i], "%.0f", ui_display_temp(values[i]));
        else lv_label_set_text(labels[i], "---");
        lv_obj_set_style_text_color(labels[i], ui_state.connected[i] ? COLOR_TEXT : COLOR_TEXT_IDLE, 0);
        if (graph_values[i]) {
            if (ui_state.connected[i]) UiStyle::text_fmt(graph_values[i], "%.0f°", ui_display_temp(values[i]));
            else lv_label_set_text(graph_values[i], "---");
        }
    }
    if (redraw && lbl_pit_temp) lv_obj_invalidate(lv_obj_get_parent(lbl_pit_temp));
    update_progress(0);
    update_progress(1);
    ui_refresh_temperature_layout();
}
void ui_update_setpoint(float sp) {
    if (!isfinite(sp)) return;
    ui_invalidate_dashboard();
    if (lbl_pit_temp && sp != ui_state.setpoint) lv_obj_invalidate(lv_obj_get_parent(lbl_pit_temp));
    ui_state.setpoint = sp;
    if (lbl_setpoint) UiStyle::text_fmt(lbl_setpoint, "Set %.0f°", ui_display_temp(sp));
    if (lbl_graph_target) UiStyle::text_fmt(lbl_graph_target, "Pit set %.0f°", ui_display_temp(sp));
}
static void update_target(int probe, float target) {
    if (!isfinite(target)) return;
    ui_invalidate_dashboard();
    ui_state.targets[probe] = target;
    auto lbl = probe == 0 ? lbl_meat1_target : lbl_meat2_target;
    if (!lbl) return;
    if (target > 0) UiStyle::text_fmt(lbl, "Set %.0f°", ui_display_temp(target));
    else lv_label_set_text(lbl, "Set target");
    update_progress(probe);
}
void ui_update_meat1_target(float target) { update_target(0, target); }
void ui_update_meat2_target(float target) { update_target(1, target); }
void ui_set_units(bool fahrenheit) {
    ui_state.fahrenheit = fahrenheit;
    UiStyle::selected(btn_units_f, fahrenheit);
    UiStyle::selected(btn_units_c, !fahrenheit);
    ui_update_temps(ui_state.temps[0], ui_state.temps[1], ui_state.temps[2], ui_state.connected[0], ui_state.connected[1], ui_state.connected[2]);
    ui_update_setpoint(ui_state.setpoint);
    update_target(0, ui_state.targets[0]); update_target(1, ui_state.targets[1]);
    ui_refresh_editors(); sync_graph_arrays();
}
void ui_update_cook_timer(uint32_t, uint32_t elapsed, uint32_t) {
    ui_invalidate_dashboard();
    if (lbl_elapsed) UiStyle::text_fmt(lbl_elapsed, "%02lu:%02lu:%02lu", (unsigned long)(elapsed / 3600), (unsigned long)(elapsed / 60 % 60), (unsigned long)(elapsed % 60));
}
static void estimate(int probe, uint32_t epoch) {
    ui_invalidate_dashboard();
    auto label = probe == 0 ? lbl_meat1_est : lbl_meat2_est;
    if (!label) return;
    if (epoch) {
        time_t t = epoch; struct tm* tm = localtime(&t);
        if (tm) UiStyle::text_fmt(label, "~%02d:%02d", tm->tm_hour, tm->tm_min);
    } else lv_label_set_text(label, "");
}
void ui_update_meat1_estimate(uint32_t epoch) { estimate(0, epoch); }
void ui_update_meat2_estimate(uint32_t epoch) { estimate(1, epoch); }

void ui_update_lid_detection(bool enabled, bool active, uint16_t remainingSeconds, bool manual, uint16_t timeoutSeconds) {
    ui_invalidate_dashboard();
    ui_state.lidEnabled = enabled; ui_state.lidOpen = active; ui_state.lidRemaining = remainingSeconds; ui_state.lidManual = manual;
    if (btn_lid_toggle) {
        lv_label_set_text(lbl_lid_enabled, enabled ? "On" : "Off");
        lv_obj_set_state(btn_lid_toggle, LV_STATE_CHECKED, enabled);
    }
    ui_state.lidTimeoutSeconds = timeoutSeconds;
    if (lbl_lid_timeout) {
        UiStyle::text_fmt(lbl_lid_timeout, "%u:%02u", timeoutSeconds / 60, timeoutSeconds % 60);
        if (timeoutSeconds <= LID_TIMEOUT_MIN_SECONDS) lv_obj_add_state(btn_lid_timeout_minus, LV_STATE_DISABLED);
        else lv_obj_remove_state(btn_lid_timeout_minus, LV_STATE_DISABLED);
        if (timeoutSeconds >= LID_TIMEOUT_MAX_SECONDS) lv_obj_add_state(btn_lid_timeout_plus, LV_STATE_DISABLED);
        else lv_obj_remove_state(btn_lid_timeout_plus, LV_STATE_DISABLED);
    }
    if (lid_hint) {
        lv_label_set_text(lid_hint, active ? "Hold to close lid" : "Hold to open lid");
        lv_label_set_text(lid_icon, active ? Ember::Pause : Ember::Pot);
        for (auto item : {lid_hint, lid_icon})
            lv_obj_set_style_text_color(item, active ? COLOR_LID_PAUSE : COLOR_TEXT_MUTED, 0);
    }
    if (lbl_lid_compact && active)
        UiStyle::text_fmt(lbl_lid_compact, "Lid open\n%u:%02u", remainingSeconds / 60, remainingSeconds % 60);
    ui_refresh_alert_layout();
}

void ui_update_alerts(uint8_t alarm, bool lidOpen, bool fireOut, uint8_t errors) {
    if (!alert_banner) return;
    if (lidOpen && alarm == 2) alarm = 0; // Never present an expected drop as PIT LOW.
    const char* text = nullptr; bool acknowledge = alarm >= 1 && alarm <= 4;
    switch (alarm) {
        case 1: text = LV_SYMBOL_WARNING " PIT HIGH"; break;
        case 2: text = LV_SYMBOL_WARNING " PIT LOW"; break;
        case 3: text = LV_SYMBOL_WARNING " MEAT 1 DONE"; break;
        case 4: text = LV_SYMBOL_WARNING " MEAT 2 DONE"; break;
    }
    bool warning = false;
    char message[64];
    if (!text && fireOut) text = LV_SYMBOL_WARNING " FIRE MAY BE OUT";
    if (!text && errors) {
        snprintf(message, sizeof(message), "Probe error:%s%s%s", errors & 1 ? " Pit" : "", errors & 2 ? " Meat 1" : "", errors & 4 ? " Meat 2" : "");
        text = message; warning = true;
    }
    const bool lidOnly = !text && lidOpen;
    if (lidOnly) {
        text = "Lid opened";
        warning = true;
    }
    if (text) {
        lv_label_set_text(lbl_alert_text, text);
        lv_obj_set_width(lbl_alert_text, acknowledge ? 314 : 440);
        lv_obj_align(lbl_alert_text, LV_ALIGN_LEFT_MID, 12, 0);
        lv_obj_set_style_bg_color(alert_banner, warning ? COLOR_ORANGE : COLOR_DANGER, 0);
        lv_obj_set_style_text_color(lbl_alert_text, warning ? COLOR_BG : COLOR_TEXT, 0);
    }
    if (acknowledge) lv_obj_remove_flag(btn_alert_ack, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(btn_alert_ack, LV_OBJ_FLAG_HIDDEN);
    ui_layout_alert(text != nullptr, lidOnly);
}
void ui_update_output_bars(float fan, float damper) {
    ui_invalidate_dashboard();
    if (!isfinite(fan)) fan = 0;
    if (!isfinite(damper)) damper = 0;
    fan = fminf(100, fmaxf(0, fan)); damper = fminf(100, fmaxf(0, damper));
    if (lbl_fan_pct) UiStyle::text_fmt(lbl_fan_pct, "%.0f%%", fan);
    if (lbl_damper_pct) UiStyle::text_fmt(lbl_damper_pct, "%.0f%%", damper);
}
void ui_update_wifi(bool connected) {
    ui_invalidate_dashboard();
    if (!lbl_wifi_icon) return;
    lv_label_set_text(lbl_wifi_icon, connected ? Ember::Wifi : Ember::WifiOff);
    lv_obj_set_style_text_color(lbl_wifi_icon, connected ? COLOR_TEXT_DIM : COLOR_RED, 0);
}

static int32_t graph_min = 50, graph_max = 250;
void ui_graph_refresh_layout() {
    if (!chart_temps) return;
    ui_invalidate_plot();
    // Styles are lazy in LVGL, including on an inactive screen. Resolve a
    // height change before positioning the external labels beside the grid.
    lv_obj_update_layout(chart_temps);
    const int height = lv_obj_get_height(chart_temps);
    const int top = lv_obj_get_y(chart_temps);
    const bool empty = lv_obj_has_flag(chart_temps, LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i < 5; ++i) {
        auto label = graph_y_labels[i];
        lv_obj_set_flag(label, LV_OBJ_FLAG_HIDDEN, empty || (height < 100 && i % 2 != 0));
        UiStyle::text_fmt(label, "%ld°", (long)(graph_max - (graph_max - graph_min) * i / 4));
        lv_obj_set_y(label, top + height * i / 4 - ember_caption.line_height / 2);
    }
    for (auto label : graph_x_labels) {
        lv_obj_set_flag(label, LV_OBJ_FLAG_HIDDEN, empty);
        lv_obj_set_y(label, top + height + 7);
    }
    const auto count = s_history.getCount();
    lv_chart_series_t* probes[] = {ser_pit, ser_meat1, ser_meat2};
    for (int i = 0; i < 3; ++i) {
        const bool show = !empty && graph_visible[i] && count && s_values[i][count - 1] != LV_CHART_POINT_NONE;
        lv_obj_set_flag(graph_endpoints[i], LV_OBJ_FLAG_HIDDEN, !show);
        if (!show) continue;
        lv_point_t end;
        lv_chart_get_point_pos_by_id(chart_temps, probes[i], count - 1, &end);
        lv_obj_set_pos(graph_endpoints[i], lv_obj_get_x(chart_temps) + end.x - 5, top + end.y - 5);
    }
}
static void format_elapsed(char* text, size_t size, uint32_t seconds) {
    if (seconds >= 3600) snprintf(text, size, "%luh %02lum", (unsigned long)(seconds / 3600), (unsigned long)(seconds / 60 % 60));
    else if (seconds >= 60 && seconds % 60) snprintf(text, size, "%lum %02lus", (unsigned long)(seconds / 60), (unsigned long)(seconds % 60));
    else if (seconds >= 60) snprintf(text, size, "%lum", (unsigned long)(seconds / 60));
    else snprintf(text, size, "%lus", (unsigned long)seconds);
}

static void set_probe_visible(unsigned probe, bool visible) {
    graph_visible[probe] = visible;
    lv_chart_series_t* probes[] = {ser_pit, ser_meat1, ser_meat2};
    lv_chart_hide_series(chart_temps, probes[probe], !visible);
    if (probe == 0) {
        lv_chart_hide_series(chart_temps, ser_setpoint, !visible);
        lv_obj_set_flag(graph_target_key, LV_OBJ_FLAG_HIDDEN, !visible);
    }
    auto key = graph_keys[probe];
    auto dot = lv_obj_get_child(key, 0);
    const auto color = lv_chart_get_series_color(chart_temps, probes[probe]);
    lv_obj_set_style_bg_opa(dot, visible ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_text_color(lv_obj_get_child(key, 1), visible ? color : COLOR_TEXT_DIM, 0);
    lv_obj_set_style_text_color(graph_values[probe], visible ? COLOR_TEXT : COLOR_TEXT_DIM, 0);
}

void ui_graph_toggle_probe(unsigned probe) {
    if (probe >= 3 || !graph_keys[probe]) return;
    const int visibleCount = graph_visible[0] + graph_visible[1] + graph_visible[2];
    if (visibleCount == 1 && graph_visible[probe]) return;
    set_probe_visible(probe, !graph_visible[probe]);
    sync_graph_arrays();
}

static void sync_graph_arrays() {
    if (!chart_temps) return;
    uint16_t count = s_history.getCount();
    lv_chart_set_point_count(chart_temps, count < 2 ? 2 : count);
    float lo = INFINITY, hi = -INFINITY;
    bool hasReadings = false;
    for (uint16_t i = 0; i < (count < 2 ? 2 : count); ++i) {
        s_times[i] = 0;
        for (auto& values : s_values) values[i] = LV_CHART_POINT_NONE;
        if (i >= count) continue;
        const auto& slot = s_history.getSlot(i);
        s_times[i] = slot.elapsedSec - s_history.getStartSec();
        float f[] = {slot.pit, slot.meat1, slot.meat2, slot.setpoint};
        bool valid[] = {slot.pitValid, slot.meat1Valid, slot.meat2Valid, true};
        for (int j = 0; j < 4; ++j) if (valid[j] && isfinite(f[j])) {
            float value = ui_display_temp(f[j]);
            s_values[j][i] = lroundf(value * GRAPH_SCALE);
            if (!graph_visible[j == 3 ? 0 : j]) continue;
            if (j != 3) hasReadings = true;
            lo = fminf(lo, value); hi = fmaxf(hi, value);
        }
    }
    if (isfinite(lo)) {
        // Use four equal intervals, leaving space around the traces and endpoint dots.
        const int padding = ui_state.fahrenheit ? 5 : 2;
        const int center = lroundf((lo + hi) / (2 * padding)) * padding;
        for (int step : {2, 5, 10, 15, 20, 25, 30, 40, 50, 60, 75, 100, 125, 150, 200, 250}) {
            graph_min = center - 2 * step;
            graph_max = center + 2 * step;
            if (graph_min <= lo - padding && graph_max >= hi + padding) break;
        }
    } else { graph_min = ui_state.fahrenheit ? 50 : 0; graph_max = ui_state.fahrenheit ? 250 : 120; }
    lv_chart_set_range(chart_temps, LV_CHART_AXIS_PRIMARY_Y, graph_min * GRAPH_SCALE, graph_max * GRAPH_SCALE);
    uint32_t duration = count ? s_history.getEndSec() - s_history.getStartSec() : 0;
    lv_chart_set_range(chart_temps, LV_CHART_AXIS_PRIMARY_X, 0, duration ? duration : 60);
    for (int i = 0; i < 3; ++i) {
        char label[32]; format_elapsed(label, sizeof(label), duration * (uint64_t)i / 2);
        lv_label_set_text(graph_x_labels[i], label);
    }
    const bool waiting = count < 2 || !duration;
    const bool empty = waiting || !hasReadings;
    lv_obj_set_flag(chart_temps, LV_OBJ_FLAG_HIDDEN, empty);
    lv_obj_set_flag(graph_empty, LV_OBJ_FLAG_HIDDEN, !empty);
    if (empty) lv_label_set_text(graph_empty, waiting ? "Collecting temperature history" : "No readings for selected probes");
    ui_graph_refresh_layout(); lv_chart_refresh(chart_temps);
}
void ui_graph_init() {
    lv_chart_series_t* series[] = {ser_pit, ser_meat1, ser_meat2, ser_setpoint};
    for (int i = 0; i < 4; ++i) {
        for (auto& value : s_values[i]) value = LV_CHART_POINT_NONE;
        lv_chart_set_ext_y_array(chart_temps, series[i], s_values[i]);
        lv_chart_set_ext_x_array(chart_temps, series[i], s_times);
    }
    sync_graph_arrays();
}
void ui_graph_add_point(float pit, float meat1, float meat2, float sp, bool pd, bool m1d, bool m2d, uint32_t elapsed) {
    s_history.addPoint(pit, meat1, meat2, sp, pd, m1d, m2d, elapsed); sync_graph_arrays();
}
void ui_graph_clear() {
    s_history.clear();
    for (unsigned i = 0; i < 3; ++i) {
        if (!graph_visible[i]) set_probe_visible(i, true);
    }
    sync_graph_arrays();
}
static const char* rssi_quality(int rssi) {
    if (rssi == 0)    return "N/A";
    if (rssi >= -50)  return "Excellent";
    if (rssi >= -60)  return "Good";
    if (rssi >= -70)  return "Fair";
    return "Weak";
}

void ui_update_wifi_info(const WifiInfo& info) {
    if (lbl_wifi_status) {
        const char* status = info.gatewayLost ? "Router unreachable" :
                             info.connected ? "Connected" : info.apMode ? "AP mode" : "Disconnected";
        const auto color = info.gatewayLost || info.apMode ? COLOR_ORANGE :
                           info.connected ? COLOR_MEAT2 : COLOR_RED;
        lv_label_set_text(lbl_wifi_status, status);
        lv_obj_set_style_text_color(lbl_wifi_status, color, 0);
        lv_label_set_text(lbl_settings_wifi, info.connected && !info.gatewayLost ? Ember::Wifi : Ember::WifiOff);
        lv_obj_set_style_text_color(lbl_settings_wifi, color, 0);
    }

    if (lbl_wifi_ssid) {
        char buf[48];
        if (info.ssid && info.ssid[0]) {
            snprintf(buf, sizeof(buf), "SSID: %s", info.ssid);
        } else {
            snprintf(buf, sizeof(buf), "SSID: ---");
        }
        lv_label_set_text(lbl_wifi_ssid, buf);
    }

    if (lbl_wifi_ip) {
        char buf[64];
        if (info.connected && !info.apMode) {
            snprintf(buf, sizeof(buf), "IP: %s  (bbq.local)", info.ip ? info.ip : "---");
        } else if (info.ip && info.ip[0]) {
            snprintf(buf, sizeof(buf), "IP: %s", info.ip);
        } else {
            snprintf(buf, sizeof(buf), "IP: ---");
        }
        lv_label_set_text(lbl_wifi_ip, buf);
    }

    if (lbl_wifi_signal) {
        char buf[32];
        if (info.connected && !info.apMode && info.rssi != 0) {
            snprintf(buf, sizeof(buf), "Signal: %d dBm (%s)", info.rssi, rssi_quality(info.rssi));
        } else {
            snprintf(buf, sizeof(buf), "Signal: ---");
        }
        lv_label_set_text(lbl_wifi_signal, buf);
    }

    // Toggle button label between Disconnect and Reconnect
    if (lbl_wifi_action) {
        if (info.connected || info.apMode) {
            lv_label_set_text(lbl_wifi_action, "Disconnect");
        } else {
            lv_label_set_text(lbl_wifi_action, "Reconnect");
        }
    }
}

void ui_update_settings_state(bool fahrenheit, const char* mode) {
    ui_set_units(fahrenheit);
    UiStyle::selected(btn_fan_only, mode && strcmp(mode, "fan_only") == 0);
    UiStyle::selected(btn_fan_damper, mode && strcmp(mode, "fan_and_damper") == 0);
    UiStyle::selected(btn_damper_pri, mode && strcmp(mode, "damper_primary") == 0);
}
#else // NATIVE_BUILD && !SIMULATOR_BUILD
// Native test stubs
void ui_update_temps(float, float, float, bool, bool, bool) {}
void ui_update_setpoint(float) {}
void ui_update_cook_timer(uint32_t, uint32_t, uint32_t) {}
void ui_update_meat1_target(float) {}
void ui_update_meat2_target(float) {}
void ui_update_meat1_estimate(uint32_t) {}
void ui_update_meat2_estimate(uint32_t) {}
void ui_update_alerts(uint8_t, bool, bool, uint8_t) {}
void ui_update_lid_detection(bool, bool, uint16_t, bool, uint16_t) {}
void ui_update_output_bars(float, float) {}
void ui_update_wifi(bool) {}
void ui_update_wifi_info(const WifiInfo&) {}
void ui_graph_init() {}
void ui_graph_add_point(float, float, float, float, bool, bool, bool, uint32_t) {}
void ui_graph_clear() {}
void ui_update_settings_state(bool, const char*) {}
void ui_set_units(bool) {}
#endif
