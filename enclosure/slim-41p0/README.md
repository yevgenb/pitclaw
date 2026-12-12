# Pit Claw slim 41.0 mm enclosure

The assembled case measures **104 × 86 × 41.0 mm** at the shell. The bottom meets the top at 25.0 mm. The removable 24.8 mm fascia has one shared opening below the three probe jacks. The opening is 43 mm wide at the throat and 6.8 mm deep from the outside face, with R4.5 ends. The 7 mm right-angle elbows exit toward the ground.

**Upgrading an existing 41.0 mm case?** Reprint only the [support-free fascia](probe-fascia-24p8-support-free.stl). Start with the [small joint coupon](coupons/joint-fascia-41p0-support-free.stl) to check the bridge and tapered rail in your PETG.

![Assembled slim enclosure in Fusion](assembled.png)

## What to print

Print one of each part at 100% in millimeters. For PETG, start with a 0.4 mm nozzle, 0.20 mm layers, four walls and five top and bottom layers. Use the same profile for the coupons and parts, except for the thin shims. For the fascia and both fascia coupons, turn supports off and leave the flat inside face on the bed.

| Part | Bed orientation |
| --- | --- |
| [Bottom shell, 25.0 mm](carrier-bottom-25p0-print.stl) | Outside floor down |
| [Probe fascia, 24.8 mm](probe-fascia-24p8-support-free.stl) | Flat inside face down, probe recess up, supports off |
| [Slim top bezel](carrier-top-print.stl) | Display face down |
| [Display retainer](carrier-retainer.stl) | Flat |
| [USB base](adafruit5807-base.stl) | Flat floor down |

The [editable Fusion assembly](pitclaw-slim-41p0-shared-exit.f3d) contains the matched parts.

## Printing the fascia without supports

The flat inside face forms one continuous first layer around all three jack holes. The rails gradually widen as they rise, and a 45° bevel supports the upper rim.

The Bambu Studio check used PETG, a 0.4 mm nozzle, 0.20 mm first and subsequent layers, four Arachne walls, 20% infill and a bridge speed of 25 mm/s. The fascia and both fascia coupons sliced with zero support material. At layer 44 (8.8 mm), the slicer spans each 12.6 mm lid-tab pocket with straight lines. Inspect the printed coupon for sag that could obstruct the lid tab.

![Fascia toolpaths on the bed and at the two lid-tab bridges](fascia-support-free.png)

## Coupons

1. **Rail and lid fit.** Print the [joint bottom](coupons/joint-bottom-41p0.stl), [small fascia section](coupons/joint-fascia-41p0-support-free.stl) and [top](coupons/joint-top-41p0.stl) in their supplied orientations. Slide the fascia to its stop and seat the lid tab by hand. For a closure test use the tall post, one short M3 insert and an M3 × 16 screw.
2. **Cable clearance.** The [full-width probe coupon](coupons/probe-exit-full-width-41p0.stl) reproduces the lower 17.5 mm of the fascia, including all three jack holes and the shared opening. Seat it over the jacks and check that all three plugs seat fully with their cables hanging down.
3. **Power and fasteners.** Use the [power-end section](coupons/power-end-41p0.stl) to test the RJ45, barrel and USB plugs. The [insert coupon](coupons/insert-coupon.stl) tests the heat-set pilot and the [mount coupon](coupons/mount-coupon.stl) checks accessory screw reach.

The full-width section of each guide allows 0.30 mm at the outer side and 0.40 mm above the sloped surface. The rear taper reduces the contact area on the inner land. Check that both rails sit level on the two lands with 0.30 mm of relief between them. The fascia-to-shell seam has a nominal 0.20 mm gap.

## Hardware and assembly

| Quantity | Hardware | Use |
| ---: | --- | --- |
| 16 | Short M3 heat-set inserts | Four each for carrier, closure, retainer and underside mount. Pilots are Ø4.2 × 5 mm for inserts measuring 4–5 mm across the knurls. Check insert length against the nominal 4 mm. |
| 4 | M3 × 16 screws | Case closure, without washers. Head Ø6 mm maximum, height 3 mm maximum. |
| 4 | M3 × 6 screws and 0.5 mm insulating washers | Carrier to bottom, washer OD up to 7 mm. |
| 4 | M3 × 6 button-head screws | Display retainer to top. |
| 4 | Small screws matched to the WT32 blind bosses | Display to retainer. Check depth on the actual display. |
| 2 sets | M2 screw, two washers and nut | USB module and base to carrier. |

1. Heat-set the inserts in the empty shells. Fit the USB base to the carrier as described below. Leave the fascia off while installing the carrier.
2. Start the carrier 4 mm toward the probe end and about 0.3 mm above the support posts. Slide it toward the power openings, then lower it onto the posts and fasten it. Slide the fascia straight over the three jack noses until the guides seat.
3. Fasten the retainer to the display's rear bosses. Set the module into the top. For a first fit, start with equal 0.3 mm shim stacks at the four outer M3 anchors. Print four each of the [0.1 mm](coupons/display-shim-0.1.stl) and [0.2 mm](coupons/display-shim-0.2.stl) washers with a 0.1 mm first layer and 0.1 mm layers. Reduce the stacks evenly until the inactive glass border meets the bezel and all four anchors have support. Snug the screws gently.
4. Route the harness and seat the top by hand before tightening the closure screws. With components installed, check the display back, relay, Q2 and wire bends for contact. The modeled relay-to-display gap is about 4.9–5.2 mm. Q2 can have as little as 0.44 mm under the assumed component tolerances. Confirm fit on the populated unit.
5. The underside accepts an accessory on a 72 × 74 mm four-hole M3 pattern. Allow 6.5–7.0 mm of screw protrusion from the accessory's case-contact face. For the grill installation see the [middle cross-brace mount](../grill-mount/README.md).

## USB base

The base seats the Adafruit 5807 board 3 mm above the carrier. Trim module solder tails to 2.5 mm or less below the module and lead its wires through the rear gap. Assemble the M2 screw, washer, module, base, carrier, washer and nut in that order. Use washers up to Ø5 mm, with at most 2 mm above the module and 3.3 mm below the carrier for the fasteners. Check both screw tips and test a USB cable before fitting the carrier.
