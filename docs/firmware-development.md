# Firmware Development

Guide for building, flashing, testing, and understanding the Pit Claw firmware.

## Prerequisites

### Quick Setup (Windows)

```powershell
# Run from an elevated (Admin) PowerShell in the repo root
powershell -ExecutionPolicy Bypass -File scripts\setup-dev.ps1
```

This installs Git, Python, Node.js, PlatformIO CLI, and OpenSCAD. The script is idempotent — safe to run again anytime.

### Manual Install

If you prefer to install tools yourself (or you're not on Windows):

1. [Git](https://git-scm.com/)
2. [Python 3.12+](https://www.python.org/)
3. [PlatformIO CLI](https://docs.platformio.org/en/latest/core/installation.html) — `pip install platformio`
4. [VS Code](https://code.visualstudio.com/) + [PlatformIO extension](https://platformio.org/install/ide?install=vscode) (recommended)

## Build Commands

All commands run from the `firmware/` directory.

```bash
# Build firmware
pio run -e wt32_sc01_plus

# Flash firmware via USB
pio run -e wt32_sc01_plus --target upload

# Build simulator (desktop, no hardware needed)
pio run -e simulator

# Clean build artifacts
pio run --target clean

# Serial monitor
pio device monitor --baud 115200
```

## Testing

```bash
# Desktop unit tests (PID, prediction, alarms — no hardware)
pio test -e native

# Single test suite
pio test -e native --filter test_desktop/test_pid

# On-device integration tests (requires connected hardware)
pio test -e wt32_sc01_plus

# Headless production LVGL checks (build the simulator first)
python3 test/ui/run_checks.py
python3 test/ui/run_checks.py --panel-colors

# Real QuickPID, configuration, diagnostic JSON and command integration
python3 test/lid/run_checks.py

# Authentication and HTTP/WebSocket adapter integration
python3 test/auth/run_checks.py

# Browser-independent web regressions (POSIX shell)
for test in test/web/*.cjs; do node "$test"; done
```

Tests use the Unity framework with two environments:
- **`native`** — runs on desktop, tests pure logic (PID, prediction, alarms, fan logic, temperature conversion)
- **`wt32_sc01_plus`** — runs on device, tests hardware integration (ADC, fan PWM, servo, buzzer, I2C)

## OTA Updates

After the initial USB flash, firmware can be updated over Wi-Fi:

1. Open `http://bbq.local/update` in a browser
2. Upload the `.bin` file from `.pio/build/wt32_sc01_plus/firmware.bin`
3. The device reboots with the new firmware

The web UI is bundled in firmware. LittleFS configuration and session data are
preserved across firmware updates.
Restart ends web login sessions and resets runtime pit/meat targets. The pit
starts at 225°F and meat targets are cleared; saved calibration, fan/lid settings,
authentication and retained session data remain. Sign back in after OTA.

### Wi-Fi event diagnostics

In the web dashboard, open **Settings → Diagnostics → Download Wi-Fi log**.
The `api/wifi-log` endpoint, relative to the installation root, uses the dashboard's existing access policy
and is excluded from service-worker caching. It records station start/stop,
association, disconnection reason codes, IP acquisition/loss, and authentication
changes, gateway checks and recovery attempts. Each event includes boot number, UTC time when synchronized, uptime,
signal strength (the last known value after a disconnect), IP/gateway, driver
status flags and free heap. Passwords and SSIDs are not recorded.

The RAM ring retains 32 fixed 32-byte records. Its checkpoint is exactly 1,040
bytes; an atomic temporary file can briefly hold a second checkpoint. Filesystem
metadata adds a few blocks, but log files never grow. Only changed logs are saved,
at most once per minute, including during event storms or write failures. A
power loss can discard the newest buffered entries; the last committed snapshot
survives restart and OTA. Factory reset clears it. Wi-Fi callbacks only add RAM
records. The main loop handles filesystem writes.

While connected with an IPv4 address and default gateway, the controller sends
one ICMP echo to that gateway about every 10 seconds. The ESP32 ping task
waits up to one second for the reply while the control loop continues.

| Event | Meaning |
| --- | --- |
| `gateway_verified` | The gateway answered and automatic gateway recovery is armed. |
| `gateway_unverified` | The first three checks received no reply. Checks continue. Routers that filter all pings can still serve the dashboard. |
| `gateway_lost` | Three consecutive checks missed after an earlier reply. Settings shows **Router unreachable**. |
| `gateway_reconnect` | The controller requested a station reconnect using its saved credentials. It keeps checking for a gateway reply. |
| `gateway_radio_restart` | Three more checks failed after reassociation. The controller turns Wi-Fi off for one second, then starts the station using its saved credentials. |
| `gateway_restored` | The gateway answered again after a confirmed loss. |

Getting an IP alone does not confirm recovery. When reassociation is fast,
the first fresh probe starts on the next 10-second check. The third failed
result arrives about 40 seconds after the initial reconnect request.
Automatic radio restarts are limited to one every five minutes. A new loss
after verified recovery can still trigger an ordinary reconnect in that
interval. Active firmware uploads defer both gateway recovery steps. A
manual disconnect or setup request cancels a pending radio restart.

If the station loses its Wi-Fi association, it retries with increasing delays
up to one minute until the router returns. Manual Disconnect leaves the radio
off until the user reconnects or opens setup. Provisioning uses its usual
portal. A gateway reply confirms connectivity between the ESP32 and the router
at the time of that check. The web dashboard and other clients can have their
own connectivity problems.

## Architecture

### Source Layout

```
firmware/
  src/
    main.cpp                    # Setup + main loop (Arduino setup/loop pattern)
    config.h                    # Pin assignments, constants, defaults
    config_manager.h/.cpp       # Load/save config.json on LittleFS
    wifi_manager.h/.cpp         # WiFiManager captive portal, mDNS, auto-reconnect
    wifi_event_log.h            # Bounded event ring and rate-limited LittleFS checkpoints
    wifi_event_json.h           # Credential-free diagnostic JSON serialization
    ota_manager.h/.cpp          # Web-based OTA firmware update endpoint
    pid_controller.h/.cpp       # PID wrapper (QuickPID + lid-open, startup, split-range)
    temp_manager.h/.cpp         # ADS1115 reading, Steinhart-Hart, EMA filtering
    temp_predictor.h/.cpp       # Rolling linear regression for done-time prediction
    fan_controller.h/.cpp       # PWM output with kick-start, long-pulse, min-speed
    servo_controller.h/.cpp     # Damper servo control
    alarm_manager.h/.cpp        # Threshold logic, hysteresis, buzzer + web triggers
    cook_session.h/.cpp         # Session state, circular buffer, LittleFS persistence
    error_manager.h/.cpp        # Probe shorts, fire-out and Wi-Fi error state
    web_protocol.h/.cpp         # Shared WebSocket protocol (message building/parsing)
    web_server.h/.cpp           # ESPAsyncWebServer, REST + WebSocket handlers
    split_range.h               # Fan + damper coordination from PID output
    units.h                     # Temperature unit conversion utilities
    display/
      ui_init.h/.cpp            # LVGL screen setup (dashboard, graph, settings)
      ui_update.h/.cpp          # Real-time widget updates
      ui_ember.h/.cpp           # Pit dial, timer digit spacing and icon definitions
      fonts/                    # Compiled Inter and Lucide glyph subsets and notices
      ui_state.h                # Shared values, display units and layout hooks
      ui_styles.h               # Common buttons, cards and labels
      ui_setup_wizard.h/.cpp    # First-boot setup wizard screens
      ui_colors.h               # Shared LVGL color constants
      graph_history.h/.cpp      # Adaptive-condensing graph history buffer
    simulator/                  # Desktop simulator (see web-development.md)
      sim_main.cpp              # SDL2 + mongoose main loop
      sim_thermal.h/.cpp        # Charcoal smoker physics simulation
      sim_profiles.h            # Pre-built cook profiles
      sim_web_server.h/.cpp     # Mongoose HTTP + WebSocket server
      mongoose.h/.c             # Mongoose embedded web server library
  data/                         # Web UI files (embedded in device firmware)
  test/
    test_desktop/               # Native tests
    test_embedded/              # On-device tests
    ui/                         # Headless LVGL interaction and rendering checks
  platformio.ini
```

### Key Modules

**PID Controller** (`pid_controller.h/.cpp`) — wraps QuickPID with proportional-on-measurement, derivative-on-measurement, and clamped anti-windup throughout warm-up and settling. Conditional anti-windup previously drained demand during a rapid rise around 200°F against a 225°F target, nearly closing the air before the pit reached temperature. Clamping keeps accumulated demand bounded while allowing persistent errors to build correction; proportional and derivative braking still operate. Target changes, faults and lid recovery reset PID history. Includes temperature-based lid detection with a warm-up guard, an adjustable timeout and shared UI controls.

The default tuning is P=4.0, I=0.03, D=5.0. The integral gain was increased from
0.02 after a physical warm-up test stalled near 210°F with a 225°F target and low
airflow commands. This makes persistent shortfalls build output faster; it is a
trial tuning, not a guarantee of settling time or overshoot for every smoker.
Keep the exhaust position consistent when comparing cook tests. Startup fan/damper
commands and actual vent restrictions both affect the warm-up response.

**Temperature Manager** (`temp_manager.h/.cpp`) — reads ADS1115 ADC via I2C, converts raw ADC counts to temperature using Steinhart-Hart equation, applies EMA (exponential moving average) filtering, and supports per-probe calibration offsets.

**Fan + Damper Split-Range** (`split_range.h`) — the PID produces a single 0-100% output mapped to both actuators:
- Damper: linearly maps full PID range (0% = closed, 100% = open)
- Fan: activates above configurable threshold (default 30%), scales within its own min-max range
- Three modes: fan-only, fan+damper coordinated, damper-primary with fan boost

**Cook Session** (`cook_session.h/.cpp`) — keeps 600 samples (about 50 minutes at five-second intervals) in a circular RAM buffer, flushed to LittleFS every 60 seconds for recovery. The web CSV download and reconnect history replay export that retained window, not a complete multi-hour cook archive. Starting a new session replaces the previous one.

**Error Manager** (`error_manager.h/.cpp`) supplies the web error list and
the touchscreen's probe warning mask. Only short circuits set probe error bits.
The temperature manager separately tracks whether a reading is usable.
Fire-out detection checks for a sustained drop of at least 2°F per minute
over 10 minutes with the fan at 95% or higher.

### Configuration

Persistent settings live in `config.json` on LittleFS and survive firmware OTA.
WiFiManager provisions the network through ESP32 station credentials in NVS.
Runtime pit/meat targets and web login sessions are not persisted. Pushover fields
remain in the configuration schema, but notification delivery is not implemented.

```json
{
  "wifi": { "ssid": "", "password": "" },
  "units": "F",
  "pid": { "p": 4.0, "i": 0.03, "d": 5.0, "tuningVersion": 2 },
  "fan": { "mode": "fan_and_damper", "minSpeed": 15, "fanOnThreshold": 30 },
  "probes": {
    "pit":   { "name": "Pit",    "a": 7.3431401e-04, "b": 2.1574370e-04, "c": 9.5156860e-08, "offset": 0.0 },
    "meat1": { "name": "Meat 1", "a": 7.3431401e-04, "b": 2.1574370e-04, "c": 9.5156860e-08, "offset": 0.0 },
    "meat2": { "name": "Meat 2", "a": 7.3431401e-04, "b": 2.1574370e-04, "c": 9.5156860e-08, "offset": 0.0 }
  },
  "alarms": {
    "pitBand": 15,
    "pushover": { "enabled": false, "userKey": "", "apiToken": "" }
  },
  "setupComplete": false
}
```

On boot, the exact legacy factory PID tuple (4.0, 0.02, 5.0) without a current
`tuningVersion` migrates to the new integral gain and is saved. Custom tunings are
preserved. To explicitly retain or restore I=0.02, save it with `tuningVersion: 2`.

### Technical Constants

**Thermoworks Pro-Series Steinhart-Hart Coefficients:**
- A = 7.3431401e-04, B = 2.1574370e-04, C = 9.5156860e-08
- Reference resistor: 10K ohm (1% metal film)
- 0.1uF ceramic filter cap on each ADC input

**PID Defaults (HeaterMeter-derived):**
- P = 4.0, I = 0.03, D = 5.0
- Each probe is sampled once per second with exponential smoothing (default α = 0.2).
- PID compute: every 4 seconds
- Lid detection: arm after 30 seconds within ±2% of target; trigger below 94%, recover at 98%, timeout defaults to two minutes (30–600 seconds, in 30-second steps).

**Fan Control:**
- PWM frequency: 100 Hz with 10-bit duty resolution (provisional; bench-verify the blower)
- Kick-start: 100% for 500ms
- Long-pulse mode below 10% (10s cycle)
- Min sustained speed: 15%

## Lid-open pause

The detector uses the internal Fahrenheit pit reading and target. It first waits
for 30 continuous seconds within ±2% of the target, checked with each 4-second PID
update. Only then can a reading below 94% of target trigger a pause. A setpoint
change or pit-probe fault clears and disarms automatic detection. An explicit
manual pause remains bounded by its original deadline; the probe interlock still
holds outputs off whenever the pit probe is invalid.

During a pause the fan is off, including any kick-start. Fan + Damper and Damper
Primary close the damper; Fan Only preserves its normal fully-open damper command.
The probe-fault interlock always stops the fan and closes the damper in every mode.

An automatic pause ends when the temperature reaches at least 98% of target, after a
configured timeout, when **Close lid** is pressed, or when detection is disabled.
PID integral/derivative history is reset using the current reading before control
resumes. Every exit requires a fresh settling period before another automatic pause can
trigger, so a still-cold pit cannot immediately retrigger it.

- On the touchscreen, hold the pit dial or the lid prompt for 850 ms to
  start or end a lid pause. A short tap on the dial edits the setpoint.
  The lid prompt ignores short taps. A drag cancels the hold. The
  dashboard shows the countdown beside the timer and highlights the hold
  prompt during a pause. Swipe right from Home for **Auto lid detection** and
  **Lid timeout**. Scroll down for damper setup, sessions and connectivity.
  Swipe left from Home for the temperature graph.
- Web: **Settings → Lid detection** uses the same device setting. **Open lid /
  Close lid** is in the header; Settings has **Lid timeout (seconds)**. The pause banner displays remaining
  time without a second action button.
- Detection defaults to On, including when loading an older config. The setting is
  saved as `lid.enabled` in `/config.json`; it persists across device restarts.
  Close lid clears one pause without disabling future detection.
- Timeout defaults to 120 seconds and is saved as `lid.timeoutSeconds`. Valid values
  are 30–600 seconds in 30-second steps. It applies to automatic and manual pauses.
  Changing it during a pause keeps the original start time; shortening below the
  elapsed time ends the pause on the next control update. Temperature recovery can
  still end an automatic pause earlier. Invalid stored values use the default.

This is temperature inference, not a lid-position sensor. It retains the existing
6% threshold after arming; it does not measure the rate of cooling. Physical
blower behavior and PID tuning still need testing on the smoker.

Regression coverage: `pio test -e native` includes deterministic state/timer and
output-interlock tests. `python test/lid/run_checks.py` tests the actual QuickPID
engine, JSON command parsing and configuration migration/round-trips using cached
firmware dependencies. `python test/ui/run_checks.py` taps production LVGL controls;
`node test/web/test_lid_controls.cjs` checks browser commands and state synchronization.
The firmware build now embeds the `data/` web assets, so a firmware-only update
deploys both interfaces without replacing LittleFS configuration or session files.
Do not upload a fresh filesystem image just to update the web UI on a device with
saved settings/history. The simulator still serves `data/` directly for development.

### Touchscreen implementation

Home is the center tile. Settings is on the left and Cook history on the
right. The page indicator is passive. A horizontal swipe works across
the viewport, including the dial, while Settings scrolls vertically.
The [touchscreen guide](../README.md#touchscreen) shows all three screens.

The timer reuses the Inter glyphs with 11-pixel digit widths so its separators
stay fixed. The lid prompt and output labels are muted while the percentages
remain white. The lid prompt turns amber during an airflow pause. An unplugged
meat probe keeps its target editor and shows a hollow colored dot.

`ui_colors.h` selects darker fills for the physical panel. The headless test
runner uses the desktop palette by default. Pass `--panel-colors` to use
the panel values. Both modes capture the same 480 × 320 RGB565 layout.
For [capture commands and coverage](../firmware/test/ui/README.md), see the
display test guide.

The generated C files in [fonts](../firmware/src/display/fonts/) include
their `lv_font_conv` options. PlatformIO builds those files directly. The
font converter and its source packages are only needed to change the glyphs.

### Swipe rendering and probe timing

The WT32-SC01 Plus uses two 480 × 40 RGB565 buffers in internal RAM. DMA
transfers one strip to the panel while LVGL renders the next. The refresh
and animation timers request a frame every 16 ms and touch is polled every
8 ms. These periods are scheduling targets. Actual frame time depends on
rendering and the display bus.

Horizontal swipes use two 480 × 320 page images in PSRAM (600 KiB total).
Home and the history plot can be prepared during idle time. Only the page
contents move. Alarms stay on the live overlay, and the widgets resume
drawing when motion stops. The plot has its own 386 × 154 RGB565 buffer.
Each cache can fall back to normal LVGL rendering if allocation fails.

The ADS1115 starts a scan once per second. The main loop starts each
single-shot conversion and checks for completion on a later pass, beginning
with the supply reference and then the pit probe. A conversion that is
still busy after 100 ms makes all probes unavailable until the next scan.

### Physical touch alignment check

Touch test is hidden in normal builds; saved calibration remains applied. A
service build can enable the entry with `-DPITCLAW_SHOW_TOUCH_TEST=1`.
Use **Settings → Touch test** in that build to check coordinates from the physical
touchscreen. Tap the center of each numbered cross and lift your finger. The orange
ring stays at the reported position and the readout shows its X/Y coordinates.
Targets 1–5 are at (48,100), (432,100), (240,160), (48,236), and (432,236).
The same input coordinates drive the normal buttons. A consistent displacement
suggests a coordinate correction; missed taps or jumping positions need
input-driver/sensing investigation instead. Software-only hitbox tests do not
establish physical alignment.

For a device with measured correction values, **Try calibration** previews its
vertical correction. Retap the targets, then choose **Save calibration** only if
the orange ring aligns with your finger. **Cancel** or the 60-second timeout
restores the saved mapping. **Reset calibration** disables a saved correction,
retaining its values so it can be tried again. Failed saves leave the preview
unsaved. The test reports the corrected coordinates during preview and after Save.

`config.json` stores `touch.enabled`, `touch.yScale`, and `touch.yOffset`.
Absent/invalid settings preserve the panel's original mapping. A prepared profile
uses `enabled: false` until the owner saves it on the screen. Correction is applied
after panel rotation and before screen bounds: `y = yScale * reportedY + yOffset`.
X is unchanged. The reported Y readings 98, 101, 167, 257, 259 at targets
100, 100, 160, 236, 236 fit scale 0.85704777 and offset 15.216774, with a largest
fit residual of 1.8 pixels. These are measured device values, not firmware defaults;
physical verification, especially near the screen edges, is still required.

**Close test** returns to Settings. The test also closes after 60 seconds, waiting
for any held finger to lift before normal controls respond again. Cook control keeps
running during the test.

### Damper endpoint calibration

The damper percentage is a command, not physical position feedback. In
**Settings → Damper setup**, the blower is stopped and PID output is suspended.
Opening setup keeps the current servo command; it does not move to an endpoint.
Use the **±10 / ±50** microsecond adjustments to move the flap gradually. Mark
**Set closed** when it is physically closed without forcing its stop, then move
to the desired open position and mark **Set open**. The **0% / 50% / 100%** test
buttons are always enabled in setup, including after Stop or idle timeout. They
use the saved endpoints immediately, with no adjustments, marking or saving
required. Once both new endpoints are marked and at least 20 µs apart, the buttons
preview those new positions and **Save & exit** becomes available. Partial or
invalid edits keep testing the saved positions. Testing itself never saves changes.

Closed and open can be in either numeric order, so reversed linkages need no
separate direction switch. `config.json` stores `damper.closedUs` and
`damper.openUs`. Old configs preserve the previous 544/1472 µs endpoints; invalid
values fall back to those defaults. Pulse commands stay within the existing
544–2400 µs driver range; these electrical limits do not establish the linkage's
safe mechanical travel. Saved endpoints also apply to startup and fault-close.

**Stop signal**, or 60 seconds without an adjustment/test/mark, detaches servo
pulses. Servo power remains connected. Setup stays open with the blower off;
an explicit adjustment/test resumes pulses. **Cancel** discards draft endpoints.
Save failure leaves the draft open and the live mapping unchanged. Save & exit
and Cancel return to normal control after a fresh PID computation, respecting any
remaining lid pause. During manual setup the servo is deliberately controlled by
the setup buttons even without a pit probe; the blower stays off in every mode.
Outside setup, the normal pit-probe fault interlock closes the calibrated damper.

Servo output uses dedicated LEDC channel 2 / timer 1 at 50 Hz and 14-bit
resolution (about 1.22 µs per tick), separate from the blower, buzzer, and display
backlight timers. Stop clears the duty, disconnects GPIO13 from PWM, and holds it
low. The next adjustment preloads its requested duty before reconnecting the pin
and reapplies it after attachment. Arduino's attach reads the previous latched
duty, so the second write is necessary when the new pulse has not reached the next
20 ms frame yet. Normal updates change duty without restarting the timer. Setup failure leaves the
signal low. The earlier ESP32Servo 3.2.1 backend used 10-bit pulse steps (~19.53 µs)
and its ESP32-S3 MCPWM detach path did not disconnect the hardware output.

`GET /api/servo` exposes the PWM register frequency, duty, and calculated pulse
width for diagnosis. With an active signal, frequency should be 50 Hz and pulse
width should follow the commanded value within roughly 0.61 µs. During Stop,
the endpoint reports zero duty/frequency. These are internal register readings,
not a measurement at the cable or confirmation of servo movement. If they follow
adjustments but the servo does not, check the physical signal, common ground and
5 V supply at the servo end of the cable.

`GET /api/servo?sample=1` additionally samples the digital level at GPIO13,
reporting `pinHighUs`, `pinLowUs`, and `pinFrequencyHz`. It enables the input
receiver without changing the output routing and waits at most 50 ms for each
pulse phase. These software-timed measurements may jitter under interrupt load;
they establish whether pulses reach the processor pad, not their voltage amplitude
or whether they survive the carrier/cable. Sampling does not command a servo move.

### Optional meat probes and manual lid control

An unplugged pit or meat probe displays `---` and leaves a gap in history.
The controller retains meat targets for reconnection. Any shorted probe
raises a warning. An open or shorted pit probe stops the fan and closes
the damper during normal control.

Hold the dial or lid prompt on the touchscreen or use **Open lid / Close lid** in the web
dashboard. Settings controls automatic detection and the timeout.

- **Open lid** immediately requests a manual fan pause, even before warm-up or
  when automatic detection is Off. It does not move the physical lid.
- A manual pause ignores temperature recovery and target changes. Turning auto
  detection On/Off does not cancel it. This lets you pause before lifting a hot lid.
- **Close lid** or the configured timeout measured from the original opening
  ends the pause. Repeated Open requests do not extend that deadline.
- A lid action cannot override the pit-probe interlock.
- Manual pause is temporary, not a saved mode. The auto-detection setting remains
  the separate persistent On/Off option.

The touchscreen and web error list report only short circuits as probe errors.
Web telemetry sends missing readings as null and shorts as -1.
