"""Checks for Fern's case; run them with: python case.py --fit
Needs cadquery, trimesh, manifold3d, scipy and rtree. A line that ends in FAIL means a part won't fit or an opening shows."""
import numpy as np, trimesh, manifold3d as m3, cadquery as cq, os, tempfile, math, re
from OCP.BRepTools import BRepTools
LOOSE=[]
EPS=0.02                                 # mm3: less than this is rounding of the meshes
def mesh(s,tol=0.01,ang=0.1):
    BRepTools.Clean_s(s.val().wrapped)   # parts share faces: each gets a mesh of its own
    f=tempfile.mktemp(suffix='.stl'); cq.exporters.export(s,f,tolerance=tol,angularTolerance=ang); m=trimesh.load(f,force='mesh'); os.unlink(f); return m
def solid(s):
    m=mesh(s); r=m3.Manifold(m3.Mesh(np.asarray(m.vertices,np.float32),np.asarray(m.faces,np.uint32)))
    if r.status()!=m3.Error.NoError: raise SystemExit('a mesh is not closed')
    return r
def solids(s): return m3.Manifold.batch_boolean([solid(cq.Workplane(obj=q)) for q in s.solids().vals()],m3.OpType.Add)
def box(x0,x1,y0,y1,z0,z1): return m3.Manifold.cube([x1-x0,y1-y0,z1-z0]).translate([x0,y0,z0])
def move(m,dx=0,dy=0,dz=0): return m.translate([dx,dy,dz])
def tilt(m,deg,dy,dz,py=-2.0,pz=0.0):    # the front: its top swings towards you
    c,s=math.cos(math.radians(deg)),math.sin(math.radians(deg))
    return m.transform(np.array([[1,0,0,0],[0,c,-s,py+dy-c*py+s*pz],[0,s,c,pz+dz-s*py-c*pz]]))

# The printed layers, each cut in its middle, 0.2 mm apart, as the part lies on the printer's bed
def sheets(m):
    b=m.bounding_box(); return [m.slice(b[2]+.2*i+.1) for i in range(round((b[5]-b[2])/.2))]
def grow(c,d): return c.offset(d,m3.JoinType.Round,2.0,64)
def wide(c,w): return grow(grow(c,-w/2),w/2)                # what is left without everything narrower than w
def joints(m):
    """1. Every skin of up to three layers, with nothing above and below it: the ring of 1 mm round it where the part goes on,
    and how much of that ring lacks one of the skin's layers. There the skin would hang on nothing.
    2. The pieces the part falls into without the joints from layer to layer that are narrower than 0.8 mm.
    3. Walls narrower than 0.45 mm, one printed line."""
    L=sheets(m); none=m3.CrossSection(); at=lambda i:L[i] if 0<=i<len(L) else none; skins=[]; up=[]; ids=[]
    for a in range(len(L)):
        c=L[a]
        for b in range(a,min(a+3,len(L))):
            c=c^L[b]
            for k in wide(c-at(a-1)-at(b+1),1.0).decompose():
                rim=(grow(k,1.0)-grow(k,.01))^(at(a-1)+at(b+1))
                if k.area()>2 and rim.area()>.1: skins.append((f'layers {a+1} to {b+1}',k.area(),rim.area(),wide(rim-c,.04).area()))
    for l in L:
        d=[k for k in wide(l,.4).decompose() if k.area()>.5]; ids.append(range(len(up),len(up)+len(d))); up+=d
    top=list(range(len(up)))
    def root(i):
        while top[i]!=i: i=top[i]
        return i
    for x,y in zip(ids,ids[1:]):
        for i in x:
            for j in y:
                if wide(up[i]^up[j],.8).area()>.3: top[root(i)]=root(j)
    thin=[k.area() for l in L for k in (l-grow(wide(l,.45),.02)).decompose() if k.area()>.05]
    return skins,len({root(i) for i in range(len(up))}),thin

