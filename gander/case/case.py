"""Case for Gander, the alarm controller, board revision A. Millimetres.

Frame: the board's lower left corner is (0, 0), its component face is z = 0, y is up and
z points at you. The base goes on the wall; the cover hooks in at the top and is held by
two M3 x 10 screws in its lower edge. The board has four
M3 x 6 screws, the two next to the antennas of nylon. The battery lies above the board,
the wires have the lower third.

Print in PETG or ASA, 0.2 mm layers, unfilled and without metal flakes: the antennas are
inside. The STL files lie as they are printed:
  base     on its back, no supports
  cover    on its face, no supports
  band     with the cover, in black
  marks    with the cover, in white: the name and the three signs
  lights   three flat guides, clear, on their sides
  spring   on its side: presses the lid switch
  pin      flat: the PAIR button's push rod
"""
import cadquery as cq, math, os
WP=cq.Workplane
X0,X1,Y0,Y1=-5.0,125.0,-43.0,112.0       # 130 x 155
W=2.0; BT=1.6; POST=5.5; BACK=1.5; FACE=2.0; R=12.0
ZI=-BT-POST; ZB=ZI-BACK                  # inside and outside of the back: -7.1, -8.6
ROOF=16.9; ZF=ROOF+FACE                  # 18.9: 27.5 deep
SPLIT=3.0
IX0,IX1,IY0,IY1=X0+W,X1-W,Y0+W,Y1-W
HOLES=[(4.0,33.4),(116.0,34.2),(4.0,48.0),(116.0,48.0)]
PACK=(24.0,96.0,69.5,108.5)              # 72 x 39 x 22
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
    f=cq.importers.importDXF(os.path.join(os.path.dirname(os.path.abspath(__file__)),'sheetsdata-mark-mono.dxf')).faces().val()
    if below: f=f.mirror('YZ')
    s=cq.Solid.extrudeLinear(f,cq.Vector(0,0,d+0.01)).rotate(cq.Vector(),cq.Vector(0,0,1),up)
    return cq.Workplane(obj=s.translate(cq.Vector(x,y,z-0.01 if below else z-d)))

# ── base ─────────────────────────────────────────────
base=rbox(X0,X1,Y0,Y1,ZB,SPLIT,R).faces('<Z').edges().chamfer(1.0)
base=base.cut(rbox(IX0,IX1,IY0,IY1,ZI,SPLIT+1,R-W))
base=base.cut(rbox(X0+1.0,X1-1.0,Y0+1.0,Y1-1.0,SPLIT-1.6,SPLIT+1,R-1.0))          # the cover's lip sits here
for x,y in HOLES: base=base.union(cyl(x,y,8.0,ZI-0.1,-BT)).cut(cyl(x,y,2.7,ZI+0.8,0))
# under the terminals, in front of their solder tails: they are pushed and pulled
for x0,x1 in ((1,17),(31,60),(62,91),(93,117.5)): base=base.union(box(x0,x1,0.8,3.6,ZI-0.1,-BT))
# the battery's corner stops and two bridges for a 16 mm strap
px0,px1,py0,py1=PACK
for x,s in ((px0-0.4,-1),(px1+0.4,1)):
    base=base.union(box(min(x,x+s*1.6),max(x,x+s*1.6),py0+0.3,py0+9,ZI-0.1,8)).union(box(min(x,x+s*1.6),max(x,x+s*1.6),py1-9,py1+0.6,ZI-0.1,8))
    b=box(min(x,x+s*4.0),max(x,x+s*4.0),py0+10.2,py1-10.2,ZI-0.1,-1.5).cut(box(min(x,x+s*4.0)-1,max(x,x+s*4.0)+1,py0+11.2,py1-11.2,ZI+0.0,-3.7)); base=base.union(b)
for a,b in ((px0-2.0,px0+8),(px1-8,px1+2.0)): base=base.union(box(a,b,py0-1.15,py0-0.15,ZI-0.1,4.0))   # keeps its weight off the board's edge
# wires: in through the back, or through the lower edge
base=base.cut(rbox(34,94,-34.5,-19.5,ZB-1,ZI+1,4.0))
TABS=(40.0,56.0,72.0,88.0); USB=24.0
for x in TABS:                            # a bridge for a cable tie behind every cable opening; the tie goes round the cable
    base=base.union(box(x-3,x+3,IY0-0.1,-35.0,ZI-0.1,0.5).cut(box(x-4,x+4,IY0,-36.2,ZI,-1.5)))
