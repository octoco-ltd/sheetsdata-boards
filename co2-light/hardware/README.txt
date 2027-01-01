Air dial, a CO2 light for the desk. Revision 0.7, 1 January 2027
https://sheetsdata.com/blog

Designed by Claude with SheetsData, reviewed by other Claude sessions. A design example,
not built yet. AI can make mistakes: use it at your own risk (LICENSE.txt).

To read it
  air-dial.pdf           the circuit, five pages
  air-dial.kicad_pro     opens in KiCad 10
  NOTES.md               the reasons, the sums and the limits; the rules that the firmware follows
  ../case/source/board.step   the board with its parts in 3D; ../case has it in its case too
  calc/, solver/         the sums as scripts; the questions to the field solvers, with their answers
  reports/               what the checks of KiCad and our own said, made fresh for this revision

To order it (JLCPCB, Standard PCBA, both sides)
  gerbers/frame/         order THIS one: the board in the frame that an assembler needs. Zip the folder's files
  BOM.csv                the parts
  CPL.csv                where they go and how they are turned
  order/                 the note for the assembler with its two pictures, and the short form for the remark
  parts-and-alternatives.csv   second choices, and what was in stock on 1 January 2027
  gerbers/board/         the bare board without a frame, for those who solder it themselves

  1. FIRST THE CO2 SENSOR. U2 (SCD41-D-R2, C3659294) is often sold out at JLCPCB, and was on 1 January 2027.
     Without it the light is no use. Get one for each board that gets its parts into your JLCPCB parts
     library first (their global sourcing, or bought elsewhere and sent in), and order the boards only
     when it is there. The SCD43-D-R2 (C50182965) fits as well: then change the line of U2 in BOM.csv
     and say so in the note. The SCD40 doesn't fit the firmware.

  2. THE BOARD
     Base material FR-4, 4 layers, 76.1 x 76.1 mm. Delivery format: Panel by Customer, 1 x 1
     Thickness 1.6 mm. Colour black, silkscreen white. Surface finish ENIG
     Outer copper 1 oz, inner copper 0.5 oz. Stack-up JLC04161H-7628. Via covering: tented
     Mark on PCB: order number at a place of our choice (the board says JLCJLCJLCJLC there, on the frame)
     Layers from top to bottom: F_Cu, GND, Power, B_Cu

  3. THE ASSEMBLY
     PCBA type Standard, both sides, on as many boards as you have sensors, at least 2. Tooling holes: added by customer. The frame, its
     holes and its marks are ours: nothing to add
     Confirm parts placement: yes. Photo confirmation: yes, if the form offers it
     Board cleaning: no. Cut out of the frame before delivery (depanel): no
     All 31 lines of BOM.csv have to be confirmed, or that part stays off
     A part is sold out? parts-and-alternatives.csv has a second choice for most. Change its line in BOM.csv
     (number, maker, LCSC number) and check pin 1 in the preview again. With the LP5907 for U4, also take
     C12 out of BOM.csv and CPL.csv

  4. THE NOTE
     The form's remark takes about 500 characters. Paste order/remark.txt. Attach order/assembly-note.md and the
     two pictures if the form lets you; if not, send them to JLCPCB's support with your order number right
     after you have ordered, and ask for an answer before they solder.

  5. IN THE PREVIEW compare pin 1 of U1 to U9 and the plus of C44 with order/underside-marks.png, and look
     that the plug and the antenna point off the board.

  The names of the fields are those we know; JLCPCB changes its form now and then.
