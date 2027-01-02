"""Case for Fern, the plant monitor, board revision C. Millimetres.

Frame: the board's lower left corner is (0, 0), its front face is z = 0, y is up and
z points at you. The soil probe is the stake. The front hooks in at the bottom and clips
in at the top; one M2 x 6 screw holds the board.

How it keeps drips out: the green back is one piece with the roof and the sides, and its
roof reaches 3.4 over the white front, so no joint faces up. Behind the front's edge a
channel runs across the top and down both sides, and lets out at the bottom what got past.
The two clips and the slot for a coin lie in that channel, outside the wall that keeps the
inside dry. The window and the soft button are glued in, and the light shines through a
thin spot in the front. The USB-C port is in the left side, high above the soil, under a small
brow; a hole above the brow lets the channel's water out, and the brow leads it past the plug. All other openings are in the bottom.

Print in PETG, 0.2 mm layers. The STL files lie as they are printed, none needs supports:
  back     on its back
  front    on its face
  plate    flat: it separates the battery from the board
  leaf     with the front, in green; or leave it out and fill the leaf with paint
  window   clear plastic
  button   soft TPU (Shore 95A or softer); hard plastic cannot bend that far

case.py writes the files; case.py --fit also runs the checks in fit.py.
"""
import cadquery as cq, math, os
from OCP.BRepOffsetAPI import BRepOffsetAPI_MakeOffset
from OCP.GeomAbs import GeomAbs_Arc
WP=cq.Workplane
FONT=os.path.join(os.path.dirname(os.path.abspath(__file__)),'font','LiberationSans-Bold.ttf')   # free (SIL Open Font License), Arial's measures
BX,BY,BT=39.0,55.0,1.6
ZB,ZF=-14.2,8.1                          # back and front faces
SPLIT=1.73                               # where back and front meet; the USB port's middle
BACK=1.8; FRONT=1.8
ZC=ZB+BACK                               # battery's floor
ZP0,ZP1=-5.2,-4.0                        # plate
ROOF=ZF-FRONT                            # inside of the front
X0,X1,Y0,Y1=-3.75,69.45,-3.9,70.1; R=7.5     # outside at the very back; it widens by 2 degrees
TAPER=2.0                                # to the front, so the roof falls to the back
VISOR,RIM=3.4,0.5                        # how far the roof and the sides stand out in front of the face
PLAY=0.25                                # between printed parts, each side
IX0,IX1,IY0,IY1=-1.8,67.5,-1.5,65.45     # inside of the back
FI=1.0                                   # from X0 to the inside of the roof and sides, in front of SPLIT
SO,SI=2.2,3.4                            # from X0 to the outside and the inside of the front's skirt
YI,YSO,YSI=68.85,65.2,64.0               # the same three lines at the top: roof, skirt outside, skirt inside
SKIRT=0.3                                # the skirt's end, 1.4 behind the back's edge
YR=-3.3                                  # the bottom's middle lies higher than its edge: water drips off the edge
CH0,CH1=1.95,63.75                       # between these the front reaches down to the bottom edge
PX0,PX1=40.5,63.5                        # soil probe, 23 wide
TOP=21.5                                 # its top edge
PZ0,PZ1=-3.2,-1.6                        # its back and front
SC=(3.0,52.0)                            # the board's screw
PINS=[(3.0,16.0),(35.8,3.2)]             # the board's other two holes
def box(x0,x1,y0,y1,z0,z1): return WP('XY').box(x1-x0,y1-y0,z1-z0,centered=False).translate((x0,y0,z0))
def rbox(x0,x1,y0,y1,z0,z1,r): return box(x0,x1,y0,y1,z0,z1).edges('|Z').fillet(r)
def cyl(x,y,d,z0,z1): return WP('XY',origin=(x,y,z0)).circle(d/2).extrude(z1-z0)
def cone(x,y,r0,r1,z0,z1): return WP('XY',origin=(x,y,z0)).circle(r0).workplane(offset=z1-z0).circle(r1).loft()
def inset(d,z0,z1,y1=None): return rbox(X0+d,X1-d,Y0+d,Y1-d if y1 is None else y1,z0,z1,R-d)
def inside(z0,z1,g=0.0): return rbox(IX0+g,IX1-g,IY0+g,IY1-g,z0,z1,5.5-g)
def prism(pts,x0,x1): return WP('YZ',origin=(x0,0,0)).polyline(pts).close().extrude(x1-x0)
def body(z1): return WP('XY',origin=(0,0,ZB)).placeSketch(cq.Sketch().rect(X1-X0,Y1-Y0).vertices().fillet(R).moved(cq.Location(cq.Vector((X0+X1)/2,(Y0+Y1)/2,0)))).extrude(z1-ZB,taper=-TAPER)

