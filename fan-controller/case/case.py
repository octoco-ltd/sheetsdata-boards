"""DIN-rail case for the 24 V fan controller, revision B. Millimetres.

Frame: the board's lower left corner is (0, 0), z = 0 is the case's underside.

Print in ASA or ABS (PETG softens beside the hot parts; a V-0 grade if the cabinet
needs one), 0.2 mm layers. The STL files lie as they are printed:
  base    on its floor, no supports
  lid     on its roof, supports under the two low shelves
  labels  with the lid, in white; or leave them out and fill the lettering with paint
  clip    on its flat face, supports under the lips of the two hooks only
  lights  on their heads, in clear plastic; a drop of glue holds them in the lid
Screws: four M3 x 16 from below, through base and board into the lid; three M3 x 10
countersunk hold the clip. They cut their own thread. A thin skin in each of the four
recesses is pushed through by the screw.
On the rail (35 mm, 1 mm thick): the sensor's end down, so it meets the cool air
first, and 10 mm free on both long sides. The latch at that end releases with a
screwdriver.
In the closed case keep the 5 V output to 1 A at up to 40 degrees around it: calculated,
not measured. The full 2 A needs the open board or forced air.
"""
import cadquery as cq, os
BX,BY,BT=76.0,56.0,1.6           # board
GAP,WALL=0.8,2.2                 # around the board; walls
FLOOR,STAND=2.4,6.0              # floor; room for trimmed leads
ZB=FLOOR+STAND; ZT=ZB+BT         # board's underside and top
SPLIT=ZT+0.4
LOW=ZT+11.2                      # inside height over the terminals (10.0)
HIGH=ZT+23.6                     # over the tall parts (C3: 20 +2.0)
ROOF=2.0; R=4.0
X0,X1,Y0,Y1=-GAP-WALL,BX+GAP+WALL,-GAP-WALL,BY+GAP+WALL
XC,YC=(X0+X1)/2,(Y0+Y1)/2
HOLES=[(4,52),(72,52),(4,4),(25,4)]
WP=cq.Workplane
def box(x0,x1,y0,y1,z0,z1): return WP('XY').box(x1-x0,y1-y0,z1-z0,centered=False).translate((x0,y0,z0))
def rbox(x0,x1,y0,y1,z0,z1,r): return box(x0,x1,y0,y1,z0,z1).edges('|Z').fillet(r)
def cyl(x,y,d,z0,z1): return WP('XY',origin=(x,y,z0)).circle(d/2).extrude(z1-z0)
def slots(x0,n,p,w,y0,y1,z0,z1):
    s=None
    for i in range(n):
        q=box(x0+i*p,x0+i*p+w,y0,y1,z0,z1).edges('|Z').fillet(w/2-0.01); s=q if s is None else s.union(q)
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
base=rbox(X0,X1,Y0,Y1,0,SPLIT,R).faces('<Z').edges().chamfer(0.8)
base=base.cut(rbox(X0+WALL,X1-WALL,Y0+WALL,Y1-WALL,FLOOR,SPLIT+1,R-WALL))
# a lip outside, so the lid seats and light does not shine through the joint
base=base.cut(rbox(X0+WALL/2,X1-WALL/2,Y0+WALL/2,Y1-WALL/2,SPLIT-1.6,SPLIT+1,R-WALL/2))
for x,y in HOLES:
    base=base.union(cyl(x,y,8.4,FLOOR-0.1,ZB))
base=base.intersect(rbox(X0,X1,Y0,Y1,0,SPLIT,R))
CLIP=[(33.5,18),(33.5,45),(26,36.5)]   # the clip's screws
for x,y in CLIP: base=base.union(cyl(x,y,6.6,FLOOR-0.1,FLOOR+3.6)).cut(cyl(x,y,2.6,0.0,FLOOR+3.6))
for x,y in HOLES: base=base.cut(cyl(x,y,3.4,3.2,ZB+1)).cut(cyl(x,y,6.2,-1,3.0))
# air in: low slots in both long sides and at the ends
for i in range(9):
    x=14+i*6.2
    for y in (Y0-1,Y1-WALL-1): base=base.cut(box(x,x+2.4,y,y+WALL+2,FLOOR+1.2,SPLIT-2.6))