base=base.union(box(USB-3,USB+3,-39.6,-34.0,ZI-0.1,-1.0).cut(box(USB-4,USB+4,-38.4,-35.2,ZI,-3.0)))
# on the wall: two keyholes to hang it, two plain holes that lock it; none behind the battery or near an antenna
for x in (9.0,111.0): base=base.cut(box(x-3.5,x+3.5,-24.1,-19.9,ZB-1,ZI+1).edges('|Z').fillet(2.05))
KEYS=[(9.0,93.0),(111.0,93.0)]
for x,y in KEYS: base=base.cut(cyl(x,y,8.2,ZB-1,ZI+1)).cut(box(x-2.1,x+2.1,y,y+7,ZB-1,ZI+1)).cut(cyl(x,y+7,4.2,ZB-1,ZI+1))
# screws for the cover, up through its lower edge
SX=(10.0,110.0); SZ=8.0
for x in SX: base=base.union(box(x-4.6,x+4.6,IY0+2.5,IY0+12.5,ZI-0.1,12.3)).cut(ycyl(x,SZ,2.6,IY0,IY0+13))
# the PAIR button's rod through the left side
PY=41.0
base=base.cut(box(X0-1,IX0+1,PY-1.4,PY+1.4,0.35,SPLIT+1))      # open at the top: the cover closes it
# air, low at the sides
for y in range(8,29,5):
    for x in (X0-1,IX1-1): base=base.cut(box(x,x+4,y,y+2.0,-5.6,0.6).edges('|X').fillet(0.95))

base=base.cut(mark((X0+X1)/2,(Y0+Y1)/2,ZB,below=True))           # the maker's mark, in the middle of the back

# ── cover ────────────────────────────────────────────
cover=rbox(X0,X1,Y0,Y1,SPLIT,ZF,R).faces('>Z').edges().chamfer(2.0)          # 45 degrees: it is printed on this face
cover=cover.cut(rbox(IX0,IX1,IY0,IY1,SPLIT-1,ROOF,R-W).faces('>Z').edges().chamfer(1.2))
lip=ring(1.2,W,SPLIT-1.3,SPLIT+0.6)
for x in SX: lip=lip.cut(box(x-5.6,x+5.6,Y0-1,IY0+3,SPLIT-3,SPLIT))
lip=lip.cut(box(X0,IX0+1,PY-3,PY+3,SPLIT-3,SPLIT))                            # room for the button's rod
cover=cover.union(lip)
# two hooks at the top, beside the battery: they reach into pockets of the base's upper wall
for a,b in ((11.0,21.0),(99.0,109.0)):
    base=base.cut(box(a-0.4,b+0.4,IY1-0.5,IY1+1.2,-3.0,0.1))
    q=WP('YZ',origin=(a,0,0)).polyline([(107.4,ROOF+0.2),(107.4,-2.6),(110.3,-2.6),(111.0,-1.9),(111.0,-1.15),(109.6,0.25),(109.6,ROOF+0.2)]).close().extrude(b-a)
    cover=cover.union(q).union(box(a,b,109.4,IY1+0.3,SPLIT+0.8,ROOF+0.2))
# screws from below, hidden: through the cover's lower edge into the base
for x in SX:
    cover=cover.union(box(x-5.6,x+5.6,IY0-0.1,IY0+2.0,SPLIT,ROOF+0.2)).cut(ycyl(x,SZ,3.4,Y0-1,IY0+3)).cut(ycyl(x,SZ,6.4,Y0-1,Y0+2.5))
# air at the sides, low beside the terminals and high beside the battery; nothing on the face, nothing open above the battery
for y in [8.0+i*5.0 for i in range(5)]+[73.0+i*5.0 for i in range(6)]:
    for x in (X0-1,IX1-1): cover=cover.cut(box(x,x+4,y,y+2.0,5.0,12.0).edges('|X').fillet(0.95))
# cables that do not come through the wall: thin tabs in the lower edge, to break out
for x in TABS:
    cover=cover.cut(box(x-6.5,x+6.5,IY0-1.3,IY0+1,SPLIT-2,12.0))
cover=cover.cut(box(17.6,30.4,Y0-1,IY0+1,SPLIT-2,10.0).edges('|Y').edges('>Z').fillet(3.0))   # USB-C
base=base.cut(box(17.6,30.4,Y0-1,IY0+1,-4.4,SPLIT+1).edges('|Y').edges('<Z').fillet(3.0))

# the band with the lights, the name and the signs
D=0.6
LED=[(70.3,53.5),(75.4,53.5),(80.5,53.5)]
BY0,BY1=43.5,65.5
band=rbox(1.0,119.0,BY0,BY1,ZF-D,ZF,6.0)
def text(s,x,y,h,al='left',f='Helvetica Neue',k='bold'): return WP('XY',origin=(x,y,ZF-D)).text(s,h*1.38,D,combine=False,kind=k,font=f,halign=al,valign='center')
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
cover=cover.cut(rbox(1.0,119.0,BY0,BY1,ZF-D,ZF+1,6.0))
# three light guides in one block that keeps their light apart
cover=cover.union(box(LED[0][0]-2.0,LED[2][0]+2.0,53.5-2.4,53.5+2.4,1.4,ROOF+0.2))      # down to the lamps, or each guide shows its neighbour
lights=None
for x,y in LED:
    cover=cover.cut(box(x-1.4,x+1.4,y-1.1,y+1.1,0,ZF+1)).cut(box(x-1.8,x+1.8,y-1.1,y+1.1,ROOF,ZF+1))
    q=box(x-1.3,x+1.3,y-1.0,y+1.0,2.6,ZF).union(box(x-1.7,x+1.7,y-1.0,y+1.0,ROOF,ZF)); lights=q if lights is None else lights.union(q)
