# Pit Claw printed parts

| Assembly | Files and instructions |
| --- | --- |
| Controller enclosure | [Slim 41.0 mm Fusion model, five print files and hardware](slim-41p0/README.md) |
| Probe fascia | [Support-free PETG settings and toolpaths](slim-41p0/README.md#printing-the-fascia-without-supports) · [Small test coupon](slim-41p0/coupons/joint-fascia-41p0-support-free.stl) |
| Removable controller mount | [K24 middle cross-brace saddle, clamp jaw and slide plate](grill-mount/README.md) |
| Blower and damper | [UDS housing and pipe adapter](#separate-blower-and-damper-assembly) |

## Separate blower and damper assembly

The smoker-mounted blower/damper is a separate part, retained alongside the
controller enclosure. Use [bbq-fan-assembly.scad](bbq-fan-assembly.scad),
[blower-housing.stl](stl/blower-housing.stl) and
[uds-pipe-adapter.stl](stl/uds-pipe-adapter.stl).

Open the fan source in OpenSCAD, select the desired `part`, render and export in
millimeters. Print the blower housing open-side-up and the pipe adapter upright.
Check fit with the actual fan, servo and smoker intake.

### Hardware

| Qty | Item | Notes |
|-----|------|-------|
| 2 | M3x10mm screws | Mount 5015 blower fan to housing |
| 2 | M2 or M2.5 screws | Mount MG90S servo (servo-specific) |
| 1 | Small screw + nut | Attach damper plate to servo horn |
| 2 | Small hose clamps (25-40mm range) | One for pipe adapter to pipe nipple, one for duct to adapter (if not press-fit) |
| 1 | High-temp gasket tape (or PTFE tape) | Wrap around NPT pipe before inserting into adapter for air-tight seal |

### Assembly

1. **Mount the servo**: Press-fit or screw the MG90S servo into the servo pocket on the intake side of the blower housing.

2. **Attach damper plate**: Attach the butterfly damper plate to a servo horn using a small screw. The damper plate should be centered in the intake opening when the servo is at its midpoint.

3. **Install the servo horn**: Press the horn with damper plate onto the servo shaft. Verify the damper opens fully (parallel to airflow) and closes fully (perpendicular to airflow) across the servo's range of motion.

4. **Mount the blower fan**: Place the 5015 blower into the housing cavity. Secure with 2x M3x10mm screws through the top mounting holes.

5. **Prepare the UDS pipe adapter**: Wrap high-temp gasket tape around the 3/4" NPT pipe nipple on the drum. Slide the pipe adapter over the nipple and secure with a hose clamp in the groove.

6. **Connect housing to adapter**: Insert the blower housing output duct into the adapter's duct mating end. If the fit is loose, secure with a second hose clamp. If press-fit is snug, no clamp is needed.

7. **Route wires**: Run the fan power wires (2-pin) and servo signal wires (3-pin) through the wire channels on the housing, back to the controller enclosure.

### Airflow Path

```
Outside air -> [butterfly damper] -> [5015 blower fan] -> [duct] -> [UDS pipe adapter] -> drum
               (servo controlled)    (PWM speed)          (sealed)   (clamped to pipe)
```

The PID controller modulates both the fan speed (PWM) and damper position (servo angle) to maintain the target pit temperature. Cap all other intake pipes on the UDS -- this assembly controls all airflow.