# What goes in, as large as it may be
def probe(dy=0.0,thick=1.6):
    """DFRobot SEN0193 from its photo with a ruler: outline, socket, timer, and its lowest small parts. The lowest of all is a
    diode, 0.9 to 1.1 high: on the photo it ends 22.5 to 23.1 from the top edge, here 23.4 and 1.2 high."""
    t=21.5; x0,x1=40.5,63.5; zb=-3.2; n=1.75
    pts=[(x0,t-.6),(x0,t-16.2),(x0+n,t-18),(x0+n,t-22.1),(x0,t-24),(x0,t-86.8),(52,t-98),(x1,t-86.8),(x1,t-24),(x1-n,t-22.1),(x1-n,t-18),(x1,t-16.2),(x1,t-.6),(x1-.6,t),(x0+.6,t)]
    b=solid(cq.Workplane('XY',origin=(0,0,zb)).polyline(pts).close().extrude(thick)); f=zb+thick
    for a in ((50.9,61.0,t-8.4,t-.4,f,f+5.6),(49.2,53.4,t-17.5,t-12.2,f,f+1.8),(45.4,48.6,t-5,t-1.5,f,f+1.2),(43.0,59.5,t-22.5,t-16,f,f+.9),(43.3,50.2,t-14.8,t-5.8,f,f+.9),(51.4,54.3,t-23.4,t-19,f,f+1.2)): b=b+box(*a)
    return move(b,dy=dy)
PACK=box(1.0,54.2,1.2,35.8,-12.2,-6.7)   # 53.2 x 34.6 x 5.5
PLUGS=box(34.8,42.2,15.9,22.1,0.9,5.0)+box(39.1,54.0,30.0,38.0,-0.1,2.9)      # the battery's plug, and the black socket of the probe's cable with its first bit of wire
# the probe's own cable, 300 mm of three wires 1.3 thick, folded up: 12 mm3 a millimetre with the air between the wires, in the room
# at the right; and the white plug on the probe with the bend above it
COIL=box(51.0,65.5,40.5,61.0,-3.7,5.7); WHITE=box(51.4,60.5,21.2,28.5,-1.4,4.2)
BEAD=m3.Manifold.cylinder(7,1.25,1.25,24).rotate([-90,0,0]).translate([43.8,26.5,-6.6+1.25])      # the thermistor on the battery, 2.5 thick
PINS3=box(34.6,35.4,31.0,37.0,-3.2,-1.6)+box(37.2,38.0,24.5,27.9,-3.2,-1.6)                        # solder behind the board
USB=box(-30,-1.9,32.1-6.175,32.1+6.175,1.73-3.25,1.73+3.25)+box(-2,3,32.1-4.2,32.1+4.2,1.73-1.25,1.73+1.25)   # the largest plug the USB-C standard allows
# The front's way: tilt, up, out. Free all along; to open it, go back
WAY=[(0,0,0),(.5,.2,.2),(1,.2,.25),(2,.3,.25),(3,.4,.3),(4,.5,.35),(5,.65,.45),(6,.85,.7),(8,1.2,1.2),(10,1.4,1.6),(12,1.4,2.0),(16,1.4,3.0),(20,1.2,4.5),(24,.8,8),(24,.8,40)]

