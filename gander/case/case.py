"""Case for Gander, the alarm controller, board revision B. Millimetres.

Frame: the board's lower left corner is (0, 0), its component face is z = 0, y is up and
z points at you. The base goes on the wall; the cover hooks in at the top, swings shut and
snaps onto a latch in the middle of the lower edge. A screwdriver in the slot under it lets
go. One M3 x 10 screw can lock it. The board has four M3 x 6 screws, the two next to the
antennas of nylon. The battery lies above the board, the wires have the lower third.

Print in ASA, 0.2 mm layers, unfilled and without metal flakes: the antennas are inside.
The STL files lie as they are printed, none needs supports:
  base         on its back. Two thin pillars carry the latch while it prints
  cover        on its face, with band and marks set into it
  band         with the cover, in black
  marks        with the cover, in white: the name and the three signs
               cover_with_band.3mf has these three as one object, each part in its place
  cover_plain  instead of these three, for one filament: name and signs are engraved
  lights       three flat guides, clear, on their sides
  spring       on its side: presses the lid switch
  pin          flat: the PAIR button

python case.py            writes all files and the drilling template
python case.py --fit      checks how everything fits, moves, snaps and holds (fit.py)
"""
import cadquery as cq, math, os
WP=cq.Workplane
HERE=os.path.dirname(os.path.abspath(__file__))
FONT=os.path.join(HERE,'font','Inter-Bold.ttf')       # free, SIL Open Font License
X0,X1,Y0,Y1=-5.0,125.0,-53.0,112.0       # 130 x 165
W=2.0; BT=1.6; POST=5.5; BACK=1.5; FACE=2.0; R=12.0
ZI=-BT-POST; ZB=ZI-BACK                  # inside and outside of the back: -7.1, -8.6
ROOF=16.9; ZF=ROOF+FACE                  # 18.9: 27.5 deep
SPLIT=3.0; GAP=0.5                       # the base ends at 3.0, a shadow line, the cover begins at 3.5
IX0,IX1,IY0,IY1=X0+W,X1-W,Y0+W,Y1-W
HOLES=[(4.0,33.4),(116.0,34.2),(4.0,48.0),(116.0,48.0)]
PACK=(24.0,96.0,69.5,108.5); PACKH=20.0  # the largest battery: 72 x 39 x 20
def box(x0,x1,y0,y1,z0,z1): return WP('XY').box(x1-x0,y1-y0,z1-z0,centered=False).translate((x0,y0,z0))
def rbox(x0,x1,y0,y1,z0,z1,r): return box(x0,x1,y0,y1,z0,z1).edges('|Z').fillet(r)
def cyl(x,y,d,z0,z1): return WP('XY',origin=(x,y,z0)).circle(d/2).extrude(z1-z0)
def ycyl(x,z,d,y0,y1): return WP('XZ',origin=(x,y1,z)).circle(d/2).extrude(y1-y0)
def xcyl(y,z,d,x0,x1): return WP('YZ',origin=(x0,y,z)).circle(d/2).extrude(x1-x0)
def ring(o,i,z0,z1): return rbox(X0+o,X1-o,Y0+o,Y1-o,z0,z1,R-o).cut(rbox(X0+i,X1-i,Y0+i,Y1-i,z0-1,z1+1,R-i))
def many(q):
    s=None
    for a in q: s=a if s is None else s.union(a)
    return s

def mark(x,y,z,up=0,below=False,d=0.4):
    """The SheetsData mark, 10 mm, pressed d deep into a face at height z, in the part's own
    colour: the stroke sinks and its S stays. Turned by up degrees; mirrored where it is read
    from below. Its outline is the brand's sheetsdata-mark-mono.dxf, copied beside this file."""
    f=cq.importers.importDXF(os.path.join(HERE,'sheetsdata-mark-mono.dxf')).faces().val()
    if below: f=f.mirror('YZ')
    s=cq.Solid.extrudeLinear(f,cq.Vector(0,0,d+0.01)).rotate(cq.Vector(),cq.Vector(0,0,1),up)
    return cq.Workplane(obj=s.translate(cq.Vector(x,y,z-0.01 if below else z-d)))

