# Gander · fabrication and placement

View the component side with the terminals along the bottom. Coordinates are millimetres from the lower left. The 120 × 68 board uses top assembly only.

## Order details

Use [JLC04161H-7628 option 2](https://jlcpcb.com/impedance), 1.6 mm FR4, ENIG, black mask and white legend. Supply the ten X2 layers, job file and both Excellon files. The back legend is the SheetsData logo alone. The four USB shell slots are plated. Ask for **routed assembly rails** with clearance around the USB shell and the side button. Keep tabs away from the antenna corners. The three board fiducials are at (18,65), (116,42.5) and (10.5,32).

|Layer|Copper|Purpose|Dielectric below|
|---|---:|---|---:|
|1 · F.Cu|35 µm|Parts, local power, RF and USB|210.4 µm|
|2 · In1.Cu|15.2 µm|Ground reference|1065 µm|
|3 · In2.Cu|15.2 µm|Power distribution and signal escapes|210.4 µm|
|4 · B.Cu|35 µm|Ground, input, pack and signals|—|

Choose standard [tented vias](https://jlcpcb.com/help/article/pcb-via-covering). The back mask covers all 735 vias. Only U1 pad 57, U4 pad 11 and U8 and U9 pad 9 expose vias on top. They contain 25, 6, 6 and 6 holes respectively. The stencil windows avoid the drills. Tenting can leave a small opening. Ink plugging requires clearance from mask openings. This design requires neither plugging nor copper caps.

The [JLCPCB multilayer limits](https://jlcpcb.com/capabilities/pcb-capabilities) distinguish the via size charge from the covering option. Select the small-via option for the 0.20 drill and 0.40 land. This geometry carries a surcharge.

|Feature|Project minimum, mm|
|---|---:|
|Track and spacing|0.10 each|
|SMD pads on different nets|0.15|
|Via drill to copper and drill to drill|0.20 and 0.25|
|Plated component hole to copper and hole to hole|0.30 and 0.45|
|Plated component annulus and routed edge clearance|0.15 and 0.30|
|Silk height, stroke and clearance|1.00, 0.15 and 0.15|

Keep the 1:1 mask apertures and 0.13 mm minimum black mask dams between separate openings. J10 uses paired half lands with a common opening. Through-hole ground pads use 0.38 mm thermal spokes across a 0.24 mm gap.

## Placement preview

Use [BOM.csv](BOM.csv) with [CPL.csv](CPL.csv). Angles are counterclockwise. The CPL uses body centres. The assembler sets the feeder orientation. Use the [JLCPCB placement preview](https://jlcpcb.com/help/article/pcb-assembly-faqs-part-2) to check the physical orientations below.

|Parts|Expected top view|
|---|---|
|D1, D2|The cathode faces up.|
|D4, D5, DZ1–DZ8, TV2, TV3|The cathode faces left.|
|D6, LED1–LED3|The cathode faces down.|
|TV4, C66|TV4 has its cathode on the right. C66 has positive on the left.|
|U1–U5, K1, K2, Q1–Q3, BZ1|Pin 1 is at upper left.|
|U6, U8, U9, TV5|Pin 1 is at upper right.|
|U7, U10|Pin 1 is at lower left.|
|AE1, AE2|Feed 1 faces down on AE1 and left on AE2.|
|J11, J12|The centre contact feeds down on J11 and up on J12.|
|SW1, SW2, SW3|BOOT operates from above. The lid plunger is at X 71.13. PAIR faces left.|

Use the supplied rotations. Compare U2 against the body centre (94,56). Its pad rows are offset from the body centre.

J1–J9 face down with mouths on the board edge. J10 centres at (24,3.19). Align its pegs with the holes at y5.79 and allow a 0.49 overhang. HRO TYPE-C-31-M-12 p1 defines this datum. J13 faces left at (46.85,63.02) and J14 right at (72.95,64). Align the through-hole parts by their holes. [CASE-INTERFACE](CASE-INTERFACE.md) gives the mating clearances.

## Routing

The RF feeds use grounded coplanar copper on layer 1 over layer 2. Order 50 Ω ±10% with a coupon. The USB pair targets 90 Ω differential. The uniform sections use these dimensions.

|Line|Width|Pair gap|Side ground gap|Calculated impedance|
|---|---:|---:|---:|---:|
|RF|0.32|—|0.20|49.87 Ω|
|USB|0.30|0.20|0.20|90.00 Ω|

The impedance estimate uses a 5 µm mesh, 35 µm rectangular copper, 210 µm dielectric and relative permittivity 4.4. It omits mask, etch slope, bends and launches. Use the fabricator's stack solution for production. [ANTENNAS](ANTENNAS.md) defines the corner openings. The 0.32 mm Wi-Fi feed narrows to 0.20 mm at U1 pad 1. The SPI bus skirts L2 and approaches U2 at the digital edge. The reference plane remains continuous under the RF lines and USB pair.

BATP and TS run to the right of the charger at X 61.05 and 68. The four input vias beside C20 feed U5. Each charger switch node has four vias at U5 and six at L2. The buck uses three at each switch end. L1, C16 and C17 share a top pour and have three vias per output land. D1 spreads heat into both outer layers through ten vias.

The boost feed is 1.00 mm wide before the package. Eight vias flank the top path. The available copper between drill rows measures 0.86 mm on the approach to pin 9. The final connection to pin 4 narrows to 0.42 mm between neighbouring lands. TI specifies a 0.25 mm wide land for pin 9 and 0.40 mm for pin 4. A continuous 0.70 mm strip through the package would violate clearance. See [TPS61288 pp4, 21 and 28](https://www.ti.com/lit/ds/symlink/tps61288.pdf#page=28). Both SW pins connect on top. C67 spans the output and power ground. LR_IRQ clears L3, U7 and the output capacitors. Three vias beside U8 pin 7 carry the siren output to the rear pour.

## Copper and temperature

The table gives the narrowest continuous strip on each layer along each path. The via counts cover nearby groups at layer changes.

|Path|A|Narrowest strip in each layer, mm|Via groups|1 mm neck rise, °C|Via rise, °C|
|---|---:|---|---|---:|---:|
|F2 to U10|1.85|2.51 / 1.96 / 0.42|4 / 5|0.109|1.54|
|U10 to U5|1.85|0.38 / 2.05 / 0.62 / 0.69|4 / 4 / 4|0.134|1.54|
|U5 to L2, either end|3.90|0.29 / 1.04 / 2.16|4 / 6|1.020|8.37|
|U3 to L1|1.26|0.63 / 0.95 / 1.14|3 / 3|0.023|1.23|
|L3 to U7 pins 9 and 4|3.78|0.86 and 0.42|Direct|0.109 and 0.457|—|
|F3 to U5 pin 22|3.78|1.87 / 1.42 / 0.75|12 / 5|0.143|4.70|

Each row represents a separate load case. The charger current includes triangular ripple. The via estimate assumes equal sharing and 18 µm wall copper. It uses the [IPC-2221 relation](https://docs.kicad.org/master/en/pcb_calculator/pcb_calculator.pdf#page=7) with the barrel treated as an outer conductor.

The neck estimate assumes that both ends of a 1 mm strip stay at the same temperature. The rise at its centre is I²ρL²/(8κA²). Here ρ is 2.1 × 10⁻⁵ Ω mm and κ is 0.38 W/(mm K). Surrounding copper also heats up. Check the 15 °C rise target in the closed case. [POWER](POWER.md) gives the device and enclosure estimates.