for i in range(3):
    base=base.cut(box(X1-WALL-1,X1+1,1.4+i*3.2,1.4+i*3.2+1.8,FLOOR+1.2,SPLIT-2.6))

for i in range(10): base=base.cut(box(X1-WALL-1,X1+1,14.2+i*3.2,14.2+i*3.2+1.8,FLOOR+1.2,SPLIT-2.6))
base=base.union(box(56.0,57.2,Y0+0.6,12.6,FLOOR-0.1,ZB-0.4))
# ── lid ──────────────────────────────────────────────
XL=13.0; XR=65.2; YR=35.4     # inner faces of the steps: low over J1, J3, D6 and over J2
def shell(o):                 # o: 0 outside, WALL inside
    r=max(R-o,1.2); z=ROOF if o==0 else 0
    s=rbox(X0+o,X1-o,Y0+o,Y1-o,SPLIT-(0 if o==0 else 5),HIGH+z,r)
    cut=box(X0-1,XL-(WALL-o),Y0-1,Y1+1,LOW+z,HIGH+9)
    cut=cut.union(box(XR+(WALL-o),X1+1,YR+0.0+(WALL-o)*0-(0 if o==0 else 0),Y1+1,LOW+z,HIGH+9))
    return s.cut(cut)
lid=shell(0)
lid=lid.faces('>Z').edges().chamfer(1.4)
inner=shell(WALL)
# right step: keep a wall between the high part and the terminal's shelf
inner=inner.cut(box(XR,X1+1,YR-WALL,Y1+1,LOW,HIGH+9))
lid=lid.cut(inner)
# the lip that sits in the base
lip=rbox(X0+WALL/2+0.15,X1-WALL/2-0.15,Y0+WALL/2+0.15,Y1-WALL/2-0.15,SPLIT-1.5,SPLIT+0.6,R-WALL/2-0.15).cut(rbox(X0+WALL,X1-WALL,Y0+WALL,Y1-WALL,SPLIT-3,SPLIT+2,R-WALL))
lid=lid.union(lip)
# posts that hold the board down
for x,y in HOLES:
    top=LOW if (x<XL or (x>XR and y>YR)) else HIGH
    lid=lid.union(cyl(x,y,7.0,ZT,top+0.3)).cut(cyl(x,y,2.6,ZT-1,ZT+10.4))
    # ribs to the nearest wall
    lid=lid.union(box(x-0.8,x+0.8,(Y0+0.6) if y<28 else y,y if y<28 else (Y1-0.6),ZT+2,top+0.3))
    lid=lid.cut(cyl(x,y,2.6,ZT-1,ZT+10.4))
# terminals: wires from the side, screws from above
for y0,y1,x0,x1 in ((36.0,47.0,X0-1,1.2),(14.0,25.0,X0-1,1.2),(37.0,48.0,74.8,X1+1)):
    lid=lid.cut(box(x0,x1,y0,y1,SPLIT-2,ZT+10.4))
SCREWS=[(4.85,44),(4.85,39),(4.85,22),(4.85,17),(71.0,40),(71.0,45)]
for x,y in SCREWS: lid=lid.cut(cyl(x,y,4.6,LOW-1,HIGH+5)).cut(WP('XY',origin=(x,y,LOW+ROOF-0.8)).circle(2.3).workplane(offset=0.85).circle(3.1).loft())
# trimmer: a guide for the screwdriver
TX,TY=46.03+0.95,3.03-1.14
lid=lid.union(cyl(TX,TY+0.6,6.4,ZT+12.2,HIGH+0.2).intersect(box(X0+1,X1-1,Y0+1,Y1-1,0,99))).cut(cyl(TX,TY,3.4,ZT+11,HIGH+9))
# lights
LED=((10.0,7.0,LOW),(55.0,47.0,HIGH)); lights=None
for x,y,z in LED:             # clear guides, 3 mm, pushed in from above
    lid=lid.union(cyl(x,y,5.6,z-5,z+0.2).intersect(box(X0+1,X1-1,Y0+1,Y1-1,0,99))).cut(cyl(x,y,3.1,ZT,z+9)).cut(cyl(x,y,4.3,z+ROOF-0.8,z+9))
    q=cyl(x,y,2.95,ZT+1.7,z+ROOF).union(cyl(x,y,4.15,z+ROOF-0.8,z+ROOF)); lights=q if lights is None else lights.union(q)