# ── base ─────────────────────────────────────────────
base=rbox(X0,X1,Y0,Y1,ZB,SPLIT,R).faces('<Z').edges().chamfer(1.0)
base=base.cut(rbox(IX0,IX1,IY0,IY1,ZI,SPLIT+1,R-W))
base=base.cut(rbox(X0+1.0,X1-1.0,Y0+1.0,Y1-1.0,SPLIT-1.6,SPLIT+1,R-1.0))          # the cover's lip sits here
for x,y in HOLES:
    base=base.union(cyl(x,y,8.0,ZI-0.1,-BT)).union(WP('XY',origin=(x,y,ZI-0.1)).circle(5.0).workplane(offset=1.1).circle(4.0).loft())
    base=base.cut(cyl(x,y,2.7,ZI-0.3,0))
# under the terminals, in front of their solder tails: they are pushed and pulled
for x0,x1 in ((1,17),(31,60),(62,91),(93,117.5)): base=base.union(box(x0,x1,0.8,3.6,ZI-0.1,-BT))
# the battery's corner stops and two bridges for a 16 mm strap
px0,px1,py0,py1=PACK
for x,s in ((px0-0.8,-1),(px1+0.8,1)):
    base=base.union(box(min(x,x+s*1.6),max(x,x+s*1.6),py0+0.3,py0+9,ZI-0.1,8)).union(box(min(x,x+s*1.6),max(x,x+s*1.6),py1-9,py1+0.6,ZI-0.1,8))
    b=box(min(x,x+s*4.0),max(x,x+s*4.0),py0+10.2,py1-10.2,ZI-0.1,-1.5).cut(box(min(x,x+s*4.0)-1,max(x,x+s*4.0)+1,py0+11.2,py1-11.2,ZI+0.0,-3.7)); base=base.union(b)
for a,b in ((px0-2.0,px0+8),(px1-8,px1+2.0)): base=base.union(box(a,b,py0-1.15,py0-0.15,ZI-0.1,4.0))   # keeps its weight off the board's edge
# wires: in through the back, or through the lower edge
SLOTS=((34.0,59.0),(69.0,94.0))
for a,b in SLOTS: base=base.cut(rbox(a,b,-45.5,-34.5,ZB-1,ZI+1,4.0))
TABS=(37.75,50.75,77.25,90.25); USB=24.0
COMB=[34.0+10.0*i for i in range(7)]      # seven bridges between openings and plugs: every cable is tied down here
for x in COMB:
    base=base.union(box(x-2.6,x+2.6,-33.4,-27.4,ZI-0.1,-3.3).edges('>Z and |X').fillet(0.7).cut(box(x-4,x+4,-32.2,-28.6,ZI,-4.9)))
base=base.union(box(USB-3,USB+3,-49.6,-44.0,ZI-0.1,-2.0).cut(box(USB-4,USB+4,-48.4,-45.2,ZI,-3.7)))     # low enough for the plug to slide over it
# on the wall: two keyholes to hang it, the right one forgiving, two plain holes that lock it;
# none behind the battery or near an antenna
LOCKS=[(9.0,-22.0),(111.0,-22.0)]
for x,y in LOCKS: base=base.cut(box(x-4.0,x+4.0,y-2.75,y+2.75,ZB-1,ZI+1).edges('|Z').fillet(2.7))
KEYS=[(9.0,93.0,4.2),(111.0,93.0,6.0)]    # where the heads go in; the screws sit 7 higher
for x,y,w in KEYS: base=base.cut(cyl(x,y,8.4,ZB-1,ZI+1)).cut(box(x-w/2,x+w/2,y,y+7,ZB-1,ZI+1)).cut(cyl(x,y+7,w,ZB-1,ZI+1))
# the wall sensor: a magnet of 10 x 3 on the wall reaches in through this slot, right behind the
# sensor on the board. The base comes down 7 onto its screws, so the slot is 7 longer.
MX,MY,MD,MH=38.0,53.0,10.0,3.0
base=base.cut(box(MX-MD/2-1.5,MX+MD/2+1.5,MY-7.0-MD/2-1.5,MY+MD/2+1.5,ZB-1,ZI+1).edges('|Z').fillet(4.0))
# the latch: a beam along the lower wall, held at both ends, with a post in its middle. It bends and
# twists sideways, in the plane of the printed layers. Nose and ledge slope by BARB, so that a pull at the
# cover runs through the middle of the beam: it stretches the latch and does not open it.
LX=64.0; LA,LB=44.0,84.0; LT=1.6          # middle, free length, thickness
LY=IY0-0.3; LZ0,LZ1=-5.3,1.1              # the beam's outer face, lower and upper edge
NOSE=1.3; HOLD=8.0; BARB=8.0; PB=IY0+3.6            # how far the nose reaches into the cover's wall, where it holds, the post's back
UNDER=0.6                                 # so far out the post grows at 45 degrees; the slope that holds begins there
base=base.cut(box(LA,LB,IY0-0.8,IY0+0.1,ZI,1.5))                               # the lower wall is 1.2 thick behind it
for a,b in ((LA-5.0,LA),(LB,LB+5.0)): base=base.union(box(a,b,IY0-0.1,IY0+3.4,ZI-0.1,LZ1))
beam=box(LA-1,LB+1,LY,LY+LT,LZ0,LZ1)
for x,k in ((LA,1),(LB,-1)): beam=beam.union(box(min(x-k,x+k*1.2),max(x-k,x+k*1.2),LY+LT-0.1,LY+LT+1.2,LZ0,LZ1).cut(cyl(x+k*1.2,LY+LT+1.2,2.4,LZ0-1,LZ1+1)))   # fillets of 1.2 at the ends
def nose(p):                              # the post with its nose, seen from the side (y, z)
    f=IY0+0.5; t=IY0-p; u=IY0-UNDER; up=lambda y:HOLD+(y-(IY0-NOSE))*math.tan(math.radians(BARB))
    return WP('YZ',origin=(LX-4.0,0,0)).polyline([(LY,LZ0),(LY,LZ1),(f,LZ1+0.8),(f,up(u)-(f-u)),(u,up(u)),(t,up(t)),(t,HOLD+1.2),(f,HOLD+1.2+(f-t)/math.tan(math.radians(30))),(PB-0.8,HOLD+1.2+(f-t)/math.tan(math.radians(30))),(PB,HOLD+3.4),(PB,LZ0)]).close().extrude(8.0)
