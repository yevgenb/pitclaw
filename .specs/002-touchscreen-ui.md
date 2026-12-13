# 002: LVGL Touchscreen UI

**Branch**: `feature/simulator-ui`
**Created**: 2026-02-18
**Status**: Implemented

## Current touchscreen

The WT32-SC01 Plus runs the [Ember Dial interface](../README.md#touchscreen)
locally on a 480 × 320 LCD. It works without Wi-Fi. The firmware uses
LVGL 9, PanelLan and LovyanGFX for the 8-bit parallel display and I²C touch.

![Home with a connected pit probe, one live meat reading and one empty channel](../docs/media/ember-dial-home.png)

- Home shows the orange pit dial, a white setpoint marker, two meat cards,
  elapsed time, Wi-Fi status and the fan and damper percentages.
- Tap the dial or a meat card to edit a target. Hold the dial or the lid
  prompt for 850 ms to pause or resume airflow. A short tap on the lid
  prompt does nothing.
- Swipe right from Home for Settings. Scroll vertically for damper setup,
  session controls, network details and factory reset.
- Swipe left from Home for Cook history. Tap a live reading to show or
  hide its trace. The dashed pit target follows the pit series.
- Unplugged probes show dashes. A short circuit raises a probe warning.
  A missing pit reading stops normal fan and damper operation.

See [the rendering and sampling notes](../docs/firmware-development.md#touchscreen-implementation)
for the palette, display buffers, idle work and timing.

### Graph History Buffer

The `GraphHistory` class stores up to 240 `GraphSlot` entries. When full, it condenses 240→120 by pairwise averaging (respecting validity flags), then continues appending from slot 120. Samples retain their elapsed times so the graph reflects the spacing between readings.

```cpp
struct GraphSlot {
    float pit, meat1, meat2, setpoint;
    bool pitValid, meat1Valid, meat2Valid;
    uint32_t elapsedSec;
};
```

### Setup Wizard Flow

Sequential screens with back/next navigation. QR code on the Wi-Fi screen encodes `WIFI:T:WPA;S:BBQ-Setup;P:bbqsetup;;` for automatic phone connection to the AP. Probe check screen shows live ADC readings. Hardware test briefly spins fan, sweeps servo, beeps buzzer. Completing the wizard sets `setupComplete: true` in config.

### Implementation

| Area | Files in `firmware/src/display/` |
| --- | --- |
| Screens, gestures and editors | `ui_init.cpp`, `ui_styles.h` |
| Temperature, alarm and output updates | `ui_update.cpp`, `ui_state.h` |
| Dial, timer, colors and glyphs | `ui_ember.cpp`, `ui_colors.h`, `fonts/` |
| History sampling and condensation | `graph_history.cpp` |
| First boot and damper calibration | `ui_setup_wizard.cpp`, `ui_damper_setup.cpp` |

### Checks

The [display checks](../firmware/test/ui/README.md) exercise swipe navigation,
alarm layouts, editor input, lid gestures and the first-boot wizard using the
production widgets. Run both palettes when changing screen colors.
The native graph tests cover history condensation. Build the firmware with
`pio run -e wt32_sc01_plus` and the desktop simulator with `pio run -e simulator`
from `firmware/`.