# ── back ─────────────────────────────────────────────
back=body(ZF+VISOR)
back=back.faces('<Z').edges().chamfer(1.3)                                  # prints clean on the bed ...
back=back.edges(cq.selectors.BoxSelector((-9,-9,ZB+1.2),(99,99,ZB+1.5))).fillet(1.8)   # ... and is round to the hand
YS0,YS1=47.5,61.5                        # from the roof's end the edge sweeps back to the sides
side=[(YS1-(YS1-YS0)*i/12,ZF+RIM+(VISOR-RIM)*(0.5+0.5*math.cos(math.pi*i/12))) for i in range(1,12)]
back=back.cut(WP('YZ',origin=(-20,0,0)).moveTo(99,ZF+VISOR).lineTo(YS1,ZF+VISOR).spline([*side,(YS0,ZF+RIM)],tangents=[(-1,0),(-1,0)],includeCurrent=True).lineTo(-20,ZF+RIM).lineTo(-20,50).lineTo(99,50).close().extrude(120))
def rim(q): b=q.BoundingBox(); return b.zmin>ZF+0.2 and not (b.ylen<0.01 and YS0-1<b.ymin<YS1+1)
back=WP(obj=back.val().fillet(1.2,[q for q in back.edges().vals() if rim(q)]))   # round outside, sharp inside: a drop hangs there and falls
back=back.cut(inside(ZC,SPLIT+0.01)).cut(inset(FI,SPLIT,50,YI))
back=back.cut(box(CH0,CH1,-20,Y0+FI+2,SPLIT,50))                            # the front reaches down here
back=back.cut(box(CH0,CH1,-20,YR,ZB+2.8,SPLIT+1))                           # the higher middle of the bottom
def mark(x,y,z,d=0.4):
    """The SheetsData mark, 10 mm, pressed d deep into a face that looks down, in the part's own colour: the stroke
    sinks and its S stays. Its outline is the brand's own, sheetsdata-mark-mono.dxf beside this file."""
    f=cq.importers.importDXF(os.path.join(os.path.dirname(os.path.abspath(__file__)),'sheetsdata-mark-mono.dxf')).faces().val().mirror('YZ')
    return cq.Workplane(obj=cq.Solid.extrudeLinear(f,cq.Vector(0,0,d+0.01)).translate(cq.Vector(x,y,z-0.01)))