for x,k in ((LX-4.0,-1),(LX+4.0,1)): beam=beam.union(box(min(x-k,x+k*1.2),max(x-k,x+k*1.2),LY+LT-0.1,LY+LT+1.2,LZ0,LZ1).cut(cyl(x+k*1.2,LY+LT+1.2,2.4,LZ0-1,LZ1+1)))
ribs=None                                  # at both ends it grows at 45 degrees to its very edge: the slope that holds bridges
for a,b in ((LX-4.0,LX-3.0),(LX+3.0,LX+4.0)):     # the 6 between them, so no layer of it starts in the air
    q=WP('YZ',origin=(a,0,0)).polyline([(IY0+0.6,HOLD-NOSE-0.6),(IY0-NOSE,HOLD),(IY0-NOSE,HOLD+1.0),(IY0+0.6,HOLD+1.0)]).close().extrude(b-a); ribs=q if ribs is None else ribs.union(q)
latch=beam.union(nose(NOSE)).union(ribs).cut(WP('YZ',origin=(LX-6.0,0,0)).polyline([(LY+LT,LZ0-1),(LY+LT,LZ0),(PB+1,LZ0+PB+1-LY-LT),(PB+1,LZ0-1)]).close().extrude(12.0))   # under the post it slopes, to print without supports
pillars=box(LX-3.4,LX-2.5,LY+0.3,LY+1.3,ZI-0.1,LZ0+0.1).union(box(LX+2.5,LX+3.4,LY+0.3,LY+1.3,ZI-0.1,LZ0+0.1))   # they break off at the first push
# behind it a stop, so that a screwdriver cannot bend it too far
stop=WP('YZ',origin=(LX-3.0,0,0)).polyline([(-45.6,ZI-0.1),(-45.6,7.5),(-43.4,7.5),(-37.0,-4.6),(-37.0,ZI-0.1)]).close().extrude(6.0)
base=base.union(stop)
# one screw can lock the cover, up through its lower edge
SX=(110.0,); SZ=8.0
for x in SX: base=base.union(box(x-4.6,x+4.6,IY0+2.5,IY0+12.5,ZI-0.1,12.3)).cut(ycyl(x,SZ,2.6,IY0,IY0+13))
# the PAIR button through the left side
PY=41.0
base=base.cut(box(X0-1,IX0+1,PY-1.4,PY+1.4,-0.4,SPLIT+1))      # open at the top: the cover closes it
for k in (-1,1): base=base.union(WP('YZ',origin=(X0,0,0)).polyline([(PY+k*1.5,2.35),(PY+k*1.4,2.35),(PY+k*1.05,2.65),(PY+k*1.05,2.75),(PY+k*1.4,SPLIT),(PY+k*1.5,SPLIT)]).close().extrude(1.0))   # two small bumps keep it there while the cover is off
# air, low at the sides
for y in range(8,29,5):
    for x in (X0-1,IX1-1): base=base.cut(box(x,x+4,y,y+2.0,-5.6,0.6).edges('|X').fillet(0.95))

