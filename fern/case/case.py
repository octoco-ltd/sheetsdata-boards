"""Case for Fern, the plant monitor, board revision B. Millimetres.

Frame: the board's lower left corner is (0, 0), its front face is z = 0, y is up and
z points at you. The soil probe is the stake. Two M2 x 10 screws from behind close it.

Print in PETG, 0.2 mm layers. The STL files lie as they are printed:
  back     on its back, no supports
  front    on its face, no supports
  plate    flat, no supports: it separates the battery from the board
  leaf     with the front, in green; or leave it out and fill the leaf with paint
  window   clear plastic, two pieces: the light sensor's window and the light guide
"""
import cadquery as cq, math, os
WP=cq.Workplane
BX,BY,BT=39.0,55.0,1.6
X0,X1,Y0,Y1=-3.5,69.5,-3.5,66.0          # outside: 73 x 69.5
ZB,ZF=-13.4,8.1                          # back and front faces: 21.5 deep
SPLIT=1.73                               # the USB port's middle
W=2.0; BACK=1.8; FRONT=1.8; R=8.0
IX0,IX1,IY0,IY1=X0+W,X1-W,Y0+W,Y1-W      # inside
ZC=ZB+BACK                               # battery's floor
ZP0,ZP1=-5.2,-4.0                        # plate
ROOF=ZF-FRONT                            # inside of the front
PX0,PX1=40.5,63.5                        # soil probe, 23 wide
PY=-1.0                                  # its soil line; 22.5 of it is inside
PZ0,PZ1=-3.9,-2.2
SC=[(3.0,52.0),(63.0,52.0)]              # closing screws
PINS=[(3.0,16.0),(35.8,3.2)]             # the board's other two holes
def box(x0,x1,y0,y1,z0,z1): return WP('XY').box(x1-x0,y1-y0,z1-z0,centered=False).translate((x0,y0,z0))
def rbox(x0,x1,y0,y1,z0,z1,r): return box(x0,x1,y0,y1,z0,z1).edges('|Z').fillet(r)
def cyl(x,y,d,z0,z1): return WP('XY',origin=(x,y,z0)).circle(d/2).extrude(z1-z0)
def ring(o,i,z0,z1): return rbox(X0+o,X1-o,Y0+o,Y1-o,z0,z1,R-o).cut(rbox(X0+i,X1-i,Y0+i,Y1-i,z0-1,z1+1,R-i))
INSIDE=rbox(IX0,IX1,IY0,IY1,ZB,ZF,R-W)
def mark(x,y,z,up=0,below=False,d=0.4):
    """The SheetsData mark, 10 mm, pressed d deep into a face at height z, in the part's own
    colour: the stroke sinks and its S stays. Turned by up degrees; mirrored where it is read
    from below. Its outline is the brand's sheetsdata-mark-mono.dxf, copied beside this file."""
    f=cq.importers.importDXF(os.path.join(os.path.dirname(os.path.abspath(__file__)),'sheetsdata-mark-mono.dxf')).faces().val()
    if below: f=f.mirror('YZ')
    s=cq.Solid.extrudeLinear(f,cq.Vector(0,0,d+0.01)).rotate(cq.Vector(),cq.Vector(0,0,1),up)
    return cq.Workplane(obj=s.translate(cq.Vector(x,y,z-0.01 if below else z-d)))