def into(s,z0,z1): return s.intersect(inside(z0,z1,-0.4))
# the battery's pocket: a 503450 pack up to 53.2 x 34.6 x 5.5, with room to swell and for thin tape. It is closed
# at the bottom and the top; its top falls to the right, where the wet side has a drain of its own
CX0,CX1,CY0,CY1=0.7,55.3,0.6,36.2
ribs=box(IX0-0.4,CX1+1.4,IY0-0.4,CY1+1,ZC-0.1,ZP0).union(WP('XY',origin=(0,0,ZC-0.1)).polyline([(IX0-0.4,CY1),(CX1+1.4,CY1),(CX1+1.4,CY1+1.2),(IX0-0.4,CY1+2.2)]).close().extrude(ZP0-ZC+0.1))
ribs=ribs.cut(box(CX0,CX1,CY0,CY1,ZC-1,ZP0+1))
LEAD=(24.0,34.0)                                                            # its wires leave here, between round edges
ribs=ribs.cut(WP('XZ',origin=(0,LEAD[1],0)).polyline([(CX1-1,ZC+1.0),(CX1+3,ZC+1.0),(CX1+3,ZP0+1),(CX1-1,ZP0+1)]).close().extrude(LEAD[1]-LEAD[0]))
for y,s in ((LEAD[0],-1),(LEAD[1],1)): ribs=ribs.edges(cq.selectors.BoxSelector((CX1-0.1,y-0.1,ZC+1.1),(CX1+1.5,y+0.1,ZP0-0.1))).edges('|Z').fillet(0.65)
back=back.union(into(ribs,ZC-0.1,ZP0))
# a post for the board's screw, closed at the back
x,y=SC; back=back.union(into(cyl(x,y,7.4,ZC-0.1,-BT).union(box(x-0.8,x+0.8,y,Y1,ZC-0.1,ZP0)),ZC-0.1,-BT))
back=back.cut(box(-0.35,BX+0.35,-0.35,BY+0.35,-1.95,SPLIT+1).cut(cyl(x,y,7.4,-3,-BT)))         # room for the board's square corners
back=back.cut(cyl(x,y,1.65,-7.5,0)).cut(cone(x,y,0.8,1.2,-BT-0.4,-BT+0.01))
# where the plate stops: under its upper corners, and so that it cannot slide up
STOPS=(4.0,61.0)
for x in STOPS: back=back.union(into(box(x-4,x+4,38.6,40.2,ZC-0.1,ZP1).union(box(x-0.8,x+0.8,40.0,47.0,ZC-0.1,ZP1)),ZC-0.1,ZP1))
back=back.union(box(IX1-3.0,IX1+0.3,8.0,20.0,ZC-0.1,ZP0))                   # and under its right edge
# openings in the bottom: probe, USB-C, air, water
back=back.cut(box(PX0-PLAY,PX1+PLAY,-20,IY0+0.6,PZ0-PLAY,50)).cut(box(PX0+2.5,PX1-2.5,-20,IY0,PZ0-0.85,0))   # it touches the case at its two edges only
# USB-C, in the left side: a tunnel of its own through the wall and the channel, in one piece with the back. What runs
# down the channel meets the tunnel's sloping top and leaves through a hole. Outside it lands in a gutter, the brow, that
# falls towards the back of the case and lets go behind the plug
UY=32.1; UH=6.9; BLK=8.3; UTOP=42.2      # the port's middle; half the plug's opening; half the tunnel; where its top meets the wall
USB=box(-20,-1.25,UY-UH,UY+UH,SPLIT-3.5,SPLIT+3.5).edges('|X').fillet(1.6)
USB=USB.union(WP('XY',origin=(0,0,SPLIT-1.9)).polyline([(-1.25,UY-UH+0.01),(-20,UY-UH+0.01),(-20,UY-UH-3.75)]).close().extrude(3.8))      # its floor falls outwards
UIN=box(-20,1.0,UY-4.85,UY+4.85,SPLIT-1.95,SPLIT+1.95).edges('|X').fillet(1.6)
def ublock(g,z0,z1): return WP('XY',origin=(0,0,z0)).polyline([(X0+0.5,UY-BLK-g),(-0.25+g,UY-BLK-g),(-0.25+g,UTOP+1.8+g),(X0+0.5,UTOP+g)]).close().extrude(z1-z0)
back=back.union(ublock(0,ZP0-0.1,ROOF-PLAY)).union(into(box(IX0-0.4,-0.25,CY1,UTOP+1.5,ZC-0.1,ZP0),ZC-0.1,ZP0))
GZ0,GZ1=-6.0,7.4; gut=lambda z:UTOP+0.176*(z-5.1)                          # the gutter's floor: 10 degrees
def slab(lo,hi,z0,z1,x0,x1): return prism([(gut(z0)+lo,z0),(gut(z0)+hi,z0),(gut(z1)+hi,z1),(gut(z1)+lo,z1)],x0,x1)
brow=slab(-1.2,0.0,GZ0,GZ1,-6.4,-3.8).union(slab(-1.2,0.9,GZ0+2.7,GZ1,-6.4,-5.6)).union(slab(-0.1,0.9,GZ1-0.8,GZ1,-6.4,-3.8))
brow=brow.cut(WP('XZ',origin=(0,99,0)).polyline([(-3.9,GZ0-0.1),(-7.0,GZ0-0.1),(-7.0,GZ0+3.0)]).close().extrude(99))       # it grows out of the wall at 45 degrees
brow=WP(obj=brow.val().fillet(0.6,[q for q in brow.edges().vals() if q.Length()>5 and abs(q.Center().x+6.4)<0.01 and q.Center().y>gut(q.Center().z)-0.4]))     # round to the hand above, sharp below: there drops fall off
back=back.union(brow).cut(USB).cut(UIN)
WEEP=box(-5.2,X0+FI+0.3,UTOP,UTOP+2.2,SPLIT+0.3,SPLIT+3.3).edges('|X').fillet(0.9)
back=back.cut(WEEP)
# keeps the probe's cable, folded up at the right, away from the antenna
back=back.union(into(box(49.4,50.6,41.0,62.0,ZC-0.1,4.0),ZC-0.1,SPLIT)).union(box(49.4,50.6,41.0,62.0,SPLIT-0.1,4.0))
VENT=box(4.9,8.1,-20,IY0+0.6,0.35,6.1).edges('|Y').fillet(0.9)
DRAIN=box(57.2,63.2,-20,IY0+0.6,ZC+1.4,ZC+5.6).edges('|Y').fillet(1.2)      # of the bay beside the battery
back=back.cut(VENT).cut(DRAIN)
HOOK=(26.0,37.0)                         # the front's hook, at the lower edge, above the board
back=back.union(box(HOOK[0]-1.0,HOOK[1]+1.0,YR+0.2,IY0,-1.0,SPLIT)).cut(box(HOOK[0]-0.3,HOOK[1]+0.3,-2.6,IY0+0.5,-0.9,0.75))
# the roof: a groove under its nose, so that drops fall off there; and where to push
back=back.cut(box(4,X1-7.75,YI-1,YI+0.5,ZF+1.5,ZF+2.5))
back=back.cut(WP('XZ',origin=(0,90,0)).polyline([(48.4,-7.6),(55.6,-7.6),(52.0,-1.6)]).close().extrude(90-Y1+0.15))

