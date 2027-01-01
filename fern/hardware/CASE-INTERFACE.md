# Fern · Rev B · enclosure drawing inputs

**These were the inputs for the case, not a description of it.** The case that came out of them is 75 × 75 × 26 mm. It clips together, the board has one screw, and there is no slot for hanging it up. Its source, STEP files, build guide and fit test are in the case package. Where the two differ, the case package is right.

All dimensions in mm. Look into the open front, component side toward you, USB down. Origin is the lower left of the laminate on its front surface. X goes right, Y up, Z toward you. Heights are above Z = 0. [Front](build/top.png) · [Rear](build/bottom.png). The PCB, slot paths and assembly coordinates use the same lower-left datum.

## Board and attachment

- Rectangle (0, 0) to (39, 55), square corners, 1.60 nominal thickness. Allow ±0.20 outline and ±10% thickness. The populated height extends to Y = 61. Use a local corner relief in a printed pocket.
- H1 (3, 52), H2 (3, 16), H3 (35.8, 3.2). Through Ø2.2 unplated. Keep a radius of 2.50 around each centre free of components, legend and copper. The hole clearance is 1.41 from the bore edge, leaving masked laminate seats. Use front-installed M2 pan heads ≤4.4 OD on matching insulated bosses. H2 and H3 sit over the pack. Use blind stops and a continuous solid floor between the screw ends and pouch.
- Two 1.10-wide routed slots with semicircular ends of radius 0.55. Horizontal centerline (3.8, 8) to (8, 8), vertical (8.5, 5.95) to (8.5, 1.60). The nominal web between rounded ends is 1.01 and the lower web is 1.05. Leave the corner unsupported except around its perimeter. Seal a soft rib against the board just outside the slots, around X = 9.35 and Y = 9.25. Close the rear of the slots against interior convection. Give the chamber a downward drain and baffled left-wall slots below Y = 8. No hot electronics, adhesive, coating or foam over the membrane.

## Front features

| Feature | Center or datum X, Y | Height | Fit and clearance |
|---|---|---|---|
| U1 ESP32-C3-WROOM-02 | Body 27, 51. Footprint 27, 47.9 | 3.20 | Body X 18–36, Y 41–61. Antenna occupies Y 55–61, feed at right. Reserve at least 3 air to the lid and rim around the overhang. Keep cell, wires, metal and conductive filament at least 15 from radiator. |
| J1 USB4105 | Footprint 16.5, 3.675. Mouth 16.5, 0 | 3.31 | Opens toward −Y, axis Z 1.73. Shell width 8.94. Clear both sides of the 9.64-wide anchoring footprint. Pocket 14 × 7.5 centered on axis through bottom wall, local lip 1.2 or less. GCT p1 shows 1.85 min plug shoulder clearance. Plug width is an allowance. |
| SW1 PTS810 | 8, 37.6 | 2.50 | Top push toward −Z. Body 4.2 × 3.2. Ø2 centered plunger, 0.2 free gap, compliant travel for 0.15 ±0.10 switch stroke. With lid inside Z 6.3, post projects 3.6. |
| D1 LINK | 14.5, 37.6 | 0.60 | Ø2 light pipe or 0.8 translucent patch. Shroud separately from U5. White stripe at left marks cathode. |
| U5 VEML7700-TT | Body 6.2, 25.5. Optical 6.2, 25.95 | 2.35 | Body 6.8 × 3.0. Clear front panel Ø10 minimum centered over detector, open cone or flared bore. No opaque shelf above it. Calibrate through final window. |
| U4 SHT40-AD1F | 3.3, 3.5 | 0.69 ±0.10 | Centered Ø0.4 membrane port, body 1.5 square. Leave ≥2 free in front, with open side airflow. |
| J2 CJT A2001WR-S-2P | Footprint 33.8, 19. Mouth ≈38.2, 19 | 5.50 ±0.25 | Mates from +X. Body width 8 along Y. Lower contact 1 positive at Y 18, upper 2 return at Y 20. Keep X 38–52, Y 14–24 open for mating and strain relief. |
| J3 JST S3B-PH-SM4-TB | Footprint 33.8, 34. Mouth ≈38.2, 34 | 5.50 nominal | Mates from +X. Body width 9.9 along Y. Pins 1/2/3 at Y 32/34/36 are return, switched supply, signal. Clear X 38–52, Y 28–40. Route wires downward. |

The supplied STEP models for J2, J3, U4, U5 and D1 are included in the assembly. Use these case datums for openings. The CPL specifies a J1 library origin at (16.5, 4.973) and a U5 pad-row origin at (6.2, 24.6). Neither is an opening centre. The low parts at (12.95, 46.98) for D3, (27.9, 22.3) for R26 and X 25.6 for R17 and R19 fit the 1.5 height allowance. The SOD-323 package allows 1.20 maximum including standoff and the 0603 resistor bodies allow 0.55 maximum.

Use a [CJT A2001H-2P](https://newhavendisplay.com/content/specs/A2001.pdf) housing on the pack lead and a JST PH 3-way on the probe lead. Mating plugs and wire bends are envelope assumptions. Align contacts by function at both ends of each lead. The CJT and JST housings are separate orders. Fit plugs before closing the lid. Recovery pads on the front are Ø1, EN (8.3, 52), RX (24, 8), TX (27.4, 8) and GND (30.8, 8).

## Internal stack and stake

Target outer envelope **68 × 68 × 21.5**. X −2.5 to 65.5, Y −2 to 66, Z −13.4 to 8.1. The extra width allows a 24-wide blade channel beside the PCB. Suggested dimensions are print allowances.

- Rear wall 1.8, cell cavity 6.4, solid insulating divider 1.2, standoffs 2.4, PCB 1.6, component cavity 6.3, front wall 1.8. Use local stops to limit screw penetration to Z ≥−4.0. Keep clamp load off the pouch.
- Lay the protected 503450 flat behind the lower board in X 1–55, Y 1–36, Z −11.6 to −5.2. For a 1,000 mAh pack including protection, the assumed incoming envelope is 53 × 34.5 × 5.5 maximum, with 0.9 extra thickness free. Terminal exit to right with radiused lead channel through the bay. Reserve the top 19 between pocket and antenna base. No screws, solder tails or probe loads in this cavity.
- Dry end of a nominal 98 × 23 SEN0193 in X 40–63, Y 0–28. Allow the blade substrate behind the plugs, Z −3.8 to −2.2 for assumed 1.6 thickness. Orient tall parts into clear space toward the right, or use a short flying harness. Keep the marked immersion limit below the shell and clamp the dry edges independently of the lead. About 70 projects below. A rear hanging slot above the cell and left of U1 allows a remote blade for small pots.
- Measure the purchased probe's dry-end layout, cable bends and full pack before freezing the printed parts. These vary by supplier. Confirm access using a real data plug, allow insertion without loading the board and keep all water paths away from the pouch and headers.