base=base.cut(mark((X0+X1)/2,(Y0+Y1)/2,ZB,below=True))           # the maker's mark, in the middle of the back

fixed=base                                # without the latch, for the fit test
base=base.union(latch).union(pillars)

# ── cover ────────────────────────────────────────────
cover=rbox(X0,X1,Y0,Y1,SPLIT+GAP,ZF,R).faces('>Z').edges().chamfer(2.0)          # 45 degrees: it is printed on this face
cover=cover.cut(rbox(IX0,IX1,IY0,IY1,SPLIT-1,ROOF,R-W).faces('>Z').edges().chamfer(1.2))
lip=ring(1.2,2.4,SPLIT-1.5,SPLIT+1.0).union(ring(1.2,2.2,SPLIT+0.9,SPLIT+1.4))
for x in SX: lip=lip.cut(box(x-5.6,x+5.6,Y0-1,IY0+3,SPLIT-3,SPLIT))
lip=lip.cut(box(X0,IX0+1,PY-3,PY+3,SPLIT-3,SPLIT))                            # room for the button
lip=lip.cut(box(LX-5.0,LX+5.0,Y0-1,IY0+3,SPLIT-3,SPLIT+1.5))                  # and for the latch
cover=cover.union(lip)
# two hooks at the top, beside the battery: they reach into pockets of the base's upper wall
for a,b in ((11.0,21.0),(99.0,109.0)):
    base,fixed=[q.cut(box(a-0.4,b+0.4,IY1-0.5,IY1+1.2,-3.0,0.1)) for q in (base,fixed)]
    q=WP('YZ',origin=(a,0,0)).polyline([(107.4,ROOF+0.2),(107.4,-2.6),(110.3,-2.6),(111.0,-1.9),(111.0,-1.15),(109.6,0.25),(109.6,ROOF+0.2)]).close().extrude(b-a)
    q=q.union(WP('YZ',origin=(a,0,0)).polyline([(107.5,ROOF+0.1),(105.9,ROOF+0.1),(107.5,ROOF-1.5)]).close().extrude(b-a))   # a wider foot
    cover=cover.union(q).union(box(a,b,109.4,IY1+0.3,SPLIT+0.8,ROOF+0.2))
# the screw from below, hidden
for x in SX:
    cover=cover.union(box(x-5.6,x+5.6,IY0-0.1,IY0+2.0,SPLIT,ROOF+0.2)).cut(ycyl(x,SZ,3.4,Y0-1,IY0+3)).cut(ycyl(x,SZ,6.4,Y0-1,Y0+2.5))
# air at the sides, low beside the terminals and high beside the battery; nothing on the face, nothing open above the battery
for y in [8.0+i*5.0 for i in range(5)]+[73.0+i*5.0 for i in range(6)]:
    for x in (X0-1,IX1-1): cover=cover.cut(box(x,x+4,y,y+2.0,5.0,12.0).edges('|X').fillet(0.95))
# cables that do not come through the wall: thin tabs in the lower edge, to break out
for x in TABS:
    cover=cover.cut(box(x-5.75,x+5.75,IY0-1.3,IY0+1,SPLIT-2,12.0))
cover=cover.cut(box(17.9,30.1,Y0-1,IY0+1,SPLIT-2,10.0).edges('|Y').edges('>Z').fillet(3.0))   # USB-C
base,fixed=[q.cut(box(17.9,30.1,Y0-1,IY0+1,-4.4,SPLIT+1).edges('|Y').edges('<Z').fillet(3.0)) for q in (base,fixed)]
# where the latch snaps in: a window behind the wall, its lower part open as a slot for the screwdriver
# The ledge faces down as the cover is printed. Under the slot a skin 0.3 high is left standing, out to SKIN, 0.2 short of
# the nose's tip, and the ledge prints on it: it reaches 0.6 past the skin and holds the nose's slope from its tip to EDGE.
LEDGE=HOLD-0.3; WX=(LX-4.3,LX+4.3); SKIN=IY0-NOSE-0.2; EDGE=IY0-NOSE+0.4
rise=lambda y:LEDGE+(y-(IY0-NOSE))*math.tan(math.radians(BARB))
cover=cover.cut(WP('YZ',origin=(WX[0],0,0)).polyline([(SKIN,LEDGE),(IY0-NOSE,LEDGE),(IY0+1,rise(IY0+1)),(IY0+1,HOLD+4.8),(Y0+0.8,HOLD+4.8),(Y0+0.8,HOLD+2.0),(Y0-1,HOLD+2.0),(Y0-1,LEDGE+0.3),(SKIN,LEDGE+0.3)]).close().extrude(WX[1]-WX[0]))
for a,b in ((WX[0],LX-2.7),(LX+2.7,WX[1])):        # the ribs never touch: the ledge holds only between them
    cover=cover.cut(WP('YZ',origin=(a,0,0)).polyline([(IY0+0.1,HOLD-NOSE-0.55),(SKIN,LEDGE),(SKIN,LEDGE+1),(IY0+0.1,LEDGE+1)]).close().extrude(b-a))