back=back.cut(mark((X0+X1)/2,(Y0+Y1)/2,ZB))                                # the maker's mark, in the middle of the back

# ── plate ────────────────────────────────────────────
plate=box(IX0+PLAY,IX1-PLAY,IY0+PLAY,38.4,ZP0,ZP1).intersect(inside(ZP0,ZP1,PLAY))
hole=rbox(55.6,61.6,24.4,34.6,ZP0-1,ZP1+1,1.5)                              # the battery's wires come up here
eye=rbox(41.2,46.4,25.2,34.2,ZP0-1,ZP1+1,1.5)                                # here the thermistor lies on the battery, and its two wires come up
plate=plate.cut(hole).cut(eye); plate=plate.edges(cq.selectors.BoxSelector((55.4,24.2,ZP0-1),(61.8,34.8,ZP1+1))).edges('not |Z').fillet(0.5)
for x,y in PINS: plate=plate.union(cyl(x,y,5.0,ZP1-0.1,-BT)).union(cyl(x,y,1.8,-BT-0.1,-0.7)).union(cone(x,y,0.9,0.6,-0.7,-0.3))
for x,y in ((36.4,21.6),(20.0,34.0)): plate=plate.union(cyl(x,y,3.6,ZP1-0.1,-BT))
# Holds the probe by its two notches. Measured on DFRobot's photo with a ruler: they open
# 16.2 to 24.0 from the probe's top edge and are 1.75 deep. The ribs take a notch 0.5
# further down or 1.5 nearer, and a probe 22.3 to 23.2 wide. Print the plate first and try yours.
NC=TOP-20.1
def rib(e,s): return WP('XY',origin=(0,0,ZP1-0.1)).polyline([(e-s*1.0,NC-2.4),(e,NC-2.4),(e+s*0.75,NC-2.4),(e+s*1.35,NC-1.8),(e+s*1.35,NC+1.95),(e,NC+3.3),(e-s*1.0,NC+3.3)]).close().extrude(PZ1+0.1-ZP1+0.1)
keep=rib(PX0,1).union(rib(PX1,-1))
for a,b in ((PX0+0.5,PX0+5),(PX1-5,PX1-0.5)): keep=keep.union(box(a,b,TOP+0.25,TOP+2.65,ZP1-0.1,PZ1+0.2))
for a,b in ((PX0+0.2,PX0+2.2),(PX1-2.2,PX1-0.2)): keep=keep.union(box(a,b,IY0+PLAY,TOP+0.3,ZP1-0.1,PZ0-0.05))   # it lies on two rails, 0.8 off the plate: no thin gap that draws water up
plate=plate.union(keep)
# the air sensor's corner, closed off behind the board as well
AX,AY=9.35,9.25
def corner(z0,z1,t=1.0): return box(AX-t/2,AX+t/2,IY0-0.4,AY+t/2,z0,z1).union(box(IX0-0.4,AX+t/2,AY-t/2,AY+t/2,z0,z1))
plate=plate.union(corner(ZP1-0.1,-BT-0.1).intersect(inside(ZP1-0.1,0,PLAY)))
plate=plate.cut(box(-9,0.05,UY-BLK-0.3,UTOP+2.1,-9,9)).intersect(inside(-9,9,PLAY))