# the sensor's chamber: a wall through the board's slot, one across the arm
fin=box(57.6,X1-WALL-0.3,10.5,11.5,FLOOR+0.3,SPLIT+0.3).union(box(57.6,X1-WALL+0.2,10.5,11.5,SPLIT,HIGH+0.3)).union(box(56.0,57.8,10.5,11.5,ZT+0.8,HIGH+0.3))
cross=box(56.0,57.2,Y0+0.6,11.5,ZT+0.8,HIGH+0.3)
lid=lid.union(fin).union(cross)
for i in range(3):
    lid=lid.cut(box(X1-WALL-1,X1+1,1.4+i*3.2,1.4+i*3.2+1.8,SPLIT+1.6,HIGH-3))
for i in range(4):
    lid=lid.cut(box(59.4+i*4.1,59.4+i*4.1+2.0,Y0-1,Y0+WALL+0.6,SPLIT+1.6,HIGH-3))
# air out: the roof above regulator, diodes and inductor, and high in both long sides
lid=lid.cut(slots(19.2,8,4.4,2.0,20.5,44.5,HIGH-1,HIGH+9))
for i in range(9):
    x=17.2+i*4.4
    lid=lid.cut(box(x,x+2.0,Y1-WALL-1,Y1+1,HIGH-9,HIGH-3))
for i in range(6): lid=lid.cut(box(X1-WALL-1,X1+1,14.2+i*3.2,14.2+i*3.2+1.8,SPLIT+1.6,HIGH-3))
for i in range(10): lid=lid.cut(box(XL-WALL-1,XL+1,8.0+i*4.4,10.0+i*4.4,LOW+ROOF+1,HIGH-3))
for i in range(4): lid=lid.cut(box(14.5+i*4.4,16.5+i*4.4,Y1-WALL-1,Y1+1,ZT+2,ZT+9))
# words: 0.6 deep in the lid, and as a part of their own to print in white
# The rail runs along y and the sensor's end hangs down, so "up" for a reader is -x.
L,M,B='left','center','bold'
T=[('24 V IN',-0.1,41.5,2.6,LOW,M),('+',9.3,44,3.6,LOW,M),('–',9.3,39,3.6,LOW,M),('FAN',-0.1,19.5,2.6,LOW,M),('+',9.3,22,3.6,LOW,M),('–',9.3,17,3.6,LOW,M),
   ('FAN ON',5.0,7.0,2.4,LOW,M),('+',75.6,40,3.6,LOW,M),('–',75.6,45,3.6,LOW,M),('5 V',70.4,53.0,2.8,LOW,M),('OUT',75.0,53.0,2.8,LOW,M),
   ('FAN CONTROLLER',16.0,28.0,3.9,HIGH,M),('POWER',59.6,47.0,2.6,HIGH,M),('SET °C',TX,5.0,2.8,HIGH,L),('SENSOR',74.0,10.0,2.6,HIGH,M)]
words=None
for s,x,y,h,z,al in T:
    w=WP('XY',origin=(x,y,z+ROOF-0.6)).text(s,h*1.38,0.6,combine=False,kind=B,halign=al,valign=M).rotate((x,y,0),(x,y,1),90)
    for q in w.solids().vals(): words=cq.Workplane(obj=q) if words is None else words.add(cq.Workplane(obj=q))
labels=cq.Workplane(obj=cq.Compound.makeCompound(words.solids().vals()))
lid=lid.cut(labels)
lid=lid.cut(mark(61.6,13.2,HIGH+ROOF,up=90))   # the maker's mark, read like the words

# ── clip for a 35 mm rail; the rail runs along y ─────
P=5.0; XR0=XC-17.5; XR1=XC+17.5   # rail's edges; flange 1.0 thick touches z = -P
CX0,CX1,CY0,CY1=XR0-5.2,X1+6.0,Y0+0.8,Y1-0.8
CM=(CY0+CY1)/2
clip=rbox(CX0,XR1+2.2,CY0,CY1,-P,0,2.5)
win=box(XR1-16.5,XR1+9,CY0+4.0,CY1-4.0,-P-1,1)          # the latch moves in here
clip=clip.cut(win).cut(box(CX0-1,29.5,CY0-1,9.5,-P-1,1))
tongue=box(XR1-15.0,CX1,CM-5.5,CM+5.5,-P,0).edges('|Z').fillet(1.0)
beams=None
for x in (XR1-13.6,XR1-3.2):                             # two pairs of springs, 1.0 thick
    q=box(x,x+1.0,CY0+3.5,CY1-3.5,-P+0.4,0); beams=q if beams is None else beams.union(q)