# ── back ─────────────────────────────────────────────
back=rbox(X0,X1,Y0,Y1,ZB,SPLIT,R).faces('<Z').edges().fillet(1.6)
back=back.cut(rbox(IX0,IX1,IY0,IY1,ZC,SPLIT+1,R-W))
back=back.cut(rbox(X0+1.0,X1-1.0,Y0+1.0,Y1-1.0,SPLIT-1.6,SPLIT+1,R-1.0))   # the front's lip sits here
DRAIN=(box(58,61,Y0-1,IY0+0.6,ZC,ZC+2),box(54,59,0.9,3.4,ZC,ZC+1.5))      # water finds its way out
def into(s,z0,z1): return s.intersect(rbox(IX0-0.4,IX1+0.4,IY0-0.4,IY1+0.4,z0,z1,R-W+0.4))
# the battery's pocket: a 503450 cell, 54 x 35 x 6.4
CX0,CX1,CY0,CY1=1.0,55.0,0.9,35.9
ribs=box(CX0-1.4,CX1+1.4,CY0-3.0,CY1+1.4,ZC-0.1,ZP0).cut(box(CX0,CX1,CY0,CY1,ZC-1,ZP0+1))
ribs=ribs.cut(box(CX1-1,CX1+3,24.0,34.0,ZC+1.0,ZP0+1))                      # its leads
ribs=ribs.cut(box(8,CX1-8,CY1-1,CY1+3,ZC+2.4,ZP0+1))                        # a finger's way in
back=back.union(into(ribs,ZC-0.1,ZP0))
# posts for the two screws; the first carries the board
for (x,y),top in zip(SC,(-BT,-BT)):
    back=back.union(into(cyl(x,y,7.4,ZC-0.1,top),ZC-0.1,top))
    back=back.union(into(box(x-0.8,x+0.8,y,Y1,ZC-0.1,ZP0) if y>50 else box(x,x,y,y,0,1),ZC-0.1,ZP0))
for x,y in SC:                           # the two small cuts let the recess's roof print as bridges
    back=back.cut(cyl(x,y,2.3,ZB-1,5)).cut(cyl(x,y,4.6,ZB-1,-6.0)).cut(cyl(x,y,4.6,-6.1,-5.8).intersect(box(x-1.15,x+1.15,y-3,y+3,-7,-5))).cut(box(x-1.15,x+1.15,y-1.15,y+1.15,-6,-5.6))
# where the plate stops: under its upper corners, and so that it cannot slide up
for x in (14.0,52.0): back=back.union(into(box(x-4,x+4,38.6,40.2,ZC-0.1,ZP1).union(box(x-0.8,x+0.8,40.0,47.0,ZC-0.1,ZP1)),ZC-0.1,ZP1))
back=back.union(box(IX1-3.0,IX1+0.3,8.0,20.0,ZC-0.1,ZP0))                   # and under its right edge
# openings: probe, USB-C, air
PSLOT=box(PX0-0.2,PX1+0.2,Y0-1,IY0+0.6,PZ0-0.15,SPLIT+5)
back=back.cut(PSLOT)
UX=16.5; USB=rbox(UX-7.0,UX+7.0,-1,1,-2.05,5.55,2.0) if False else box(UX-7.0,UX+7.0,Y0-1,-1.25,-2.05,5.55).edges('|Y').fillet(2.4)
UIN=box(UX-4.85,UX+4.85,Y0-1,1.0,SPLIT-1.95,SPLIT+1.95).edges('|Y').fillet(1.6)
ULIP=box(UX-8.2,UX+8.2,IY0-0.5,-0.25,ZP0-0.1,ROOF+0.1)                      # a thin wall around the port
back=back.union(ULIP.intersect(box(-9,99,-9,99,ZP0-0.1,SPLIT))).cut(USB).cut(UIN)
VENT=None
for y in (1.0,3.9,6.8):
    q=box(X0-1,IX0+2.0,y-0.75,y+0.75,-3.6,5.4).edges('|X').fillet(0.7); VENT=q if VENT is None else VENT.union(q)
for x in (3.4,6.4): VENT=VENT.union(box(x-0.75,x+0.75,Y0-1,IY0+0.6,-3.6,5.4).edges('|Y').fillet(0.7))
back=back.cut(VENT)
back=back.cut(box(-0.35,BX+0.35,-0.35,BY+0.35,-1.95,SPLIT+1))             # room for the board's square corners
for q in DRAIN: back=back.cut(q)
HOOK=(26.0,36.0)                         # the front's hook, at the lower edge, above the board
back=back.union(box(HOOK[0]-1.0,HOOK[1]+1.0,Y0+0.5,IY0,-1.0,SPLIT)).cut(box(HOOK[0]-0.3,HOOK[1]+0.3,Y0+0.9,IY0+0.5,-0.9,0.75))

