# Gander Rev B • lid, tray and harness

View the component side with the field plugs nearest you. The origin is the lower left corner. X increases to the right and Y increases upwards. Z starts at the top laminate and increases towards the lid. All dimensions are in millimetres. Subtract the file Y coordinate in `Gander.kicad_pcb` from 68 to get Y. The STEP models in `Gander.3dshapes/` show nominal dimensions. Allow for part, print and board tolerances.

## Tray

The PCB has square corners and measures 120 × 68 × 1.6. The four unplated holes are Ø3.2. H1 and H2 have different heights.

|Hole|X|Y|
|---|---:|---:|
|H1|4|33.4|
|H2|116|34.2|
|H3|4|48|
|H4|116|48|

Use insulating M3 fixings and narrow posts. Keep metal inserts away from both antennas. Support the connector edge from below so the base carries insertion loads. Allow for solder tails to z−3.7. Keep ribs off pads.

The 130 × 165 × 27.5 shell spans x−5 to 125 and y−53 to 112. The side walls are 2 thick, the back is 1.5 and the face is 2.0 thick. Rear posts of 5.5 put the inner back at z−7.1 and the inner lid at z16.9.

## Installer edge

The KEFA mouths sit at y0 and accept plugs from negative Y. The holes lie at y7.90 on a 3.50 pitch with pin 1 on the left. Each header extends to y9.20 and z7.0. Its mate is 0.30 narrower and reaches z7.8. See KEFA KF2EDGR and KF2EDGKN p1. Use a continuous access bay with lid off and repeat these labels on the wire cover.

|Header|X span|Centre X|Pin 1 X|Left to right|
|---|---|---:|---:|---|
|J8|0.50–8.50|4.50|2.75|GATE C, NO|
|J9|9.00–17.00|13.00|11.25|LIGHT C, NO|
|J10|19.53–28.47|24.00|—|USB-C service and power|
|J1|30.50–45.50|38.00|32.75|Z1, −, Z2, −|
|J2|46.00–61.00|53.50|48.25|Z3, −, Z4, −|
|J3|61.50–76.50|69.00|63.75|Z5, −, Z6, −|
|J4|77.00–92.00|84.50|79.25|Z7, −, Z8, −|
|J7|92.50–100.50|96.50|94.75|SENSORS +, −|
|J6|101.00–109.00|105.00|103.25|SIREN +, −|
|J5|109.50–121.00|115.25|111.75|12 V DC ONLY +, −, third place empty|

Each mated plug projects 16.30 beyond the board edge. Allow another 34.70 to the inside wall at y−51 for bends and strain relief. Seven tie bridges stand at y−33.4 to −27.4, so 11 stay free for fingers and wires. Keep access to spring releases. The nominal gap between adjacent spring headers is 0.50. J5 stands 1.00 over the right edge of the board and leaves 2.00 to the side wall. Strip 8–9 from each wire. The four two-way plugs can interchange, and so can the four four-way ones. The three-way plug of the supply does not go into a two-way header. Keep mains off all contacts.

J10 has its footprint and placement centre at (24,3.19). HRO TYPE-C-31-M-12 p1 puts the Ø0.50 pegs at y5.79, 6.28 behind the front lip. The shell projects 0.49 past the board. It spans y−0.49 to 6.86 and rises to z3.26. Its nominal centre height is 1.63. Keep x17.9–30.1 open through the wire exit for an overmould up to 12 wide.

## Internal connections and cells

