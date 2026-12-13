# Pit Claw prototype: builder's guide

Start here for the independently maintained
[yevgenb/Pit Claw fork](https://github.com/yevgenb/pitclaw), based on
[MrMatt57's original project](https://github.com/MrMatt57/pitclaw).
This preview is intended for experienced electronics and 3D-printing builders.
It is still undergoing physical qualification.

## Choose a starting point

| Goal | Start here |
| --- | --- |
| See what changed | [Build story](build-story.md) and [fork overview](../README.md#what-this-fork-changes) |
| Try the interfaces without hardware | [Desktop simulator](../README.md#development-and-validation) |
| Review or build the electronics | [Carrier PCB](../hardware/carrier-revb/README.md), [BOM](../hardware/carrier-revb/bom/README.md) and [wiring](wiring.md) |
| Print the current case | [Slim 41.0 mm print and assembly guide](../enclosure/slim-41p0/README.md) |
| Install firmware | [Build and flash](../README.md#2-build-and-flash) or the OTA steps below |

For the [swipe-based touchscreen](../README.md#touchscreen), build from
`main`. The November download uses the earlier interface. The installation
steps and version numbers below describe that archived release.

## Print the 41.0 mm enclosure

Use the [slim enclosure guide](../enclosure/slim-41p0/README.md) for the Fusion assembly, five printable parts and fit coupons. If you already have the 41.0 mm case, only the [probe fascia](../enclosure/slim-41p0/probe-fascia-24p8-support-free.stl) needs reprinting. Place its flat inside face on the bed, with the probe recess facing up and supports off.

The [K24 middle cross-brace mount](../enclosure/grill-mount/README.md) is an optional accessory. Release packaging from this revision collects both assemblies into `pitclaw-enclosure-slim-41p0.zip`.

## November prototype downloads

The [14 November 2026 prototype release](https://github.com/yevgenb/pitclaw/releases/tag/prototype-2026-11-14)
combines firmware **0.2.0-wifi-log.1**, web UI **6**, the **Fusion r13** enclosure
and the **Rev B-T2F0-A5807-S4** carrier BOM.
The release tag identifies the whole project snapshot; the device reports the
firmware version, not the date-based release tag.

Use the dependency versions in the tagged `firmware/platformio.ini`. The preview
pins Espressif32 **7.1.2**, LVGL **9.5.0** and its other direct firmware libraries
to the tested versions. Espressif32 8.x selects a newer Arduino core whose LEDC
API is incompatible with this firmware; upgrading the toolchain is a separate
firmware migration, not an installation step.

- `firmware.bin`: application and embedded web UI for the WT32-SC01 Plus.
- `pitclaw-enclosure-r13.zip`: Fusion/STEP sources, five complete printable parts,
  coupons, shims, assembly illustrations and recorded geometry checks.
- `pitclaw-carrier-digikey-bom.xlsx` and `pitclaw-carrier-digikey-import.csv`:
  carrier purchasing aids. They are not a complete device shopping list; read
  the [BOM exclusions](../hardware/carrier-revb/bom/README.md#not-included-in-the-subtotal)
  and refresh stock/prices before ordering.
- `BUILD-GUIDE.md`: links to the instructions at the exact source commit.
- `release-manifest.json` and `SHA256SUMS`: source revision, versions and asset
  integrity checks. Source-code archives are also available on the release page.

On macOS, check downloaded assets with `shasum -a 256 -c SHA256SUMS` from the
directory containing all release assets. On Linux, use `sha256sum -c SHA256SUMS`.

Maintainers can reproduce the asset collection from a clean checkout after
building/testing firmware with `python3 scripts/package_prototype.py /tmp/pitclaw-preview`
(use a new output directory). The manual **Prototype release** GitHub Actions
workflow builds, tests and publishes a prerelease; ordinary pushes run CI only.
The workflow publishes build instructions linked to the exact source commit.

## Assemble and bring up the hardware

1. Review the carrier's power and connector requirements before purchasing.
   Use protected/current-limited 12 V sources rated no more than 3 A. This
   carrier has no onboard or branch-selective overcurrent protection. Its
   blower/servo RJ45 carries power and is **not an Ethernet port**.
2. Follow the [wiring guide](wiring.md) and the
   [carrier assembly notes](../hardware/carrier-revb/README.md). Check supply
   voltage, polarity, module orientation and harness continuity before connecting
   the display or actuators. Remove JP1 before powering the WT32 through its
   programming USB port.
3. Print the [small fascia coupon](../enclosure/slim-41p0/coupons/joint-fascia-41p0-support-free.stl) first to check the rail and 12.6 mm bridge.
   Use the [full-width coupon](../enclosure/slim-41p0/coupons/probe-exit-full-width-41p0.stl) to test all three probe elbows together.
   Follow the [slim print guide](../enclosure/slim-41p0/README.md) for the five
   parts, M3 × 16 closure screws, insert fit and display-shim procedure.
4. Flash and complete the touchscreen setup. Check each probe and calibrate it,
   then verify the fan, servo endpoints and buzzer with the actual hardware.
5. Conduct a supervised temperature-control test and record the result before
   relying on the build for a cook. Check cable routing and enclosure temperature
   in the intended mounting position.

The blower adapter fits a UDS pipe intake. For mounting the controller on a K24, use the [middle cross-brace saddle](../enclosure/grill-mount/README.md).

## Install or update firmware

**First installation:** use the [PlatformIO USB instructions](../README.md#2-build-and-flash)
at the release tag. A bare ESP32 needs its bootloader and partition table as
well as the application; do not treat the standalone `firmware.bin` as a full
flash image. The carrier's external USB-C PD connector is for power, not programming.

**Existing compatible installation:** finish the cook, download any retained
session CSV, open `http://bbq.local/update` (or the controller's IP), authenticate
if enabled, and upload `firmware.bin`. The device restarts. Check Settings for
`0.2.0-wifi-log.1` and web UI build `6`, then set the desired pit/meat targets.
The pit defaults to 225°F on restart and meat targets clear; web logins also end.

The binary embeds the web interface. Firmware OTA preserves saved configuration,
history and Wi-Fi logs. **Do not run `uploadfs` for this update**: it replaces
the LittleFS contents. Automatic release updates are disabled in this build.

## Useful feedback

Open a [build report](https://github.com/yevgenb/pitclaw/issues/new?template=build_report.yml)
with the release/firmware version, board revision, display module, grill, probes,
blower/servo and print material/settings. Include measured results rather than
only saying it works: display fit, temperatures versus a reference, warm-up and
overshoot, lid recovery and behavior after a restart.

For connectivity trouble, download Settings → Diagnostics → Download Wi-Fi log
after reconnecting. Review all logs and screenshots before posting; omit passwords,
tokens and personal network details. Report defects in
[this fork's issue tracker](https://github.com/yevgenb/pitclaw/issues).

Software checks and CAD geometry checks do not establish probe accuracy,
thermal behavior, printed strength or weather resistance. The latest cold-start,
display-fit and carrier load/thermal checks remain open. The
[project license is unresolved](../README.md#license); this release grants no new
rights to inherited code or assets.