drop=rise(EDGE)-0.4                               # at EDGE the ledge drops straight 0.4, so its first layers end there, then it slopes
cover=cover.cut(WP('YZ',origin=(WX[0],0,0)).polyline([(IY0+0.1,drop-(IY0+0.1-EDGE)),(EDGE,drop),(EDGE,LEDGE+1.5),(IY0+0.1,LEDGE+1.5)]).close().extrude(WX[1]-WX[0]))   # away at 45 degrees, 1.0 below the post's own
cover=cover.cut(WP('YZ',origin=(WX[0]-1,0,0)).polyline([(IY0+0.1,SPLIT+GAP-0.1),(IY0+0.1,SPLIT+GAP+1.1),(IY0-1.1,SPLIT+GAP-0.1)]).close().extrude(WX[1]-WX[0]+2))
cover=cover.cut(WP('XZ',origin=(0,Y0+0.4,0)).polyline([(LX-2.2,16.0),(LX+2.2,16.0),(LX,12.6)]).close().extrude(2))      # an arrow points to it
cover=cover.cut(WP(cq.Plane(origin=(X0+0.4,PY,11.0),xDir=(0,0,1),normal=(-1,0,0))).text('PAIR',5.0,2,combine=False,fontPath=FONT,halign='center',valign='center'))

# the band with the lights, the name and the signs
D=0.6
LED=[(70.3,53.5),(75.4,53.5),(80.5,53.5)]
BY0,BY1=43.5,65.5
band=rbox(1.0,119.0,BY0,BY1,ZF-D,ZF,6.0)
def text(s,x,y,h,al='left'): return WP('XY',origin=(x,y,ZF-D)).text(s,h*1.38,D,combine=False,fontPath=FONT,halign=al,valign='center')
def flat(pts): return WP('XY',origin=(0,0,ZF-D)).polyline(pts).close().extrude(D)
def solidset(q): return [cq.Workplane(obj=v) for v in q.solids().vals()]
marks=solidset(text('Gander',8.5,54.6,8.6))
def bolt(x,y,s): return flat([(x+a*s,y+b*s) for a,b in ((0.15,1.0),(-0.62,-0.16),(-0.08,-0.16),(-0.2,-1.0),(0.62,0.2),(0.08,0.2))])
def cell(x,y): return box(x-2.1,x+1.6,y-1.3,y+1.3,ZF-D,ZF).cut(box(x-1.5,x+1.0,y-0.7,y+0.7,ZF-9,ZF+9)).union(box(x+1.5,x+2.2,y-0.6,y+0.6,ZF-D,ZF))
def lock(x,y): return box(x-1.7,x+1.7,y-2.0,y+0.4,ZF-D,ZF).union(WP('XY',origin=(x,y+0.8,ZF-D)).circle(1.45).circle(0.8).extrude(D).cut(box(x-3,x+3,y-3,y+0.8,ZF-9,ZF+9))).union(box(x-1.45,x-0.8,y,y+0.8,ZF-D,ZF)).union(box(x+0.8,x+1.45,y,y+0.8,ZF-D,ZF))
SY=59.4
marks+= [bolt(LED[0][0],SY,2.2),cell(LED[1][0],SY),lock(LED[2][0],SY-0.1)]
marks=cq.Workplane(obj=cq.Compound.makeCompound([v for m in marks for v in m.solids().vals()]))
for m in marks.solids().vals(): band=band.cut(cq.Workplane(obj=m))
band=cq.Workplane(obj=cq.Compound.makeCompound([v.fix() for v in band.solids().vals()]))
for x,y in LED: band=band.cut(box(x-1.8,x+1.8,y-1.1,y+1.1,0,99))
# three light guides in one block that keeps their light apart
cover=cover.union(box(LED[0][0]-2.0,LED[2][0]+2.0,53.5-2.4,53.5+2.4,1.4,ROOF+0.2))      # down to the lamps, or each guide shows its neighbour
lights=None
for x,y in LED:
    cover=cover.cut(box(x-1.4,x+1.4,y-1.1,y+1.1,0,ZF+1)).cut(box(x-1.8,x+1.8,y-1.1,y+1.1,ROOF,ZF+1))
    q=box(x-1.2,x+1.2,y-0.9,y+0.9,2.6,ZF).union(box(x-1.6,x+1.6,y-0.9,y+0.9,ROOF,ZF)).edges('<Z').chamfer(0.3); lights=q if lights is None else lights.union(q)