# the buzzer speaks through 19 holes
BZ=(38.55,30.15)
cover=cover.union(cyl(*BZ,18.0,8.0,ROOF+0.2).cut(cyl(*BZ,15.6,7.0,ROOF+0.3)))
for r,n in ((0,1),(3.0,6),(6.0,12)):
    for i in range(n):
        a=2*math.pi*i/max(n,1); cover=cover.cut(cyl(BZ[0]+r*math.cos(a),BZ[1]+r*math.sin(a),1.5,ROOF-1,ZF+1))
# the lid switch: a printed leaf spring, pushed into a pocket of the cover, presses its plunger
TX,TY=71.13,29.5; SW=8.0; TIP=5.2          # free, the tip hangs 1.8 below where the switch works
A0=TX+30.0
spring=WP('XZ',origin=(0,TY+SW/2,0)).polyline([(TX-3.0,TIP+0.6),(TX-1.0,TIP),(TX+1.0,TIP),(TX+3.0,TIP+0.6),(TX+4.0,TIP+0.9),(A0-2,8.2),(A0+1.1,8.2),(A0+1.1,ROOF-0.45),(A0+0.7,ROOF-0.05),(A0-1.0,ROOF-0.05),(A0-1.4,ROOF-0.45),(A0-1.4,10.5),(A0-2.2,10.0),(TX+4.0,TIP+2.71),(TX-3.0,TIP+2.0)]).close().extrude(SW)
pocket=box(A0-3.6,A0+3.2,TY-SW/2-2.0,TY+SW/2+2.0,10.6,ROOF+0.2).cut(box(A0-1.55,A0+1.15,TY-SW/2-0.15,TY+SW/2+0.15,10.0,ROOF))
cover=cover.union(pocket)
for y in (TY-2.5,TY+2.5): cover=cover.union(WP('XY',origin=(0,0,10.6)).polyline([(A0-1.6,y-0.5),(A0-1.2,y),(A0-1.6,y+0.5)]).close().extrude(ROOF-10.5))   # crush ribs: no play
cover=cover.cut(band).cut(marks)
# the PAIR button's rod: 0.5 mm inside the wall, flat and above the board, a collar keeps it in
pin=box(X0+0.5,-0.35,PY-1.2,PY+1.2,0.5,2.7).union(box(IX0+0.3,IX0+1.5,PY-2.7,PY+2.7,0.5,2.7))

def flip(s,ref=None):
    k=(ref or s).val().BoundingBox(); return s.rotate((0,0,0),(1,0,0),180).translate((0,0,k.zmax))
def down(s): return s.translate((0,0,-s.val().BoundingBox().zmin))
PRINT={'base':lambda:down(base),'cover':lambda:flip(cover),'band':lambda:flip(band,cover),'marks':lambda:flip(marks,cover),'lights':lambda:down(lights.rotate((0,0,0),(1,0,0),90)),'spring':lambda:down(spring.rotate((0,0,0),(1,0,0),90)),'pin':lambda:down(pin)}
PARTS={'base':base,'cover':cover,'band':band,'marks':marks,'lights':lights,'spring':spring,'pin':pin}
if __name__=='__main__':
    import sys,itertools
    for n,s in PARTS.items():
        b=s.val().BoundingBox(); print(n,'solids',s.solids().size(),'valid',s.val().isValid(),'size',[round(v,1) for v in (b.xlen,b.ylen,b.zlen)],'cm3',round(s.val().Volume()/1000,1))
        cq.exporters.export(cq.Workplane(obj=s.val()),n+'.step'); cq.exporters.export(PRINT[n](),n+'.stl',tolerance=0.04,angularTolerance=0.15)
    if '--fit' in sys.argv:
        brd=cq.importers.importStep('board.step'); solids=brd.solids().vals(); slab=max(solids,key=lambda q:q.BoundingBox().xlen*q.BoundingBox().ylen); k=slab.BoundingBox()
        brd=[q.moved(cq.Location(cq.Vector(-k.xmin,-k.ymin,-k.zmax))) for q in solids]; k=slab.moved(cq.Location(cq.Vector(-k.xmin,-k.ymin,-k.zmax))).BoundingBox(); print('board',[round(v,2) for v in (k.xmin,k.xmax,k.ymin,k.ymax,k.zmin,k.zmax)],len(brd),'solids')
        pack=box(PACK[0],PACK[1],PACK[2],PACK[3],ZI,ZI+22).val()
        for n,s in PARTS.items():
            bad=[]
            for q in brd+[pack]:
                b=q.BoundingBox(); v=s.val().intersect(q).Volume()
                if v>0.02: bad.append((round(v,2),[round(u,1) for u in (b.xmin,b.xmax,b.ymin,b.ymax,b.zmin,b.zmax)]))
            print(n,'touches',bad or 'nothing')
        for a,b in itertools.combinations(PARTS,2):
            v=PARTS[a].val().intersect(PARTS[b].val()).Volume()
            if v>0.02: print(a,'/',b,'overlap mm3',round(v,2))