# ── front ────────────────────────────────────────────
face=inset(FI+PLAY,ROOF,ZF,YI-0.35).union(box(CH0+PLAY,CH1-PLAY,-20,3,ROOF,ZF))
chin=box(CH0+PLAY,CH1-PLAY,-20,IY0,SPLIT,ZF).cut(box(-9,99,-20,YR,-9,ZF-1.5))
for a,b in ((CH0,CH0+1.45),(CH1-1.45,CH1)): chin=chin.cut(box(a,b,-20,IY0+0.1,-9,ZF-1.5))      # the side channels let their water out here
front=face.union(chin).intersect(body(ZF))
front=front.faces('>Z').edges().chamfer(0.7)
skirt=inset(SO,SPLIT,ROOF+0.1,YSO).union(inset(SO,SKIRT,SPLIT+0.1,YSO).intersect(inside(SKIRT,SPLIT+0.1,PLAY)).intersect(inside(SKIRT,SKIRT+0.9,PLAY+0.3).union(inside(SKIRT+0.9,SPLIT+0.1)))).cut(inset(SI,SKIRT-1,ROOF+1,YSI))
skirt=skirt.union(inset(SO-0.5,SPLIT+0.15,SPLIT+0.87,YSO+0.5).faces('>Z').edges().chamfer(0.49).cut(inset(SI,-9,ROOF+1,YSI)))   # a bead: what lies in the channel runs sideways, not back
skirt=skirt.cut(box(CH0+1.5,CH1-1.5,-9,3,-9,ROOF+1))
for a,b in ((CH0+1.45,CH0+2.6),(CH1-2.6,CH1-1.45)): skirt=skirt.union(box(a,b,YR,Y0+SI,SPLIT,ROOF+0.1))
front=front.union(skirt)
# two clips: arms that lie along the top edge, under the visor, and bend down in the plane of the layers.
# Shut they are free. In the worst case the nose has to give way by 1.1: 1.1 % strain
AT,AH,AL=1.9,5.1,17.0                    # each arm: thickness, height, length from its root to the middle of its nose
TY=YI-0.35                               # the arms' upper edge is the front's upper edge
NOSE,SLIT=1.05,1.4                       # the nose stands out this far; the room below the arm
ROOTS=((28.5,-1),(37.2,1))               # where each arm starts, and which way it runs
def nose(x,g=0.0):                       # 30 degrees on the way in, 45 degrees on the way out
    z=ZF-AH; return prism([(TY-0.5,z-g),(TY,z-g),(TY+NOSE+g,z+1.8-g),(TY+NOSE+g,z+2.3+g),(TY,z+2.3+NOSE+g),(TY-0.5,z+2.3+NOSE+g)],x-2.0-g,x+2.0+g)
def span(x0,d,a,b,*yz): return box(*sorted((x0+d*a,x0+d*b)),*yz)
front=front.union(box(ROOTS[0][0],ROOTS[1][0],YSO-0.2,TY,ZF-AH,ROOF+0.1))                       # the arms' root stands on the skirt
front=front.cut(box(X0+R,X1-R,TY-AT-SLIT,TY-AT,ZF-1.1,ZF+1))                                    # one line from corner to corner; under it the arms are free
noses=[]
for x0,d in ROOTS:
    front=front.union(span(x0,d,-1,AL+2.3,TY-AT,TY,ZF-AH,ROOF+0.1))
    free=span(x0,d,0,AL+3.6,TY-AT-SLIT,TY-AT,ZF-AH-0.25,ZF+1).edges(cq.selectors.BoxSelector((x0-0.1,TY-AT-0.1,-99),(x0+0.1,TY-AT+0.1,99))).fillet(1.0)
    front=front.cut(free.union(span(x0,d,AL+2.3,AL+3.6,TY-AT-SLIT,99,ZF-AH-0.25,ZF+1)))
    noses.append(nose(x0+d*AL)); back=back.cut(nose(x0+d*AL,0.3))                               # each nose has its pocket in the roof
    front=front.union(prism([(YSO-0.2,SPLIT),(YI-1.2,SPLIT),(YI-1.2,SPLIT+0.6),(YSO-0.2,SPLIT+3.05)],*sorted((x0+d*(AL+5),x0+d*(AL+8)))))   # and beside it the front sits on the back's edge