back=back.cut(mark((X0+X1)/2,(Y0+Y1)/2,ZB,below=True))           # the maker's mark, in the middle of the back

# ── plate ────────────────────────────────────────────
plate=rbox(IX0+0.25,IX1-0.25,IY0+0.25,38.4,ZP0,ZP1,1.0).intersect(rbox(IX0+0.25,IX1-0.25,IY0+0.25,IY1-0.25,ZP0,ZP1,R-W-0.25))
plate=plate.cut(rbox(55.6,61.6,24.4,34.6,ZP0-1,ZP1+1,1.0))                  # the battery's leads come up here
plate=plate.cut(cyl(28.0,28.0,16.0,ZP0-1,ZP1-0.6)) if False else plate
for x,y in PINS: plate=plate.union(cyl(x,y,5.0,ZP1-0.1,-BT)).union(cyl(x,y,1.8,-BT-0.1,-0.3))
for x,y in ((37.0,26.4),(20.0,34.0)): plate=plate.union(cyl(x,y,3.6,ZP1-0.1,-BT))
# Holds the probe by its two notches. Measured on DFRobot's photo with a ruler: they open
# 16.2 to 24.0 from the probe's top edge and are 1.75 deep. The ribs take a notch 0.5
# further down or 1.5 nearer, and a probe 22.3 to 23.2 wide. Print the plate first and try yours.
NC=PY+22.5-20.1
def rib(e,s): return WP('XY',origin=(0,0,ZP1-0.1)).polyline([(e-s*1.0,NC-2.4),(e,NC-2.4),(e+s*0.75,NC-2.4),(e+s*1.35,NC-1.8),(e+s*1.35,NC+1.95),(e,NC+3.3),(e-s*1.0,NC+3.3)]).close().extrude(PZ1+0.1-ZP1+0.1)
keep=rib(PX0,1).union(rib(PX1,-1))
keep=keep.union(box(PX0+0.5,PX0+5,PY+22.75,PY+25.15,ZP1-0.1,PZ1+0.2)).union(box(PX1-5,PX1-0.5,PY+22.75,PY+25.15,ZP1-0.1,PZ1+0.2))
plate=plate.union(keep)
# the air sensor's corner, closed off behind the board as well
AX,AY=9.35,9.25
def corner(z0,z1,t=1.0): return box(AX-t/2,AX+t/2,IY0-0.4,AY+t/2,z0,z1).union(box(IX0-0.4,AX+t/2,AY-t/2,AY+t/2,z0,z1))
plate=plate.union(corner(ZP1-0.1,-BT-0.1).intersect(rbox(IX0+0.25,IX1-0.25,IY0+0.25,IY1-0.25,ZP1-0.1,0,R-W-0.25)))
plate=plate.cut(box(UX-8.5,UX+8.5,-9,0.05,-9,9)).intersect(rbox(IX0+0.25,IX1-0.25,IY0+0.25,IY1-0.25,-9,9,R-W-0.25))

# ── front ────────────────────────────────────────────
front=rbox(X0,X1,Y0,Y1,SPLIT,ZF,R).faces('>Z').edges().fillet(1.7)
front=front.cut(rbox(IX0,IX1,IY0,IY1,SPLIT-1,ROOF,R-W))
lip=ring(1.15,W,SPLIT-1.45,SPLIT+0.6)
front=front.union(lip.cut(box(UX-8.4,UX+8.4,-9,1,-9,SPLIT)).cut(box(PX0-0.6,PX1+0.6,-9,1,-9,SPLIT)).cut(box(HOOK[0]-1.3,HOOK[1]+1.3,-9,1,-9,SPLIT)).cut(box(-9,8.1,-9,7.8,-9,SPLIT)))
def intof(s): return s.intersect(rbox(IX0-0.4,IX1+0.4,IY0-0.4,IY1+0.4,-9,ROOF+0.3,R-W+0.4))
for x,y in SC:
    bottom=0.1 if x<20 else -BT+0.15
    front=front.union(cyl(x,y,4.7,bottom,ROOF+0.2)).union(intof(box(x-0.7,x+0.7,y,Y1,ZP1+5.6,ROOF+0.2))).union(intof(box(X0,x,y-0.7,y+0.7,1.6,ROOF+0.2)) if x<20 else cyl(x,y,6.6,1.8,ROOF+0.2))
    front=front.cut(cyl(x,y,1.65,bottom-1,5.6))