# the buzzer speaks through 19 holes
BZ=(38.55,30.15)
cover=cover.union(cyl(*BZ,18.0,8.0,ROOF+0.2).cut(cyl(*BZ,15.6,7.0,ROOF+0.3)))
for r,n in ((0,1),(3.0,6),(6.0,12)):
    for i in range(n):
        a=2*math.pi*i/max(n,1); cover=cover.cut(cyl(BZ[0]+r*math.cos(a),BZ[1]+r*math.sin(a),1.5,ROOF-1,ZF+1))
# the lid switch: a printed leaf spring, pushed into a pocket of the cover, presses its plunger
TX,TY=71.13,29.5; SW=12.0; TIP=4.4         # free, the tip hangs 2.6 below where the switch works
A0=TX+37.0
spring=WP('XZ',origin=(0,TY+SW/2,0)).polyline([(TX-3.0,TIP+0.6),(TX-1.0,TIP),(TX+1.0,TIP),(TX+3.0,TIP+0.6),(TX+4.0,TIP+0.8),(A0-2,8.0),(A0+1.1,8.0),(A0+1.1,ROOF-0.45),(A0+0.7,ROOF-0.05),(A0-1.0,ROOF-0.05),(A0-1.4,ROOF-0.45),(A0-1.4,11.4),(A0-2.6,10.1),(TX+4.0,TIP+2.6),(TX-3.0,TIP+1.9)]).close().extrude(SW)
pocket=box(A0-3.6,A0+3.2,TY-SW/2-2.0,TY+SW/2+2.0,10.6,ROOF+0.2).cut(box(A0-1.55,A0+1.15,TY-SW/2-0.15,TY+SW/2+0.15,10.0,ROOF)).cut(box(A0-4,A0-1.5,TY-SW/2-0.15,TY+SW/2+0.15,10.0,11.6))
cover=cover.union(pocket)
for y in (TY-2.5,TY+2.5): cover=cover.union(WP('XY',origin=(0,0,10.6)).polyline([(A0-1.6,y-0.5),(A0-1.2,y),(A0-1.6,y+0.5)]).close().extrude(ROOF-10.5))   # crush ribs: no play
plain=cover.cut(marks)                      # for one filament: name and signs engraved, no band
cover=cover.cut(rbox(1.0,119.0,BY0,BY1,ZF-D,ZF+1,6.0)).cut(band).cut(marks)
# the PAIR button: a head for a fingertip, 0.7 before the wall, that also stops it before it hurts the
# switch. The collar inside keeps it from falling out
pin=box(X0-0.8,-0.35,PY-1.15,PY+1.15,-0.2,2.3).union(box(IX0+0.3,IX0+1.5,PY-2.7,PY+2.7,-0.2,2.3)).union(box(X0-2.3,X0-0.7,PY-3.5,PY+3.5,-0.2,5.0).edges('<X and (not <Z)').chamfer(0.5))

def flip(s,ref=None):
    k=(ref or s).val().BoundingBox(); return s.rotate((0,0,0),(1,0,0),180).translate((0,0,k.zmax))
def down(s): return s.translate((0,0,-s.val().BoundingBox().zmin))
PRINT={'base':lambda:down(base),'cover':lambda:flip(cover),'band':lambda:flip(band,cover),'marks':lambda:flip(marks,cover),'cover_plain':lambda:flip(plain),'lights':lambda:down(lights.rotate((0,0,0),(1,0,0),90)),'spring':lambda:down(spring.rotate((0,0,0),(1,0,0),90)),'pin':lambda:down(pin)}
PARTS={'base':base,'cover':cover,'band':band,'marks':marks,'lights':lights,'spring':spring,'pin':pin}