# a slot for a coin in the right side: it reaches under the front's edge and stops at the skirt
COIN=(44.0,60.5,3.7,6.2)
back=back.cut(box(X1-FI-0.1,99,*COIN).edges('|X').fillet(0.8))
for x,y in PINS: front=front.union(cyl(x,y,4.6,0.25,ROOF+0.2)).cut(cyl(x,y,2.4,-1,0.8))
front=front.union(corner(0.25,ROOF+0.2).intersect(inset(SI-0.1,-9,99).union(box(0,99,-9,99,-9,99))).cut(box(AX-2,AX+2,-9,0.05,-1,SPLIT)))
front=front.union(prism([(0.35,0.3),(1.35,0.3),(1.35,ROOF+0.1),(0.35,ROOF+0.1)],3.4,8.4))      # keeps splashes from below off the air sensor
front=front.cut(ublock(PLAY,-9,ROOF).union(box(X0-2,0.05,UY-BLK-0.9,UTOP+PLAY,-9,ROOF)))       # the port's block stands here; 0.9 below it, because the front swings up when it opens
# closes the slot in front of the probe and holds its edges down. Between them 1.9 stay open: for water, and for the
# probe's lowest part, a diode 1.1 high that must not catch when Fern is pulled out of the pot
tongue=box(PX0,PX1,YR,IY0-0.4,PZ1+0.1,SPLIT+0.3).cut(box(PX0+2.5,PX1-2.5,-9,9,-9,0.3))
front=front.union(tongue)
for x0,x1,y in ((PX0+0.1,PX0+1.2,13.5),(PX1-1.2,PX1-0.1,19.5)): front=front.union(box(x0,x1,6.0,y,PZ1+0.1,ROOF+0.2))   # the left one ends below the battery's plug
front=front.cut(box(-0.35,BX+0.35,-0.35,0.6,-1.95,0.1)).cut(VENT)
# hook at the lower edge
hk=prism([(-2.3,-0.15),(-1.35,0.8),(-1.35,ROOF+0.1),(1.0,ROOF+0.1),(1.0,0.25),(-0.45,0.25),(-0.45,0.0),(-0.95,-0.5),(-2.3,-0.5)],*HOOK)
front=front.union(hk).union(box(*HOOK,IY0-0.4,-1.0,SPLIT,ROOF+0.1))
# the soft button: a disc glued on the face, over a round hole, with a post down to the switch.
# Its skin is two layers thick and runs on under the whole rim, 1.6 wide, so it cannot tear off there: keep the top
# flat, a groove over the edge of the hollow would cut the skin loose. It stands over the window, 1.7 from the switch:
# nearer the switch its rim would cover the white the light shines through, and the ring of glue that keeps the water
# out would have to stay thin there. How hard it is to press: fit.py works it out, HOWTO.txt gives it
SW=(8.0,39.4); BC=(6.6,40.3); BR,BH,BA=6.3,5.3,4.7; WEB=0.4      # the rim, the hole in the front, the hollow
SWTOP=2.5                                # the switch's top, +0.2/-0.1
front=front.cut(cyl(*BC,2*BH,ROOF-1,ZF+1))
button=cyl(*BC,2*BR,ZF,ZF+1.0).faces('>Z').edges().chamfer(0.3).cut(cyl(*BC,2*BA,ZF-1,ZF+1.0-WEB))
button=button.union(cyl(*SW,2.5,SWTOP+0.35,ZF+0.7))
POST=math.degrees(math.atan2(SW[1]-BC[1],SW[0]-BC[0]))
for k in range(3):                       # three feet centre it in the hole, 0.2 from its wall, as far from the post as they
    # can be: 60 degrees to each side of it and one opposite. Over each the rim reaches in to the foot's inner face: so
    # each foot is 1.0 wide and stands on the rim with all of it, and the skin stays free over 84 % of its edge
    foot=box(BH-1.2,BH,-0.8,0.8,ZF-0.9,ZF+1.0-WEB).rotate((0,0,0),(0,0,1),POST+60+120*k).translate((*BC,0))
    button=button.union(foot.intersect(cyl(*BC,2*(BH-0.2),ZF-1,ZF+1)))
