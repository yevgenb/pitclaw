# Display interaction and lifecycle checks

These checks create the production widgets on a headless LVGL 480×320 display
with the board's RGB565 format and inject pointer events through LVGL's input
timer. They use a deterministic clock and do not measure ESP32 rendering or
physical touch latency. They are separate from the PlatformIO `native` tests,
which do not link LVGL.

- `test_boot_transition.cpp` checks splash lifetime, startup countdown, reset
  hold timing, and horizontal swipes across all three pages, including drags
  starting on cards, the chart, Settings controls and the slim page indicator.
  With a full history it tracks the position at the last flush of each frame.
  On a 10 ms test clock a 320 px drag over 160 ms must show at least eight
  positions, advance at most 40 px per frame and settle within 320 ms of
  release. It also exercises short flicks, reversals and both outer edges.
- `test_interactions.cpp` checks committed editor values, independent targets,
  Cancel, one-degree and held adjustments, bounds, Fahrenheit/Celsius conversion,
  condensed history timestamps, graph scaling and axis layout, hiding and
  restoring traces, probe gaps, session resets, alarms on all main screens and over
  editors, Settings scrolling, and setup navigation/test feedback. It also checks
  tap versus hold on the pit dial and lid prompt, progress feedback, cancellation by drag or
  timeout, one lid action per hold, temperature presets, timeout buttons,
  Settings scrolling, airflow modes, router status and higher-priority alarm
  overlap. Mid-swipe RGB565 comparisons check the cached pages against
  live widgets at identical offsets, including a populated history graph.
  RGB565 pixel checks verify degree mark alignment and centering
  across digit widths, negative/zero Celsius readings, disconnection and
  reconnection, and compact alarm layouts. The single-meat-probe capture
  checks the dashboard with both outputs at 100% and no meat targets.
  Tests also check equal-width timer digits, the 100-hour rollover and
  target entry on a disconnected card followed by reconnection.
  The physical touch-test screen is checked with five injected positions (including
  a deliberate offset), retained markers/readouts, close/reopen, and timeout with
  a held finger. The diagnostic is invoked directly in these tests; no Touch test entry appears
  in normal Settings. Actual panel alignment still requires touching the hardware.
  Calibration checks cover the measured Y correction, input beyond the original
  screen height, Cancel/timeout rollback, failed Save, successful Save, Reset,
  and bottom-edge swipes with corrected input. Config round trips and invalid
  calibration rejection run with `test/lid/run_checks.py`.
  Damper setup checks cover entry without movement, immediate saved-position tests,
  fallback to saved positions for incomplete/invalid edits, marking both endpoints,
  reversed travel, the three test positions, Stop signal, save failure, Save,
  Cancel, and a timeout that keeps setup open. The host controller checks also
  verify calibrated fault-close and suppression of blower/PID output in setup.

Build the simulator to obtain the matching LVGL library, then run both checks:

```sh
CPATH=/opt/homebrew/include pio run -e simulator
python3 test/ui/run_checks.py
```

The runner defaults to Homebrew SDL on macOS and `/usr` elsewhere. Supply
`--sdl-prefix /path/to/prefix` for another SDL installation. It compiles checks in
a temporary directory and removes the executables after running them.

To also capture the actual production screens as PNGs:

```sh
python3 test/ui/run_checks.py --capture-dir .pio/ui-screens
```

Add `--panel-colors` to check the darker gray fills sent to the SC01 Plus
LCD. The default uses the desktop simulator palette. Both render RGB565
pixels. A capture cannot reproduce the physical panel's brightness.

The capture process uses LVGL rendering and Python's standard library.
Rebuild the simulator after updating LVGL or its build flags. To refresh the
four touchscreen screenshots in the [project README](../../../README.md#touchscreen),
run these commands from `firmware/`.

```sh
python3 test/ui/run_checks.py --panel-colors --capture-dir .pio/ui-screens
cp .pio/ui-screens/dashboard-one-meat.png ../docs/media/ember-dial-home.png
cp .pio/ui-screens/dashboard.png ../docs/media/ember-dial-cook.png
cp .pio/ui-screens/settings.png ../docs/media/pitclaw-settings.png
cp .pio/ui-screens/graph.png ../docs/media/pitclaw-history.png
```

Keep the remaining captures in the ignored `.pio/` directory. The browser
dashboard screenshot comes from the simulator's web server.