def colours(path):
    """Cover, band and marks as one 3MF: three parts that keep their places, each with its colour."""
    import zipfile
    parts=(('cover','#F4F4F0'),('band','#101112'),('marks','#F4F4F0')); obj=[]
    for i,(n,_) in enumerate(parts):
        v,t=PRINT[n]().val().tessellate(0.04,0.15); num={}; tri=[]
        new=[num.setdefault((round(q.x,4),round(q.y,4),round(q.z,4)),len(num)) for q in v]
        for a,b,c in ((new[a],new[b],new[c]) for a,b,c in t):
            if a!=b and b!=c and a!=c: tri.append(f'<triangle v1="{a}" v2="{b}" v3="{c}"/>')
        dots=''.join(f'<vertex x="{x:.4f}" y="{y:.4f}" z="{z:.4f}"/>' for x,y,z in num)
        obj.append(f'<object id="{i+2}" name="{n}" type="model" pid="1" pindex="{i}"><mesh><vertices>{dots}</vertices><triangles>{"".join(tri)}</triangles></mesh></object>')
    base=''.join(f'<base name="{n}" displaycolor="{c}"/>' for n,c in parts)
    whole='<object id="9" name="Gander cover" type="model"><components>'+''.join(f'<component objectid="{i+2}"/>' for i in range(3))+'</components></object>'
    xml='<?xml version="1.0" encoding="UTF-8"?><model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02"><metadata name="Title">Gander cover</metadata><resources><basematerials id="1">'+base+'</basematerials>'+''.join(obj)+whole+'</resources><build><item objectid="9" transform="1 0 0 0 1 0 0 0 1 65 134.5 0"/></build></model>'
    files={'[Content_Types].xml':'<?xml version="1.0" encoding="UTF-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>',
      '_rels/.rels':'<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel0" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>','3D/3dmodel.model':xml}
    with zipfile.ZipFile(path,'w',zipfile.ZIP_DEFLATED) as z:
        for n,t in files.items(): z.writestr(zipfile.ZipInfo(n,(2026,1,1,0,0,0)),t,zipfile.ZIP_DEFLATED)