# window: a disc with a sloping edge, glued in from the front. The front stays closed over the
# light: 0.6 of white, three layers, so not thinner than one printed line: unlike the button's skin it need not bend.
# Behind it 6.3 mm of the clear filament itself as the light guide
LED=(14.5,37.6); LH,LS=2.3,0.6; LX=(6.6,25.05); WR,WT=5.2,1.2   # LH: the hole of the light; LS: the white over it
front=front.cut(cone(*LX,WR-WT,WR,ZF-WT,ZF)).cut(cone(*LX,WR,WR+0.3,ZF-0.2,ZF+0.1)).cut(cone(*LX,WR-WT+0.7,WR-WT,ROOF-0.01,ZF-WT+0.01))
front=front.union(cyl(*LX,12.0,4.2,ROOF+0.2).cut(cyl(*LX,10.2,3,ROOF+1)).cut(cyl(*BC,2*BH,3,9)).intersect(box(X0+SI-0.1,99,-9,99,0,9)))
window=cone(*LX,WR-WT-PLAY,WR-PLAY,ZF-WT,ZF).faces('>Z').edges().chamfer(0.25)
front=front.union(cyl(*LED,4.0,2.0,ROOF+0.2)).cut(cyl(*LED,LH,1.0,ZF-LS))
guide=cyl(*LED,1.75,ZF-LS-6.3,ZF-LS)   # not a file: a piece of filament

# ── the leaf ─────────────────────────────────────────
def bez(p,t):
    a,b,c,d=p; u=1-t
    q=[u**3*a[i]+3*u*u*t*b[i]+3*u*t*t*c[i]+t**3*d[i] for i in (0,1)]
    g=[3*u*u*(b[i]-a[i])+6*u*t*(c[i]-b[i])+3*t*t*(d[i]-c[i]) for i in (0,1)]; n=math.hypot(*g); return q,(g[0]/n,g[1]/n)
STEM=((40.0,8.5),(40.0,26.0),(42.5,41.0),(52.0,55.5)); D=0.6
def leaflet(p,a,l,w):         # a pointed leaf from p, direction a
    c,s=math.cos(a),math.sin(a); f=lambda u,v:(p[0]+u*c-v*s,p[1]+u*s+v*c)
    return WP('XY',origin=(0,0,ZF-D)).moveTo(*f(0,0)).threePointArc(f(0.46*l,w/2),f(l,0)).threePointArc(f(0.46*l,-w/2),f(0,0)).close().extrude(D+0.01)
pts=[bez(STEM,i/24) for i in range(25)]
L=[(q[0]-n[1]*(0.62-0.20*i/24),q[1]+n[0]*(0.62-0.20*i/24)) for i,(q,n) in enumerate(pts)]
Rr=[(q[0]+n[1]*(0.62-0.20*i/24),q[1]-n[0]*(0.62-0.20*i/24)) for i,(q,n) in enumerate(pts)]
parts=[WP('XY',origin=(0,0,ZF-D)).polyline(L+Rr[::-1]).close().extrude(D+0.01)]
N=10
for i in range(N):
    t=0.17+0.80*i/(N-1); q,g=bez(STEM,t); a=math.atan2(g[1],g[0]); k=math.sin(math.pi*(0.16+0.80*(1-i/(N-1)))**0.9)
    l=4.0+11.5*k*(1-0.35*i/(N-1)); w=(2.0+1.9*k)*0.87
    for s in (1,-1):          # the inside of the bend has less room: a little smaller there
        f=1.0 if s>0 else 0.86; d=a+s*math.radians((60 if s>0 else 66)-12*i/(N-1))
        parts.append(leaflet(q,d,l*f,w*f*(1 if s>0 else 0.86)))
parts.append(leaflet(bez(STEM,0.99)[0],math.atan2(bez(STEM,1)[1][1],bez(STEM,1)[1][0]),5.0,2.2))
leaf=parts[0]
for q in parts[1:]: leaf=leaf.union(q)
# round every tip and every corner, so that no wall in the leaf or between its leaflets is thinner than one printed line
def rounded(s,ds):
    f=[f for f in s.Faces() if f.normalAt().z<-0.999][0]; w=f.outerWire()
    for d in ds: w=max(w.offset2D(d),key=lambda w:cq.Face.makeFromWires(w).Area())
    return cq.Workplane(obj=cq.Solid.extrudeLinear(cq.Face.makeFromWires(w,f.innerWires()),cq.Vector(0,0,D+0.01)))
