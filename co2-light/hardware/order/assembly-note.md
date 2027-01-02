# Note for the assembler

*This goes with the order. `remark.txt` is the short form for the field for remarks.*

**Board:** Air dial, revision 0.7. **Service:** JLCPCB Standard PCBA, both sides. Black solder mask, white print, gold finish (ENIG). The white area round the lights is print and belongs there.

1. **Solder the TOP side first** (lights and button). **Send us a photo of the top side and wait for our yes.** Then **solder the BOTTOM side last** (CO2 sensor U2, radio module U1, USB plug, power).
   - The lights D1 to D21 have **no mark on top**. The small notch is **underneath**, on the side of DOUT and VDD. The dot on our board is at the *other* side, at GND (pin 1). Seen from above, the dark chip inside the light lies on the GND/DIN side, next to our dot (`light-direction.png`). Turned by 180 degrees, plus and minus swap on all 21.
2. The sensor U2 and the module U1 may go through the oven **once only**. Do not send the bottom side through a second time, not for repairs either.
3. Oven for the bottom side, measured **on the metal cap of the sensor U2**:
   - peak **235 to 240 °C, never above 245 °C**, less than 30 seconds at the peak
   - **55 to 60 seconds above 217 °C**
   - no vapour-phase oven
4. **Do not wash the boards** and do not put them in an ultrasonic bath. No extra flux on U2 or U1.
5. The white membrane on top of U2 must stay on. Do not touch it, wet it, tape it or blow on it. Pick U2 up at the centre with a nozzle with a plastic tip, less than 4.4 mm outside diameter, less than 5 N.
6. The lights D1 to D21 are moisture level 4: solder the second side within 72 hours of opening their bag, otherwise bake first. U1 and C44 are level 3 (168 hours).
7. Please X-ray U1 and U2: their pads are underneath.
8. **USB plug J1:** the four shell tabs are soldered with paste, in the same pass as the rest of the bottom side. They are 1.20 mm long and end 0.4 mm inside the board, so please print enough paste to fill the slots. No wave, no soldering iron: two lights sit 0.7 mm from those holes on the other side. **Please inspect these four joints after soldering:** they hold the plug.
9. **The white marks on the board decide.** Pin 1 is marked in white for every chip (U1 to U9: a dot, at U1 a triangle) and for C44 (bar: plus). D23 and D24 have no mark: they work both ways round. `underside-marks.png` shows them all. **If our angles disagree with the white marks on the board, the marks are right: please ask us before soldering.**
   - How our file counts: on the top as KiCad does; on the bottom counterclockwise *as you look at the bottom* (180° minus KiCad's angle, plus the turn of the part in your library).
   - Right in the preview: the antenna of U1 and the opening of the plug J1 point off the board, and pin 1 of every chip lies at its white dot.
   - Wrong: the antenna or the plug points into the board. Then the angles of the whole bottom side are being read the other way. Please stop and ask us.
   - **Also check U2 and C44, even if antenna and plug look right.**
10. **Place of the plug J1.** Our file puts it 1.31 mm from the middle of KiCad's footprint, worked out for the library part of its sister USB4105-GF-A (C3020560). Please check in the preview that every contact lies on its pad; if not, the pads are right.
11. No glue and no coating anywhere on the board.
12. Leave the boards in their frame. We cut them out, all four tabs with cutters: lights sit close to two of them.
13. **U2 comes from our parts library at JLCPCB.** If it isn't there, please ask us and wait. Don't solder the boards without it, and don't put another part in its place, also not the SCD40. If BOM.csv names the SCD43-D-R2, that one is right.

Sources: Sensirion SCD4x datasheet v1.7 p.26 and Handling Instructions v2.0 p.4–5; Espressif ESP32-C6-MINI-1 datasheet v1.5 p.46–47; SK6805-EC20 datasheet p.3.