for x,y in PINS: front=front.union(cyl(x,y,4.6,0.15,ROOF+0.2)).cut(cyl(x,y,2.3,-1,0.8))
front=front.union(intof(corner(0.2,ROOF+0.2)).cut(box(AX-2,AX+2,-9,-0.2,-1,SPLIT)))
front=front.union(ULIP.intersect(box(-9,99,-9,99,SPLIT,ROOF+0.1)))
# presses the probe on the plate: a tongue in its slot and two thin ribs at its edges
front=front.union(box(PX0,PX1,Y0+0.0,IY0+0.2,PZ1+0.1,SPLIT+0.3).intersect(rbox(X0,X1,Y0,Y1,-9,9,R)))
for x0,x1 in ((PX0+0.1,PX0+1.2),(PX1-1.2,PX1-0.1)): front=front.union(box(x0,x1,6.0,13.0,PZ1+0.1,ROOF+0.2))
front=front.cut(box(-0.35,BX+0.35,-0.35,0.6,-1.95,0.1)).cut(USB).cut(UIN).cut(VENT)
# hook at the lower edge
hk=WP('YZ',origin=(HOOK[0],0,0)).polyline([(-2.3,-0.15),(-1.35,0.8),(-1.35,ROOF+0.1),(1.0,ROOF+0.1),(1.0,0.25),(-0.45,0.25),(-0.45,0.0),(-0.95,-0.5),(-2.3,-0.5)]).close().extrude(HOOK[1]-HOOK[0])
front=front.union(hk).union(box(HOOK[0],HOOK[1],IY0-0.4,-1.0,SPLIT,ROOF+0.1))
# the button: a tongue in the front that bends, with a post down to the switch
BXY=(6.2,37.6); SW=(8.0,37.6); BW=7.0; BL=13.0; G=0.6   # in line with the window; the post is over the switch
def tab(w,z0,z1,l=BL): return box(BXY[0]-w/2,BXY[0]+w/2,BXY[1],BXY[1]+l,z0,z1).union(cyl(*BXY,w,z0,z1))
slit=tab(BW+2*G,ROOF-1,ZF+1,BL-1.5).cut(tab(BW,ROOF-2,ZF+2,BL+2))
for u in (-1,1): slit=slit.union(cyl(BXY[0]+u*(BW/2+G/2),BXY[1]+BL-1.5,1.0,ROOF-1,ZF+1))
front=front.cut(slit).cut(box(BXY[0]-BW/2-G,BXY[0]+BW/2+G,BXY[1]+5.2,BXY[1]+BL-1.5,ROOF-1,ZF-0.95))
front=front.union(cyl(*SW,2.6,2.5+0.25,ROOF+0.2))
front=front.cut(WP('XY',origin=(BXY[0],BXY[1],ZF+4.6)).sphere(5.15,direct=(1,0,0)))        # a hollow for the finger
# light guide and window
LED=(14.5,37.6); LX=(6.2,25.95)
front=front.union(cyl(*LED,4.4,2.2,ROOF+0.2)).cut(cyl(*LED,2.7,1.2,ZF-0.8)).cut(cyl(*LED,3.3,ZF-0.8,ZF+1))
def cone(r0,r1,z0,z1): return WP('XY',origin=(LX[0],LX[1],z0)).circle(r0).workplane(offset=z1-z0).circle(r1).loft()
front=front.cut(cone(4.95,5.65,ZF-1.0,ZF)).cut(cone(5.2,4.95,ROOF-0.01,ZF-0.99))
front=front.union(cyl(*LX,12.2,4.2,ROOF+0.2).cut(cyl(*LX,10.4,3,ROOF+1)).intersect(box(IX0-0.3,99,-9,99,0,9)))
window=cone(4.83,5.53,ZF-1.0,ZF).union(cyl(*LED,3.15,ZF-0.8,ZF)).union(cyl(*LED,2.55,1.0,ZF-0.7))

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
    l=4.0+11.5*k*(1-0.35*i/(N-1)); w=2.0+1.9*k
    for s in (1,-1):          # the inside of the bend has less room: a little smaller there
        f=1.0 if s>0 else 0.86; d=a+s*math.radians((60 if s>0 else 66)-12*i/(N-1)); st=0.0
        parts.append(leaflet((q[0]+math.cos(d)*st,q[1]+math.sin(d)*st),d,l*f,w*f*(1 if s>0 else 0.86)))