leaf=rounded(leaf.solids().val(),(0.235,-0.47,0.235))
# the name gets the same rounding. OCC's offset fails on the font's curves, so it works on their outline as a polygon
# of 0.05 steps; the offset of a face moves its holes too, so the eye of the e stays open. Then one smooth curve
# through each outline keeps the files small
def smoothed(f,ds=(0.235,-0.47,0.235)):
    pts=lambda w,h:w.positions([i*h/w.Length() for i in range(int(w.Length()/h))])
    face=lambda ws:cq.Face.makeFromWires(ws[0],ws[1:])
    f=face([cq.Wire.makePolygon(pts(w,0.05),close=True) for w in (f.outerWire(),*f.innerWires())])
    for d in ds:
        o=BRepOffsetAPI_MakeOffset(f.wrapped,GeomAbs_Arc); o.Perform(d)
        f=face(sorted(cq.Shape.cast(o.Shape()).Wires(),key=lambda w:-cq.Face.makeFromWires(w).Area())); assert f.isValid()
    f=face([cq.Wire.assembleEdges([cq.Edge.makeSpline(pts(w,0.1),periodic=True)]) for w in (f.outerWire(),*f.innerWires())])
    assert f.isValid(); return f
word=WP('XY',origin=(LX[0]-WR,6.4,ZF-D)).text('Fern',8.2,D+0.01,combine=False,fontPath=FONT,kind='bold',halign='left',valign='center')
for f in word.faces('<Z').vals(): leaf=leaf.union(cq.Workplane(obj=cq.Solid.extrudeLinear(smoothed(f),cq.Vector(0,0,D+0.01))))
leaf=leaf.cut(box(-9,99,-9,99,ZF,ZF+1))
front=front.cut(leaf)
bare=front                               # without its noses, for fit.py
for n in noses: front=front.union(n)

def flip(s,ref=None):
    k=(ref or s).val().BoundingBox(); return s.rotate((0,0,0),(1,0,0),180).translate((0,0,k.zmax))
def down(s): return s.translate((0,0,-s.val().BoundingBox().zmin))
P={'back':back,'plate':plate,'front':front,'leaf':leaf,'window':window,'button':button}
PRINT={'back':lambda:down(back),'plate':lambda:down(plate),'front':lambda:flip(front),'leaf':lambda:flip(leaf,front),'window':lambda:flip(window),'button':lambda:flip(button)}
COL={'back':(.36,.47,.36),'plate':(.83,.84,.80),'front':(.95,.94,.90),'leaf':(.20,.42,.24),'window':(.86,.95,.95),'button':(.20,.42,.24)}
def whole():
    """fern.step: the closed case with the board, a 5.5 mm cell and the SEN0193 in it."""
    t,x0,x1,n=21.5,40.5,63.5,1.75; a=cq.Assembly(name='Fern'); C=cq.Color
    for k in P: a.add(P[k],name=k,color=C(*COL[k]))
    blade=[(x0,t-.6),(x0,t-16.2),(x0+n,t-18),(x0+n,t-22.1),(x0,t-24),(x0,t-86.8),(52,t-98),(x1,t-86.8),(x1,t-24),(x1-n,t-22.1),(x1-n,t-18),(x1,t-16.2),(x1,t-.6),(x1-.6,t),(x0+.6,t)]
    a.add(cq.Workplane('XY',origin=(0,0,-3.2)).polyline(blade).close().extrude(1.6).union(box(50.9,61.0,t-7.9,t-.4,-1.6,4.0).cut(box(51.9,60.0,t-6.5,t,-0.6,3.0))),name='probe',color=C(.05,.05,.06))
    a.add(rbox(1,54.2,1.2,35.8,-12.2,-6.7,1.5),name='cell',color=C(.6,.62,.65))
    s=sorted(cq.importers.importStep('board.step').translate((0,0,-1.6)).solids().vals(),key=lambda q:-q.BoundingBox().xlen*q.BoundingBox().ylen)
    a.add(s[0],name='board',color=C(.05,.05,.06)); a.add(cq.Compound.makeCompound(s[1:]),name='board_parts',color=C(.55,.55,.57))
    a.export('fern.step',write_pcurves=False)
if __name__=='__main__':
    import sys
    for n,s in P.items():
        b=s.val().BoundingBox(); print(n,'solids',s.solids().size(),'valid',s.val().isValid(),'size',[round(v,1) for v in (b.xlen,b.ylen,b.zlen)],'cm3',round(s.val().Volume()/1000,1))
        a=cq.Assembly(name=n); a.add(s,name=n+'_part',color=cq.Color(*COL[n])); a.export(n+'.step')
        cq.exporters.export(PRINT[n](),n+'.stl',tolerance=0.04,angularTolerance=0.15)
    if '--whole' in sys.argv: whole()
    if '--fit' in sys.argv: import fit; sys.exit(fit.main(P,guide,bare,noses))