def main(P,guide,bare,noses):
    bad=[]
    def say(t,ok,v=''): print(('ok    ' if ok else 'FAIL  ')+t,v); bad.append(t) if not ok else None
    M={n:mesh(s) for n,s in P.items()}; A={}
    for n,s in P.items():
        say(f'{n}: valid and closed',s.val().isValid() and M[n].is_watertight); A[n]=solids(s)
    b=cq.importers.importStep('board.step'); b=b.translate((0,0,-1.6))   # its origin is the board's lower left corner, on its back
    board=solids(b); A['light guide']=solids(guide); A['probe']=probe(); A['battery']=PACK; A['plugs']=PLUGS; A['board']=board; A['USB plug']=USB; A['cable']=COIL; A['white plug']=WHITE; A['thermistor']=BEAD; A['solder']=PINS3
    n=list(A); vol=lambda p,q:(p^q).volume()
    hits=[(p,q,round(vol(A[p],A[q]),2)) for i,p in enumerate(n) for q in n[i+1:] if {p,q} not in ({'plugs','board'},{'USB plug','board'},{'white plug','probe'},{'solder','board'}) and vol(A[p],A[q])>EPS]
    say('nothing overlaps when it is closed',not hits,hits or '')
    # layer by layer: a mesh can be one closed solid and still come apart where two layers hardly touch
    for t in P:
        skins,pieces,thin=joints(A[t].rotate([180 if t in ('front','leaf','window','button') else 0,0,0])); want=P[t].solids().size()
        for k,a,ring,off in skins: say(f'{t}: thin skin, {k}, {a:.0f} mm2, joined 1 mm wide all round',off<.05,f'{ring-off:.1f} of {ring:.1f} mm2')
        say(f'{t}: holds together without joints under 0.8 mm',pieces==want,f'{pieces} of {want} pieces'); say(f'{t}: no wall under 0.45 mm',not thin,f'{len(thin)} places' if thin else '')
    l=sheets(A['leaf'].rotate([180,0,0])); f=sheets(A['front'].rotate([180,0,0])); say('front over the leaf: its next layer covers the whole recess',(l[2]-f[3]).area()<.05 and len(l)==3,f'{(l[2]^f[3]).area():.1f} of {l[2].area():.1f} mm2')
    # every part's way in, in steps of 0.25 mm or less
    def way(t,part,fixed,poses):
        f=m3.Manifold.batch_boolean(fixed,m3.OpType.Add); w=max(vol(p,f) for p in (part(x) for x in poses)); say(t+' has a free way in and out',w<EPS,'' if w<EPS else f'{w:.2f} mm3')
    up=np.arange(0,30,.25)
    way('battery',lambda z:move(PACK,dz=z),[A['back']],up)
    way('plate',lambda z:move(A['plate'],dz=z),[A['back'],PACK],up)
    way('board',lambda z:move(board,dz=z),[A['back'],A['plate'],PACK],up)
    way('probe',lambda z:move(A['probe'],dz=z),[A['back'],A['plate'],PACK,board],up)
    way('thermistor',lambda z:move(BEAD,dz=z),[A['back'],A['plate'],PACK],np.arange(0,2.5,.25))
    way('cable',lambda z:move(COIL,dz=z),[A['back'],A['plate'],board],up)
    inside=[A[q] for q in ('back','plate','battery','board','probe','plugs','cable','white plug')]; lid=solids(bare)+A['button']+A['window']+A['light guide']
    poses=[tuple(np.array(a)+(np.array(c)-np.array(a))*u) for a,c in zip(WAY,WAY[1:]) for u in np.linspace(0,1,1+int(max(abs(np.array(c)-np.array(a))*(4,8,4))))]
    way('front, but for its two noses,',lambda p:tilt(lid,*p),inside,poses)
    way('window',lambda z:move(A['window'],dz=z),[A['front']],up); way('button',lambda z:move(A['button'],dz=z),[A['front'],board],up)
    way('light guide',lambda z:move(A['light guide'],dz=-z),[A['front']],up)
    way('USB plug',lambda x:move(USB,dx=-x),[A['back'],A['front']],up)
    from case import gut,GZ0,UTOP
    say('what runs out above the port lands behind the plug',gut(GZ0)<gut(2.0)-1 and GZ0+2.5<USB.bounding_box()[2]-1 and vol(box(-5.5,-4.6,UTOP+.1,UTOP+2,2.6,4.4),A['back'])<EPS,f'the gutter falls by {gut(5)-gut(GZ0):.1f} and ends {USB.bounding_box()[2]-GZ0-2.5:.1f} behind it')
    # it holds: shut, the front cannot be pulled straight off at the bottom, and the probe cannot slip
    say('the hook holds the front',vol(move(solids(bare),dz=.6),A['back'])>1)
    # the clips: how far the arms bend on the way in, with which force, and what they hold
    from case import AT,AH,AL,NOSE,YI,TY,COIN,SPLIT,X1,SO,ZF
    N=solids(noses[0].union(noses[1])); up=max(d for d in np.arange(0,.6,.05) if vol(move(solids(bare),dy=d),A['back'])<EPS)
    def give(p,dy=0): return next((d for d in np.arange(0,2,.05) if vol(tilt(move(N,dy=-d),p[0],p[1]+dy,p[2]),A['back'])<.004),9)
    E,mu=1900,.3; I=AH*AT**3/12; k=3*E*I/AL**3; tan=math.tan; hold=lambda a:(tan(a)+mu)/(1-mu*tan(a))
    drawn=max(give(p) for p in poses if p[0]<=8); worst=max(NOSE,*(give(p,min(up,p[0]+up-p[1]) if p[0]<1 else 0) for p in poses if p[0]<=8))
    for t,d in (('as drawn',drawn),('worst play',worst)):
        F=k*d; print(f'      {t}: the arms give way {d:.2f}, strain {150*AT*d/AL**2:.2f} %, side force {F:.1f} N each, push in {2*F*hold(math.radians(30)):.0f} N, pull out {2*F*hold(math.radians(45)):.0f} N')
    say('the worst case stays under 1.5 % strain',1.5*AT*worst/AL**2<.015)
    tips=(solids(bare)^box(28.5-AL-2.5,28.5-AL+3,TY-AT-.01,TY+.1,ZF-AH-.01,ZF+.1))+(solids(bare)^box(37.2+AL-3,37.2+AL+2.5,TY-AT-.01,TY+.1,ZF-AH-.01,ZF+.1))
    far=worst*(1+1.5*2.3/AL); rest=A['front']-box(28.5-AL-3,37.2+AL+3,TY-AT-.05,TY+2,ZF-AH-.05,ZF+1)
    say('bent that far, their tips touch neither the skirt nor its bead',vol(move(tips,dy=-far),rest)<EPS and tips.volume()>50,f'the tip moves {far:.2f}')
    say('shut, the arms carry no load',vol(N,A['back'])<EPS); out=next(d for d in np.arange(0,1,.02) if vol(move(N,dz=d),A['back'])>EPS); say('shut, the noses hold it',out<.45,f'the front can move {out:.2f} before they catch')
    low=min(d for d in np.arange(-.6,.05,.05) if vol(move(solids(bare),dy=d),A['back']+A['plate']+board)<EPS)
    say('and still hold when it hangs as low as it can',NOSE-(YI-TY)+low>.45 and vol(move(N,dy=low,dz=1),A['back'])>1,f'their noses then stand {NOSE-(YI-TY)+low:.2f} in the pockets')
    LOOSE.append(out)
    coin=box(X1-SO+.1,99,COIN[0]+.75,COIN[1]-.75,COIN[2]+.1,COIN[3]-.1)
    say('a coin of up to 2.3 goes into its slot, under the edge of the front, and no further than the skirt',vol(coin,A['back']+A['front'])<EPS and vol(move(coin,dz=.6),A['front'])>4 and vol(move(coin,dx=-1.4),A['front'])>4)
    say('the probe is held both ways',vol(move(A['probe'],dy=.7),A['plate'])>1 and vol(move(A['probe'],dy=-.9),A['plate'])>1)
    say('the cable stays 15 from the antenna (x 18 to 36)',COIL.bounding_box()[0]-36>=15 and vol(box(36,49.4,41.5,61.5,-3,3.5),A['back'])<EPS and vol(box(49.5,50.5,42,61,-3,3.5),A['back'])>100,'a wall holds it there')
    say('there is room for 300 mm of cable',COIL.volume()>300*6.5*1.4,f'{COIL.volume()/1000:.1f} cm3 for {300*6.5/1000:.1f} cm3 of wire as it lies')
    # tolerances
    lim=[d for d in np.arange(-1.2,1.2,.02) if vol(probe(d),A['plate'])<EPS]; d=min(lim)
    say('probe pulled down as far as it goes, its lowest parts stay clear of the front',vol(move(probe(d-.3),dz=0),A['front'])<EPS,f'moves {min(lim):.2f} to {max(lim):.2f}')
    room=next(z for z in np.arange(0,3,.02) if vol(move(box(51.4,54.3,21.5-23.4,1.4,-1.6,-.4),dy=min(lim)-.3,dz=z),A['front'])>EPS)
    say('pulled out of the pot, the probe hangs on its notches and its diode stays clear',room>.5,f'{room:.2f} of room above the diode')
    say('the front has 0.2 of play to each side and upwards, and 0.1 downwards, where the hook sets it',all(vol(move(solids(bare),dx=x,dy=y),A['back'])<EPS for x,y in ((.2,0),(-.2,0),(0,.2),(0,-.1))))
    say('the light guide has 0.2 of play all round',all(vol(move(A['light guide'],dx=x,dy=y),A['front'])<EPS for x,y in ((.2,0),(-.2,0),(0,.2),(0,-.2))))
    say('probe 1.4 to 1.7 thick fits',vol(probe(thick=1.7),A['front'])<EPS)
    tip=P['button'].val().BoundingBox().zmin; lo,hi=tip-(2.5+.2+.05+.16),tip-(2.5-.1-.16)
    say('the button cannot hold the switch down',lo>-.12,f'gap {lo:.2f} to {hi:.2f}')
    # how hard it is to press, a finger in the button's middle. The skin over the hollow is a disc clamped at the hollow's edge:
    # with large deflection (Timoshenko) its middle takes P = 16 pi D w (1 + 0.443 (w/t)^2) / a^2 to go down w. The post stands
    # off the middle, so the middle goes further than the post, and the switch pushes back at the post (Maxwell). The switch, a
    # C&K PTS810SJM250, takes 160 +-50 gf over 0.15 +-0.1 of travel (its datasheet, p. 1); TPU 95A is 26 to 65 MPa, by filament,
    # with a Poisson's ratio of 0.45
    from case import BA,WEB,BC,SW,SWTOP
    r=math.dist(BC,SW)/BA; f=1-r*r+2*r*r*math.log(r)       # the post goes f times as far as the middle, a load in the middle
    def press(s,E,gf):                       # the post goes down s: through the gap, then the switch's travel
        w=s/f; D=E*WEB**3/(12*(1-.45**2))
        return 16*math.pi*D/BA**2*w*(1+.443*(w/WEB)**2)+gf*9.81e-3*(1-r*r)**2/f
    got=(press(tip-SWTOP+.15,26,160),press(tip-SWTOP+.15,65,160),press(hi+.25,65,210))
    said=re.search(r'it takes ([\d.]+) to ([\d.]+) N to press, and up to ([\d.]+) N',' '.join(open('HOWTO.txt',encoding='utf-8').read().split()))
    say('HOWTO.txt gives the force it takes to press, to half a newton',bool(said) and [float(x) for x in said.groups()]==[round(2*x)/2 for x in got],
        'as drawn {:.2f} to {:.2f} N, with every tolerance against it {:.2f} N'.format(*got))
    # the rim beside the white the light shines through and beside the window's seat, measured on the parts: centred, and
    # pushed as far as the feet let the button go. Each outline is cut where it is: the rim on the face, the light's hole
    # under the white, the seat at the face
    from case import LED,LX,ZF
    def free(p,q):                           # the face left between two outlines, 0 where one reaches over the other
        r=[m3.CrossSection([c if (c[:,0]*np.roll(c[:,1],-1)-np.roll(c[:,0],-1)*c[:,1]).sum()>0 else c[::-1]]) for c in (p,q)]   # holes run clockwise
        if (r[0]^r[1]).area()>1e-6: return 0.
        def one(v,s): ab=np.roll(s,-1,0)-s; t=np.clip(((v[:,None]-s)*ab).sum(2)/(ab*ab).sum(1),0,1); return np.linalg.norm(v[:,None]-s-t[...,None]*ab,axis=2).min()
        return min(one(p,q),one(q,p))
    def around(z,at,r):                      # the outline of the front's hole round `at`
        for p in A['front'].slice(z).to_polygons():
            if max(math.dist(q,at) for q in p)<r: return p
        raise SystemExit(f'no hole round {at} at height {z}')
    feet,face=A['button'].slice(ZF-.5),A['front'].slice(ZF-.5)
    def push(a):                             # as far as the feet let the button go towards angle a
        u=np.array([math.cos(a),math.sin(a)]); lo,hi=0.,1.
        while hi-lo>.001: d=(lo+hi)/2; lo,hi=(d,hi) if (feet.translate(list(d*u))^face).area()<1e-4 else (lo,d)
        return lo*u
    rim=max(A['button'].slice(ZF+.05).to_polygons(),key=lambda p:np.ptp(p[:,0])); near=[around(ZF-1,LED,2),around(ZF-.01,LX,6)]
    pushed=[push(math.radians(a)) for a in range(0,360,2)]
    mid=[free(rim,h) for h in near]; side=[min(free(rim+d,h) for d in pushed) for h in near]
    say("centred, the button's rim leaves 0.4 or more of the face free beside the light and the window's seat, for the glue",min(mid)>=.4,'{:.2f} and {:.2f}'.format(*mid))
    say("pushed as far as its feet let it, the rim stays off the white the light shines through and off the seat",min(side)>0,'{:.2f} and {:.2f}'.format(*side))
    thick=move(board^box(-9,99,-9,99,-1.7,-.8),dz=.16)+board                                     # 1.76 mm: the board can grow by 10 %
    say('a board 1.76 thick fits',vol(thick,A['front'])<EPS and vol(thick,A['plate'])<EPS)
    # drips: from above, from the front, the back and the sides nothing inside may show
    tm=lambda m:trimesh.Trimesh(m.to_mesh().vert_properties[:,:3],m.to_mesh().tri_verts)
    inner=trimesh.util.concatenate([tm(board),tm(PACK),tm(A['probe']^box(-9,99,-3,99,-20,20)),tm(PLUGS)])
    p,f=trimesh.sample.sample_surface(inner,1500,seed=1); p=p+inner.face_normals[f]*.01
    from case import LX,WR; glue=m3.Manifold.cylinder(.1,WR+.35).translate([*LX,ZF-.15])   # the window is glued in all round
    dust=box(-3.0,-.4,32.1-6.5,32.1+6.5,1.73-3.2,1.73+3.2)                                  # the soft plug in the USB port
    for t,deg in (('closed',0),(f'the front loose by {LOOSE[0]:.1f} at the top',math.degrees(LOOSE[0]/68))):
        case=trimesh.util.concatenate([M['back'],tm(dust)]+[tm(tilt(A[q],deg,0,.05)) for q in ('front','window','button')]+[tm(tilt(glue,deg,0,.05))]); seen=rays=0
        for el in (90,60,30,10,0):
            for az in range(0,360,30 if el<90 else 360):
                a,e=math.radians(az+.3),math.radians(el-.3); v=np.array([math.sin(a)*math.cos(e),math.sin(e),math.cos(a)*math.cos(e)])
                o=p[(inner.face_normals[f]@v)>0]; open_=~case.ray.intersects_any(o,np.tile(v,(len(o),1))); rays+=len(o)
                if open_.any(): seen+=(~case.ray.intersects_any(o[open_]+.003,np.tile(v,(open_.sum(),1)))).sum()   # a ray can slip between two triangles; ask twice
        say(f'{t}: from above and from every side nothing inside shows',seen==0,f'{seen} of {rays} lines')
    print('all checks passed' if not bad else f'{len(bad)} checks failed'); return len(bad)