parts.append(leaflet(bez(STEM,0.99)[0],math.atan2(bez(STEM,1)[1][1],bez(STEM,1)[1][0]),5.0,2.2))
leaf=parts[0]
for q in parts[1:]: leaf=leaf.union(q)
word=WP('XY',origin=(2.0,6.4,ZF-D)).text('Fern',8.2,D+0.01,combine=False,kind='bold',halign='left',valign='center')
for q in word.solids().vals(): leaf=leaf.union(cq.Workplane(obj=q))
leaf=leaf.cut(box(-9,99,-9,99,ZF,ZF+1))
front=front.cut(leaf)

def flip(s,ref=None):
    k=(ref or s).val().BoundingBox(); return s.rotate((0,0,0),(1,0,0),180).translate((0,0,k.zmax))
def down(s): return s.translate((0,0,-s.val().BoundingBox().zmin))
PRINT={'back':lambda:down(back),'plate':lambda:down(plate),'front':lambda:flip(front),'leaf':lambda:flip(leaf,front),'window':lambda:flip(window)}
COL={'back':(.36,.47,.36),'plate':(.83,.84,.80),'front':(.95,.94,.90),'leaf':(.20,.42,.24),'window':(.86,.95,.95)}
if __name__=='__main__':
    import sys
    P={'back':back,'plate':plate,'front':front,'leaf':leaf,'window':window}
    for n,s in P.items():
        b=s.val().BoundingBox(); print(n,'solids',s.solids().size(),'valid',s.val().isValid(),'size',[round(v,1) for v in (b.xlen,b.ylen,b.zlen)],'cm3',round(s.val().Volume()/1000,1))
        a=cq.Assembly(name=n); a.add(s,name=n+'_part',color=cq.Color(*COL[n])); a.export(n+'.step')
        cq.exporters.export(PRINT[n](),n+'.stl',tolerance=0.04,angularTolerance=0.15)
    if '--fit' in sys.argv:
        brd=cq.importers.importStep('board.step'); bb=brd.val().BoundingBox(); print('board z',round(bb.zmin,2),round(bb.zmax,2),'x',round(bb.xmin,1),'y',round(bb.ymin,1))
        brd=brd.translate((-bb.xmin,-bb.ymin,-1.6-bb.zmin))
        for n,s in P.items():
            bad=[]
            for q in brd.solids().vals():
                k=q.BoundingBox()
                try: v=s.val().intersect(q).Volume()
                except Exception: v=-1
                if abs(v)>0.02: bad.append((round(v,2),[round(u,1) for u in (k.xmin,k.xmax,k.ymin,k.ymax,k.zmin,k.zmax)]))
            print(n,'touches',bad or 'nothing')
        import itertools
        for a,b in itertools.combinations(P,2):
            v=P[a].val().intersect(P[b].val()).Volume()
            if v>0.02: print(a,'/',b,'overlap mm3',round(v,2))