- J13 accepts P13 from the left (JST B2PS-VH, VH p1). Pin 1 is PACK+ at (54,65). Pin 2 is GND at (54,61.04). Reserve x24–55, y58–68, z0–11 for the connector, 20.5 mated reach, 10.5 height and turn up near x30. Keep cable above parts and away from F3. Use the VH contacts with compatible 22–18 AWG leads (JST VH p2). Verify polarity before fitting.
- J14 accepts P14 from the right (JST S2B-PH-K, PH p1). Pin 1 is TS at (70.5,63). Pin 2 is GND at (70.5,65). Allow 9.6 for the mated reach and 5 for height. Turn immediately upward around x81 before the radio at x87. Keep the twisted bead leads separate from power. The four STEP files in `Gander.3dshapes/plugs/` share the associated header origin. Apply its rotation, J13 −90°, J14 +90°, KEFA 0°. These are clearance solids with simplified noses.
- The protected 2S pack sits across the top at x24–96 and y69–108. Limit its size to 72 × 39 × 20 including protection and wrap. Retain without compression or screws behind cells. The case has 24 of depth there. A strap of up to 1.5 runs under and over the pack, and 1 stays spare. Put the insulated Vishay NTCLE100E3103JB0 bead on the rounded side of the cell next to the board with two strips of polyimide tape, near the middle of its length. There the cell lies right under the sleeve. The flat middle of the pack has only air under it. Provide a side pocket and chafe relief. Keep both harnesses in the centre. POWER defines the charge and discharge limits.
- The vertical sockets J11 (14.06,60.75) and J12 (105,58.40) rise to z1.25 (I-PEX 20279 p14). Access them from above with the lid off. The standard enclosure has no fixed coax. ANTENNAS describes the socket selection.
- AE1 at (1.70,65.40) needs an air window at x0–6.5 and y61.5–68. AE2 at (115,66) needs x110–120 and y57–68. Keep clear through the full depth front and back. See Johanson 2450AT18 pp2–3 and 0868AT43 pp2, 4. Exclude ribs, foil, metallic labels, wiring and fasteners. Keep added metal, pack and leads ≥15 from radiators. Use unfilled insulating plastic. Include wall fixings in the metal clearance.

## Lid and service features

The lid hooks in at the top and snaps onto a latch of the base at X 64 in the lower wall. A 5.5 mm screwdriver releases it through a slot in the lower edge. One M3 × 10 screw at X 110 can lock it. The lid switch lets go before the edge is open by 10.

|Part|Position and interface|
|---|---|
|LED1 PWR, LED2 CHG, LED3 ARM|The three green LEDs sit at X 70.30, 75.40 and 80.50 on Y 53.50. Their tops reach Z 0.55. Use separate baffled light pipes with air gaps. See LTST-C191KGKT pp1–2.|
|SW1 BOOT|Allow top access at (9.50,42) with the lid off. The switch reaches Z 1.60. RUN and GND sit at (9,52.54) and (9,50). See B3U-1000P p2.|
|SW3 PAIR|The body sits at (1.85,41) and reaches Z 1.20. The actuator faces left and reaches X −0.10. Recess a straight insulated pin guide at Y 41 and Z 0.60. Allow for travel. See B3U-3000P p2.|
|SW2 LID|COM, NO and NC sit at X 68, 73.08 and 78.16 on Y 29.50. The plunger sits at X 71.13. The mounting axis is at Z 1.50. The plunger moves from Z 7.50 to Z 7.00 ±0.30. Allow up to 0.74 N and 0.50 pretravel. Provide at least 0.25 overtravel. The printed spring reaches down to Z 4.4 when free and is bent by about 2.6. Adjust it on samples so the switch releases fully and never acts as a hard stop. See D2F-01F pp3–4.|
|U15 WALL|The Hall sensor sits at (38,53) and reaches Z 1.1. A magnet of 10 × 3, magnetised through its thickness, is glued onto the wall at the same place. It reaches into a slot of the case's back and ends 4 behind the board, 6.5 from the sensor's element. Either pole may face the board. Keep other magnets, steel screws and speakers 30 mm away from it. The buzzer of the board is closer, 23 mm. Its small magnet gives about 0.3 mT there by estimate, and the sensor needs at least 4 mT.|
|BZ1|The buzzer sits at (38.55,30.15). Its diameter is 8.7 and its height is 3.0. Vent above the centre without touching it. See MLT-8530 pp2–4.|

The mated J13 is the tallest part. Allow 6.9 for C66 at (99.5,39), 5.2 ±0.2 for each relay and 3.8 ±0.2 for L3. Keep air moving past U11 (112.7,25.6), U8/U9 (105/96.5,22.55), U10 (29.05,24.7), U3 (38.65,42.1), U5 (55,44), L2 (55,54.8), U7 (79.5,40) and L3 (69,39.4). Vent low and high outside the antenna windows. At the assumed enclosure resistance of 5.1 K/W, 4.5 W of internal loss raises the air about 23 °C above room temperature.