clip=clip.union(tongue).union(beams)
def hook(edge,s,y0,y1):   # s: +1 the right edge, -1 the left; 1.4 grip under the flange
    e=edge+s*0.25; pts=[(e,-P+0.01),(e,-P-1.35),(e-s*1.5,-P-1.35),(e-s*1.5,-P-1.9),(e+s*0.9,-P-4.6),(e+s*4.0,-P-4.6),(e+s*4.0,-P+0.01)]
    return WP('XZ',origin=(0,y1,0)).polyline(pts).close().extrude(y1-y0)
clip=clip.union(hook(XR0,-1,12.0,CY1-2.5)).union(hook(XR1,1,CM-5.5,CM+5.5))
clip=clip.cut(box(CX1-3.6,CX1-1.8,CM-3,CM+3,-P-1,1))      # a screwdriver pulls the latch here
for x,y in CLIP: clip=clip.cut(cyl(x,y,3.4,-P-9,1)).cut(WP('XY',origin=(x,y,-P-0.01)).circle(3.2).workplane(offset=1.9).circle(1.7).loft())
rail=box(XR0,XR1,-30,86,-P-1,-P).cut(box(XC-12.5,XC+12.5,-31,87,-P-2,-P+1)).union(box(XC-13.5,XC+13.5,-30,86,-P-7.5,-P-6.5)).union(box(XC-13.5,XC-12.5,-30,86,-P-7.5,-P)).union(box(XC+12.5,XC+13.5,-30,86,-P-7.5,-P))

def bed(s,ref=None):            # as it is printed: turned over, lowest point on z = 0
    k=(ref or s).val().BoundingBox(); return s.rotate((0,0,0),(1,0,0),180).translate((0,0,k.zmax))
def bedlights():
    q=[bed(cq.Workplane(obj=v)) for v in lights.solids().vals()]; return q[0].union(q[1])
PRINT={'base':lambda:base,'lid':lambda:bed(lid),'labels':lambda:bed(labels,lid),'clip':lambda:bed(clip),'lights':bedlights}

if __name__=='__main__':
    import sys
    C=cq.Color; col={'base':(.02,.42,.30),'lid':(.17,.18,.19),'clip':(.02,.42,.30),'rail':(.72,.73,.74),'labels':(.95,.96,.95),'lights':(.75,.95,.86)}
    for n,s in (('base',base),('lid',lid),('clip',clip),('labels',labels),('lights',lights),('rail',rail)):
        b=s.val().BoundingBox(); print(n,'solids',s.solids().size(),'valid',s.val().isValid(),'size',[round(v,1) for v in (b.xlen,b.ylen,b.zlen)],'volume cm3',round(s.val().Volume()/1000,1))
        a=cq.Assembly(name=n); a.add(s,name=n+'_part',color=C(*col[n])); a.export(n+'.step')
        if n!='rail': cq.exporters.export(PRINT[n](),n+'.stl',tolerance=0.05,angularTolerance=0.2)
    if '--fit' in sys.argv:
        brd=cq.importers.importStep('fan-controller-rev-b-board.step').translate((-80,116,ZB))
        low=[q for q in brd.solids().vals()]
        for n,s in (('base',base),('lid',lid),('lights',lights)):
            bad=[]
            for q in low:
                k=q.BoundingBox(); v=s.val().intersect(q).Volume()
                if v>0.05: bad.append((round(v,2),[round(u,1) for u in (k.xmin,k.xmax,k.ymin,k.ymax,k.zmin,k.zmax)]))
            print(n,'touches',bad or 'nothing')
        for a,b,n in ((base,lid,'base/lid'),(base,clip,'base/clip'),(lid,lights,'lid/lights'),(clip,rail,'clip/rail')): print(n,'overlap mm3',round(a.val().intersect(b.val()).Volume(),2))