def template(folder=HERE):
    """Drilling template, 1:1 on A4: an SVG and a PDF from the same numbers."""
    W,H=210.0,297.0; ox,oy=(W-(X1-X0))/2-X0,H-95.0+Y0   # paper: x to the right, y down
    P=lambda x,y:(ox+x,oy-y); lines=[]; texts=[]
    def seg(a,b,w=0.25): lines.append((P(*a),P(*b),w))
    def arc(x,y,d,w=0.25,a0=0,a1=360):
        n=48; q=[(x+d/2*math.cos(math.radians(a0+(a1-a0)*i/n)),y+d/2*math.sin(math.radians(a0+(a1-a0)*i/n))) for i in range(n+1)]
        for a,b in zip(q,q[1:]): seg(a,b,w)
    def rr(x0,x1,y0,y1,r,w=0.25):
        for a,b in (((x0+r,y0),(x1-r,y0)),((x0+r,y1),(x1-r,y1)),((x0,y0+r),(x0,y1-r)),((x1,y0+r),(x1,y1-r))): seg(a,b,w)
        for x,y,a in ((x1-r,y1-r,0),(x0+r,y1-r,90),(x0+r,y0+r,180),(x1-r,y0+r,270)): arc(x,y,2*r,w,a,a+90)
    rr(X0,X1,Y0,Y1,R,0.4)
    def hole(x,y,s):
        arc(x,y,6); seg((x-6,y),(x+6,y)); seg((x,y-6),(x,y+6)); texts.append((x+(5 if x<60 else -5),y+5,3.2,s,'start' if x<60 else 'end'))
    for x,y,w in KEYS: hole(x,y+7,'Upper screw')
    for x,y in LOCKS: hole(x,y,'Lower screw')
    for a,b in SLOTS: rr(a,b,-45.5,-34.5,4.0)
    arc(MX,MY,MD); seg((MX-8,MY),(MX+8,MY)); seg((MX,MY-8),(MX,MY+8)); texts.append((MX+10,MY-1.2,3.2,'Magnet, 10 x 3 mm','start'))
    texts.append((64,-30.5,3.2,'Cables come out of the wall here','middle'))
    texts.append((60,78,6.0,'Gander','middle')); texts.append((60,68,3.4,'Drilling template, rev B. Print at 100 %, not "fit to page".','middle'))
    texts.append((60,61,3.4,'Hold it level, mark the four screws and the cables, then take it off and drill.','middle'))
    texts.append((60,38,3.4,'Screws: up to 4 mm thread, flat head of 7 to 8 mm.','middle'))
    texts.append((60,47,3.4,'Look for cables and pipes in the wall first.','middle'))
    seg((10,30),(110,30),0.4)
    for i in range(11): seg((10+10*i,30),(10+10*i,33 if i%5 else 34.5),0.25)
    texts.append((60,23.5,3.4,'This line must be exactly 100 mm long.','middle')); texts.append((60,104,3.0,'top','middle'))
    svg=[f'<svg xmlns="http://www.w3.org/2000/svg" width="{W:g}mm" height="{H:g}mm" viewBox="0 0 {W:g} {H:g}"><rect width="{W:g}" height="{H:g}" fill="#fff"/><g stroke="#000" stroke-linecap="round">']
    svg+=[f'<path d="M{a[0]:.3f} {a[1]:.3f}L{b[0]:.3f} {b[1]:.3f}" stroke-width="{w}"/>' for a,b,w in lines]+['</g><g font-family="Helvetica,Arial,sans-serif">']
    svg+=[f'<text x="{P(x,y)[0]:.2f}" y="{P(x,y)[1]:.2f}" font-size="{h}" text-anchor="{a}">{t.replace(chr(34),"&quot;")}</text>' for x,y,h,t,a in texts]+['</g></svg>']
    open(os.path.join(folder,'drilling-template.svg'),'w').write('\n'.join(svg)+'\n')
    k=72/25.4; wide={c:v for c,v in zip(' ,.%"()-0123456789',(278,278,278,889,355,333,333,333)+(556,)*10)}
    wide.update({c:v for c,v in zip('MBabcdefghijklmnopqrstuvwxyzACDGHLPSTU:',(833,667,556,556,500,556,556,278,556,556,222,222,500,222,833,556,556,556,556,333,500,278,556,500,722,500,500,500,667,722,722,778,722,556,667,667,611,722,278))})
    out=['1 J']+[f'{w*k:.3f} w {a[0]*k:.3f} {(H-a[1])*k:.3f} m {b[0]*k:.3f} {(H-b[1])*k:.3f} l S' for a,b,w in lines]
    for x,y,h,t,a in texts:
        u,v=P(x,y); u-={'start':0,'middle':0.5,'end':1}[a]*sum(wide[c] for c in t)*h/1000
        out.append(f'BT /F {h*k:.3f} Tf {u*k:.3f} {(H-v)*k:.3f} Td ({t.replace("(",chr(92)+"(").replace(")",chr(92)+")")}) Tj ET')
    body='\n'.join(out).encode('latin-1')
    objs=[b'<</Type/Catalog/Pages 2 0 R/ViewerPreferences<</PrintScaling/None>>>>',b'<</Type/Pages/Kids[3 0 R]/Count 1>>',f'<</Type/Page/Parent 2 0 R/MediaBox[0 0 {W*k:.3f} {H*k:.3f}]/Contents 4 0 R/Resources<</Font<</F 5 0 R>>>>>>'.encode(),b'<</Length %d>>stream\n'%len(body)+body+b'\nendstream',b'<</Type/Font/Subtype/Type1/BaseFont/Helvetica/Encoding/WinAnsiEncoding>>']
    pdf=b'%PDF-1.4\n'; at=[]
    for i,o in enumerate(objs): at.append(len(pdf)); pdf+=b'%d 0 obj\n'%(i+1)+o+b'\nendobj\n'
    x=len(pdf); pdf+=b'xref\n0 %d\n0000000000 65535 f \n'%(len(objs)+1)+b''.join(b'%010d 00000 n \n'%v for v in at)+b'trailer<</Size %d/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n'%(len(objs)+1,x)
    open(os.path.join(folder,'drilling-template.pdf'),'wb').write(pdf)

if __name__=='__main__':
    import sys
    if '--fit' in sys.argv:
        import fit; sys.exit(fit.main(globals()))
    for d in ('print','step'): os.makedirs(os.path.join(HERE,d),exist_ok=True)
    for n,s in {**PARTS,'cover_plain':plain}.items():
        b=s.val().BoundingBox(); print(n,'solids',s.solids().size(),'valid',s.val().isValid(),'size',[round(v,1) for v in (b.xlen,b.ylen,b.zlen)],'cm3',round(s.val().Volume()/1000,1))
        if n!='cover_plain': cq.exporters.export(cq.Workplane(obj=s.val()),os.path.join(HERE,'step',n+'.step'))
        cq.exporters.export(PRINT[n](),os.path.join(HERE,'print',n+'.stl'),tolerance=0.04,angularTolerance=0.15)
    colours(os.path.join(HERE,'print','cover_with_band.3mf')); template()
