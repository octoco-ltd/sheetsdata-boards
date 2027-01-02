# Gander · fabrication and placement

View the component side with the terminals along the bottom. Coordinates are millimetres from the lower left. The 120 × 68 board uses top assembly only.

## Order details

|In the order form|Choose|
|---|---|
|Layers, size, thickness|4, 120 × 68 mm, 1.6 mm|
|Material, colour, legend|FR4, black, white|
|Surface|ENIG|
|Copper|1 oz outside, 0.5 oz inside|
|Impedance control|Yes, stack JLC04161H-7628|
|Via covering|Tented|
|Smallest hole and land|0.20 and 0.40 mm|
|Assembly|Top side, with the rails described below|
|How many|Board houses start at five bare boards and two assembled ones|

This is the stack [JLC04161H-7628](https://jlcpcb.com/impedance). Gerbers, drills, CPL and PIN1 all count from the lower left corner of the board. Supply the ten X2 layers, job file and both Excellon files. The back legend is the SheetsData logo alone. The four USB shell slots are plated. Ask for **routed assembly rails** with clearance around the USB shell, the side button and J5, which stands 1.00 over the right edge. No V-cut on the left and right edge: copper and holes come closer than that allows. Keep tabs away from the antenna corners and J5. The three board fiducials are at (18,65), (116,42.5) and (10.5,32).

|Layer|Copper|Purpose|Dielectric below|
|---|---:|---|---:|
|1 · F.Cu|35 µm|Parts, local power, RF and USB|210.4 µm|
|2 · In1.Cu|15.2 µm|Ground reference|1065 µm|
|3 · In2.Cu|15.2 µm|Power distribution and signal escapes|210.4 µm|
|4 · B.Cu|35 µm|Ground, input, pack and signals|—|

Choose standard [tented vias](https://jlcpcb.com/help/article/pcb-via-covering). The back mask covers all 934 vias. Only U1 pad 57, U4 pad 11, U8 and U9 pad 9 and U13 pad 17 expose vias on top. They contain 25, 6, 6, 6 and 3 holes respectively. No other solder land has a hole in it. The stencil windows avoid the drills, except for 0.02 mm at two holes of U13. Tenting can leave a small opening. Ink plugging requires clearance from mask openings. This design requires neither plugging nor copper caps.

The [JLCPCB multilayer limits](https://jlcpcb.com/capabilities/pcb-capabilities) distinguish the via size charge from the covering option. Select the small-via option for the 0.20 drill and 0.40 land. This geometry carries a surcharge.

|Feature|Project minimum, mm|
|---|---:|
|Track and spacing|0.10 each|
|SMD pads on different nets|0.15|
|Via drill to copper and drill to drill|0.20 and 0.25|
|Plated component hole to copper and hole to hole|0.30 and 0.45|
|Plated component annulus and routed edge clearance|0.15 and 0.30|
|Silk height, stroke and clearance|1.00, 0.15 and 0.10|

Keep the 1:1 mask apertures and 0.13 mm minimum black mask dams between separate openings. J10 uses paired half lands with a common opening. Through-hole ground pads use 0.38 mm thermal spokes across a 0.24 mm gap.

## Placement preview

Use [BOM.csv](BOM.csv) with [CPL.csv](CPL.csv). Angles are counterclockwise. The CPL uses body centres. The assembler's library turns some packages against ours, and the rotations allow for that as far as it is known. So look at every part in the [JLCPCB placement preview](https://jlcpcb.com/help/article/pcb-assembly-faqs-part-2) and compare it with [PIN1.csv](PIN1.csv). That list says for each part with a right and a wrong way round where its pin 1, its cathode or its plus is: the place on the board and the side of the part. [assembly.pdf](assembly.pdf) shows the same with all names. If the preview disagrees, turn the part there.

Most diodes, and most chips at their pin 1, also have a mark on the board. The small parts with three legs have none: D7, D8, D11–D18, TV5, U14, U15 and Q1–Q3. For these only the two lists above tell. Look at C66 first: its plus is on the left.

Compare U2 against the body centre (94,56). Its pad rows are offset from the body centre.

J1–J9 face down with mouths on the board edge. J10 centres at (24,3.19). Align its pegs with the holes at y5.79 and allow a 0.49 overhang. HRO TYPE-C-31-M-12 p1 defines this datum. J13 faces left at (46.85,63.02) and J14 right at (72.95,64). Align the through-hole parts by their holes. [CASE-INTERFACE](CASE-INTERFACE.md) gives the mating clearances.

## Routing

The RF feeds use grounded coplanar copper on layer 1 over layer 2. Order 50 Ω ±10% with a coupon. The USB pair targets 90 Ω differential. The uniform sections use these dimensions.

|Line|Width|Pair gap|Side ground gap|Calculated impedance|
|---|---:|---:|---:|---:|
|RF|0.32|—|0.20|49.87 Ω|
|USB|0.30|0.20|0.20|90.00 Ω|

The impedance estimate uses a 5 µm mesh, 35 µm rectangular copper, 210 µm dielectric and relative permittivity 4.4. It omits mask, etch slope, bends and launches. Use the fabricator's stack solution for production. [ANTENNAS](ANTENNAS.md) defines the corner openings. The 0.32 mm Wi-Fi feed narrows to 0.20 mm at U1 pad 1. The SPI bus skirts L2 and approaches U2 at the digital edge. The reference plane remains continuous under the RF lines and USB pair.

BATP and TS run to the right of the charger at X 61.05 and 68. The four input vias beside C20 feed U5. Each charger switch node has four vias at U5 and six at L2. The buck uses three at each switch end. L1, C16 and C17 share a top pour and have three vias per output land. U11 spreads its heat through twelve vias into an island of copper on both outer layers. That island is RTN and may not touch GND anywhere.

The boost feed is 1.00 mm wide before the package, and the switching copper stays on the top layer. The final connection to pin 4 narrows to 0.42 mm between neighbouring lands. TI specifies a 0.25 mm wide land for pin 9 and 0.40 mm for pin 4. A continuous 0.70 mm strip through the package would violate clearance. See [TPS61288 pp4, 21 and 28](https://www.ti.com/lit/ds/symlink/tps61288.pdf#page=28). Both SW pins connect on top. C67 spans the output and power ground. LR_IRQ clears L3, U7 and the output capacitors. The siren output has a wide track on top from U8 pin 7 to J6. On the outer layers no track comes closer than 3.5 mm to the middle of a mounting hole. No via lies in an antenna corner.

## Copper and temperature

[`dc`](https://github.com/octoco-ltd/board-solvers), a solver for direct current, worked out every supply path from this board file. The questions are in [solver/](solver), with the limits they have to keep. Copper is at 80 °C there.

|Path|Current|Lost in the copper|Hottest place|
|---|---:|---:|---|
|J13 to the pack fuse|4.13 A|11 mW|62 A/mm² at J13|
|Pack fuse to the charger|4.13 A|80 mW|131 A/mm² for 0.6 mm at U5|
|Charger to the 12 V coil and U3|4.13 A|86 mW|232 A/mm² for 0.5 mm at U5 pin 25|
|12 V coil to U7|3.78 A|20 mW|114 A/mm² between the lands of U7|
|12 V to the siren and the detectors|1.30 A|16 mW|60 A/mm² at the output capacitors|
|Ground, siren on battery|4.13 A|24 mW|52 A/mm² in a via at U7|
|12 V IN to the charger|1.60 A|77 mW|59 A/mm² in a via at U5|
|USB-C to the charger, 5 V|1.85 A|68 mW|68 A/mm² in a via at U5|

With the pack at 6.2 V, the detectors get 11.93 V and the siren 11.65 V at the terminals. With every tolerance against them it is 11.46 V and 11.18 V. The charger sees 10.90 V when an adapter brings 11.4 V, and 4.57 V from a 5 V USB supply that brings 4.75 V.

A short neck beside a pad heats up by J²ρL²/(2κ) at its far end when only one end stays cool, with ρ = 2.1 × 10⁻⁵ Ω mm and κ = 0.38 W/(mm K). The narrowest, 0.5 mm of copper at U5 pin 25, gets at most 0.4 °C warmer than what surrounds it. A hole of 0.2 mm with 18 µm of copper in it gets about 11 °C warmer at 1.2 A by the [IPC-2221 relation](https://docs.kicad.org/master/en/pcb_calculator/pcb_calculator.pdf#page=7). Surrounding copper also heats up. Check the 15 °C rise target in the closed case. [POWER](POWER.md) gives the device and enclosure estimates.
