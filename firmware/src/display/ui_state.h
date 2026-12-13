#pragma once
#include "../units.h"
#include "../config.h"
#include <stdint.h>

// UI input values and action callbacks use Fahrenheit. Only presentation and
// editor increments use the selected unit, so changing units cannot change a cook.
struct UiState {
    bool fahrenheit = true;
    bool lidEnabled = true, lidOpen = false, lidManual = false;
    uint16_t lidRemaining = 0;
    uint16_t lidTimeoutSeconds = LID_OPEN_TIMEOUT_MS / 1000;
    float temps[3] = {};
    bool connected[3] = {};
    float setpoint = 225;
    float targets[2] = {};
};
extern UiState ui_state;

inline float ui_display_temp(float f) {
    return ui_state.fahrenheit ? f : fahrenheitToCelsius(f);
}
inline const char* ui_unit_suffix() { return ui_state.fahrenheit ? "F" : "C"; }

void ui_refresh_editors();
void ui_refresh_temperature_layout();
void ui_set_meat_connected(unsigned index, bool connected);
void ui_refresh_alert_layout();
void ui_layout_alert(bool active, bool lidOnly);
void ui_graph_refresh_layout();
void ui_invalidate_plot();
void ui_invalidate_dashboard();
void ui_graph_toggle_probe(unsigned probe);
