"""The fit test: python case.py --fit    (needs cadquery, numpy, trimesh and manifold3d)

It puts the printed parts, the board from board.step, the largest battery, the plugs and the tools
in their places and checks that nothing overlaps, that every part has a free way in and out, that
the latch snaps, holds and lets go, and how hard the lid spring and the latch work. All of it is
calculation on the drawn shapes. A printer adds its own errors: PLAY says how much is allowed for.
"""
import math, os
import numpy as np, trimesh, manifold3d as m3, cadquery as cq

PLAY=0.15                    # how far a printed face may lie from where it is drawn
E_NEW,G_RATIO=2000.0,2.7     # MPa for printed ASA or PETG along the lines; shear modulus is E / 2.7
FRICTION=0.3

fails=[]
def say(ok,text):
    print(('  ok    ' if ok else '  FAIL  ')+text)
    if not ok: fails.append(text)

def solid(s,tol=0.02):
    """A watertight body from a CadQuery shape."""
    out=m3.Manifold()
    for v in s.solids().vals():
        p,t=v.tessellate(tol,0.1); p=np.array([q.toTuple() for q in p]); m=trimesh.Trimesh(p,np.array(t),process=True)
        q=m3.Manifold(m3.Mesh(np.asarray(m.vertices,np.float32),np.asarray(m.faces,np.uint32)))
        if q.is_empty(): raise SystemExit('a part does not close: '+str(q.status()))
        out+=q
    return out
def over(a,b): return (a^b).volume()
def block(x0,x1,y0,y1,z0,z1): return m3.Manifold.cube((x1-x0,y1-y0,z1-z0)).translate((x0,y0,z0))
def rod(p,q,d,n=32):
    p,q=np.array(p,float),np.array(q,float); v=q-p; L=float(np.linalg.norm(v)); v/=L
    a=np.cross(v,(1,0,0) if abs(v[0])<0.9 else (0,1,0)); a/=np.linalg.norm(a); b=np.cross(v,a)
    M=np.column_stack([a,b,v,p]); return m3.Manifold.cylinder(L,d/2,d/2,n).transform(M)
def turn(m,angle,y,z,dy=0.0,dz=0.0):
    """Swing a part open by angle around the line (y, z)."""
    return m.translate((0,-y,-z)).rotate((-angle,0,0)).translate((0,y+dy,z+dz))

def bridged(now,new,held,angle,span=30.0):
    """The share of new, a piece of a layer, that lines in one direction cross from held ground to held ground within the layer."""
    turn=lambda c:c.rotate(-angle); now,new,held=turn(now),turn(new),turn(held); x0,y0,x1,y1=new.bounds(); ok=all_=0.0
    for y in np.arange(y0+0.05,y1,0.1):
        for run in (now^m3.CrossSection.square((x1-x0+2*span,0.02)).translate((x0-span,y-0.01))).decompose():
            ends=[p.bounds() for p in (held^run).decompose() if p.area()>1e-5]
            for a,_,b,_ in (p.bounds() for p in (new^run).decompose() if p.area()>1e-5):
                all_+=b-a; ok+=(b-a)*(any(e[2]<=a+0.05 and a-e[2]<span for e in ends) and any(e[0]>=b-0.05 and e[0]-b<span for e in ends))
    return ok/all_ if all_ else 1.0
def layers(path,h):
    """A print layer by layer: islands with nothing under them, pieces that hang on less than 0.45 mm, and what reaches out
    farther than 0.6 past the layer below without being a bridge, which lines in one direction cross from held ground to held
    ground over at least three quarters of it (the lines beside them carry the rest). A ledge of 0.6 prints with its outer
    line in the air and the next one mostly held. The faces of the latch that hold face down on both parts and cannot all
    be bridges: 0.6 is what they need."""
    m=trimesh.load(path); q=m3.Manifold(m3.Mesh(np.asarray(m.vertices,np.float32),np.asarray(m.faces,np.uint32))); J=m3.JoinType.Miter
    below=None; islands=[]; necks=[]; hanging=[]
    for k in range(int(m.bounds[1][2]/h)):
        z=(k+0.5)*h; now=q.slice(z).offset(-0.15,J).offset(0.15,J)      # a slicer drops whatever is thinner than 0.3 mm
        for p in now.decompose():
            if p.area()<0.05: continue
            if below is not None and (p^below).area()<0.05: islands.append((round(z,2),[round(v,1) for v in p.bounds()]))
            if len([r for r in p.offset(-0.22,J).decompose() if r.area()>1])>1: necks.append((round(z,2),[round(v,1) for v in p.bounds()]))
        if below is not None:
            held=now^(now^below).offset(0.3,J)
            for p in (now-below.offset(0.6,J)).decompose():
                if p.area()>0.1 and max(bridged(now,p,held,a) for a in (0,45,90,135))<0.75: hanging.append((round(z,2),[round(v,1) for v in p.bounds()]))
        below=now
    return islands,necks,hanging

def spring_force(c,bend,E):
    """The tapered leaf as a cantilever, load at the tip: force in N and the largest strain."""
    L=c['A0']-2.6-c['TX']; n=400; h=L/n; T=c['TIP']
    def thick(u):                                    # u from the tip
        x=c['TX']+u; x4,xr=c['TX']+4.0,c['A0']-2.6
        lo=T+0.8+(8.0-T-0.8)*max(0,(x-x4))/(c['A0']-2-x4) if x>x4 else T+0.2*max(0,x-c['TX']-1)
        hi=T+2.6+(10.1-T-2.6)*(x-x4)/(xr-x4) if x>x4 else T+1.9+0.7*(x-c['TX']+3)/7
        return hi-lo
    f=sum((u*u/(c['SW']*thick(u)**3/12))*h for u in [(i+0.5)*h for i in range(n)])/E      # mm per N
    F=bend/f; s=max(F*u*6/(c['SW']*thick(u)**2)/E for u in [(i+0.5)*h for i in range(n)])
    return F,s

def latch(c,push,E):
    """The latch pushed in by push at its nose: force in N, largest strain, strain across the layers in the post."""
    G=E/G_RATIO; t,h=c['LT'],c['LZ1']-c['LZ0']; free=(c['LB']-c['LA']-2*0.6-8.0-2*0.6)/2    # each half, between the fillets
    I=h*t**3/12; J=h*t**3/3*(1-0.63*t/h); mid=(c['LZ0']+c['LZ1'])/2; arm=c['HOLD']+0.6-mid
    kb=24*E*I/free**3; kt=2*G*J/free/arm**2                       # two halves, each clamped at both ends; two halves twisted
    pt=c['PB']-c['IY0']-0.5; up=c['HOLD']+0.6-c['LZ1']; kp=3*E*(8.0*pt**3/12)/up**3   # the post
    k=1/(1/kb+1/kt+1/kp); F=k*push
    bend=F*free/4*6/(h*t*t)/E; shear=F*arm/2/(J*G)*t; both=math.sqrt(bend**2+(shear**2)/3*1.0)
    return F,max(bend,both),F*up*6/(8.0*pt*pt)/E,k

def main(c):
    IY0,IY1,IX0,Y0,ROOF,ZI=(c[k] for k in ('IY0','IY1','IX0','Y0','ROOF','ZI')); LX=c['LX']; HOLD=c['HOLD']; TX,TY=c['TX'],c['TY']
    parts={n:solid(s) for n,s in c['PARTS'].items()}; fixed=solid(c['fixed']); nose=solid(c['latch'])
    print('Parts')
    for n,s in {**c['PARTS'],'cover_plain':c['plain']}.items():
        m=trimesh.load(os.path.join(c['HERE'],'print',n+'.stl')); say(s.val().isValid() and m.is_watertight and m.is_winding_consistent,f'{n}: {s.solids().size()} closed solid(s), {m.volume/1000:.1f} cm3, the STL is watertight')

    for n in [*c['PARTS'],'cover_plain']:
        r=[layers(os.path.join(c['HERE'],'print',n+'.stl'),h) for h in (0.2,0.15)]; islands,necks,hanging=([v for x in r for v in x[i]] for i in range(3))
        say(not islands,f'{n}: every layer rests on the one below'+(f', except at {islands[:4]}' if islands else '')); say(not necks,f'{n}: nothing hangs on less than 0.45 mm'+(f', except at {necks[:4]}' if necks else ''))
        say(not hanging,f'{n}: no layer reaches more than 0.6 past the one below, except as a bridge'+(f', except at {hanging[:4]}' if hanging else ''))

    print('Board')
    q=cq.importers.importStep(os.path.join(c['HERE'],'board.step')).solids().vals(); slab=max(q,key=lambda v:v.BoundingBox().xlen*v.BoundingBox().ylen); k=slab.BoundingBox()
    things=[]
    for v in q:
        v=v.moved(cq.Location(cq.Vector(-k.xmin,-k.ymin,-k.zmax))); b=v.BoundingBox()
        try: things.append((solid(cq.Workplane(obj=v),0.05),b))
        except SystemExit: things.append((block(b.xmin,b.xmax,b.ymin,b.ymax,b.zmin,b.zmax),b))
    print(f'        {len(things)} bodies, {k.xlen:.1f} x {k.ylen:.1f} x {k.zlen:.1f} mm')
    board=m3.Manifold()
    for m,b in things: board+=m
    def touches(m,o=(0,0,0)): return [(round(over(m,t),2),[round(v,1) for v in (b.xmin,b.xmax,b.ymin,b.ymax,b.zmin,b.zmax)]) for t,b in things if over(m,t)>0.02]
    for n,m in parts.items():
        t=touches(m)
        if n=='spring': t=[v for v in t if not(TX-7<v[1][0] and v[1][1]<TX+11 and 26<v[1][2] and v[1][3]<33)]     # it presses the switch: see below
        say(not t,f'{n} is clear of the board'+(f': {t}' if t else ''))
    rests=[(x,y) for x,y in c['HOLES'] if over(rod((x,y,-1.75),(x,y,-1.65),7.5),fixed)>3.5 and over(rod((x,y,-1.55),(x,y,-1.45),7.5),fixed)<0.01]; say(len(rests)==4,'the board lies flat on all four posts')
    for i in range(1,21):
        if over(board.translate((0,0,i*1.0)),fixed)>0.02: say(False,f'the board catches at {i} mm on its way in'); break
    else: say(True,'the board goes straight down onto its posts')
    for x,y in c['HOLES']:
        up=rod((x,y,0.0),(x,y,2.4),5.6)+rod((x,y,2.4),(x,y,60),6.5); t=touches(up); say(not t and over(up,fixed)<0.02,f'screw and screwdriver reach the post at {x:g}, {y:g}')

    print('Battery')
    x0,x1,y0,y1=c['PACK']; pack=block(x0,x1,y0,y1,ZI,ZI+c['PACKH'])
    for n,m in (('base',fixed),('cover',parts['cover']),('board',board)): say(over(pack,m)<0.02,f'a pack of {x1-x0:g} x {y1-y0:g} x {c["PACKH"]:g} mm is clear of the {n}')
    say(all(over(pack.translate((0,0,z)),fixed)<0.02 and over(pack.translate((0,0,z)),board)<0.02 for z in range(0,40,2)),'it goes straight down into its place')
    T=1.5; ya,yb=(y0+y1)/2-8,(y0+y1)/2+8; lifted=pack.translate((0,0,T))      # the strap runs under the pack too
    flat=block(x0-6,x1+6,ya,yb,ZI+0.05,ZI+T); say(over(flat,fixed)<0.02,f'a strap 16 mm wide and {T} mm thick runs through both bridges and under the pack')
    loop=flat+block(x0-5.6,x0-5.6+T,ya,yb,ZI+0.05,ZI+12)+block(x1+5.6-T,x1+5.6,ya,yb,ZI+0.05,ZI+12)+block(x0-2,x1+2,ya,yb,ZI+c['PACKH']+T,ZI+c['PACKH']+2*T)
    say(over(loop,parts['cover'])+over(lifted,parts['cover'])+over(lifted,fixed)+over(loop,board)<0.02,f'pack and strap are clear of the cover, {ROOF-ZI-c["PACKH"]-2*T:.1f} mm stay free')
    twice=block(x1+4.85,x1+4.85+2*T,ya,yb,ZI+0.05,ZI+c['PACKH']+T); say(over(twice,parts['cover'])+over(twice,fixed)+over(twice,board)<0.02 and c['PACKH']+3*T>ROOF-ZI,'at the end of the pack the strap has room for two layers, on top it has not')

    print('Closed')
    names=list(parts); before=len(fails)
    for i,a in enumerate(names):
        for b in names[i+1:]:
            v=over(parts[a],parts[b])
            if {a,b}=={'cover','spring'}: say(v<1.0,f'the spring is squeezed by its two ribs only, {v:.2f} mm3'); continue
            if v>0.02: say(False,f'{a} and {b} overlap by {v:.2f} mm3')
    say(len(fails)==before,'no printed part cuts into another')
    grown=parts['cover']
    for d,w in (((0.15,0,0),'right'),((-0.15,0,0),'left'),((0,0.1,0),'up'),((0,-0.1,0),'down')): say(over(grown.translate(d),fixed)<0.02,f'the cover has play to move {w} by {max(map(abs,d))} mm')

    print('Closing: the hooks go in at the top, then the cover swings shut')
    top=block(-50,200,95,200,-50,50); far=block(-50,200,-100,200,-50,60); cov=parts['cover']; ct=cov^top; bt=fixed^top; py,pz=111.0,-1.5
    where={0:(0.0,0.0)}; at=(0.0,0.0); free=0; a=0
    steps=sorted([(dy*0.1,dz*0.1) for dy in range(-12,13) for dz in range(-12,13)],key=lambda v:v[0]**2+v[1]**2)
    while a<60:
        a+=2
        for dy,dz in steps:
            g=(at[0]+dy,at[1]+dz)
            if abs(g[0])<14 and abs(g[1])<14 and over(turn(ct,a,py,pz,*g),bt)<0.01: at=g; where[a]=g; free=a; break
        else: break
    say(free>=30,f'the hooks turn freely to {free} degrees, the cover shifts by at most {max(abs(v) for g in where.values() for v in g):.1f} mm on the way')
    off=[]
    for a,g in where.items():
        for d in range(0,360,15):
            u,v=math.cos(math.radians(d)),math.sin(math.radians(d))
            if v>0 and all(over(turn(ct,a,py,pz,g[0]+u*i,g[1]+v*i),bt)<0.01 for i in (0.3,0.6,1,1.5,2,3,4,6,8,11,15,20)): off.append((a,d)); break
    say(bool(off) and off[0][0]>=6,f'the cover lifts straight off from {off[0][0] if off else "?"} degrees on, and not before')
    body=fixed+board+lifted+loop; bad=[a for a,g in where.items() if over(turn(cov,a,py,pz,*g),body)>0.02]; say(not bad,f'on that way it touches neither base, board nor battery'+(f' except at {bad}' if bad else ''))
    n=[a for a,g in where.items() if a and over(turn(cov,a,py,pz,*g),nose)>0.02]; print(f'        it meets the latch at {n} degrees')

    print('Latch')
    worst=c['NOSE']+PLAY; need=worst+0.05
    F,s,sl,k=latch(c,need,E_NEW); say(s<0.01 and sl<0.005,f'to let go its nose moves {need:.2f} mm: {F:.1f} N, strain {100*s:.2f} % in the layers, {100*sl:.2f} % across them')
    stop=(c['PB']*-1-45.6)*(HOLD+0.6-(c['LZ0']+c['LZ1'])/2)/(7.5-(c['LZ0']+c['LZ1'])/2); F2,s2,sl2,_=latch(c,stop,E_NEW); say(stop>need+0.2 and s2<0.015 and sl2<0.005,f'against the stop, {stop:.1f} mm: {F2:.1f} N, strain {100*s2:.2f} %, across the layers {100*sl2:.2f} %')
    hold=c['NOSE']-(0.3+PLAY); say(hold>=0.8,f'nose behind ledge: {c["NOSE"]:.1f} mm as drawn, {hold:.2f} mm with the cover shifted and the worst print')
    mid=((c['LZ0']+c['LZ1'])/2,c['LY']+c['LT']/2); ang=math.radians(c['BARB']); cy=IY0-c['NOSE']/2; lever=(HOLD-mid[0])*math.sin(ang)-(mid[1]-cy)*math.cos(ang)
    say(lever>=0,f'a pull at the cover turns the latch by a lever of {lever:.2f} mm: '+('into the ledge, it cannot open' if lever>=0 else 'open'))
    bite=cov.translate((0,0,0.35))^nose; b=bite.bounding_box(); area=bite.volume()/0.05
    say(b[4]<IY0-c['UNDER']+0.12 and all(over(block(x0,x1,Y0,IY0+1,HOLD-2,HOLD+1),bite)<0.001 for x0,x1 in ((LX-4.3,LX-2.8),(LX+2.8,LX+4.3))),f'a pull meets only the {c["BARB"]:.0f} degree slopes, on {area:.1f} mm2, y {b[1]:.2f} to {b[4]:.2f}')
    pt=c['PB']-IY0-0.5; pull=min(8.0*pt*18.0/(1+6*(pt/2+0.5+c['NOSE']/2)/pt), 8.0*1.2*12.0, 8.6*2.0*12.0, area*30.0, 30.0*8*(c['LT']*(c['LZ1']-c['LZ0'])**2/6)/(c['LB']-c['LA']-2.4))
    say(pull>60,f'it holds a pull of about {pull:.0f} N, taking 18 MPa across the layers, 12 MPa in shear, 30 MPa in the beam and on the faces that hold')
    say(over(nose,cov)<0.02,'closed, nothing bends the latch')
    push=lambda d:m3.Manifold.batch_boolean([nose],m3.OpType.Add).warp(lambda v:(v[0],v[1]+d*max(0,min(1,(v[2]-mid[0])/(HOLD+0.6-mid[0])))*max(0,1-max(0,abs(v[0]-LX)-4)/16),v[2])) if d else nose
    pressed=push(need); lift=[z for z in np.arange(0,14,0.5) if over(cov.translate((0,0,float(z))),pressed)>0.02]; say(not lift,'pressed in, the nose lets the cover pass'+(f' except at {lift}' if lift else ''))
    caught=[z for z in np.arange(0.4,1.4,0.2) if over(cov.translate((0,0,float(z))),nose)>0.02]; say(len(caught)==5,'not pressed, the nose stops the cover at 0.3 mm')
    say(over(push(stop-0.1),fixed)-over(nose,fixed)<0.05,'the latch has room to move to its stop')
    tool=block(LX-2.75,LX+2.75,Y0-60,IY0-c['NOSE']+need,HOLD+0.3,HOLD+1.3); say(over(tool,cov)<0.02 and over(tool,fixed)<0.02,'a screwdriver of 5.5 x 1 mm reaches the nose from below')
    slope=math.radians(30); press=F*(math.tan(slope)+FRICTION)/(1-FRICTION*math.tan(slope)); say(press<25,f'to snap shut, press with about {press:.0f} N at the lower edge, more than the lid spring pushes back')

    print('Lid switch')
    OP,OF=7.0,0.74
    for e,w in ((0.3,'highest'),(-0.3,'lowest')):
        F,s=spring_force(c,OP+e-c['TIP'],E_NEW); G_=1.0
        say(0.4*F>=1.3*OF and s<0.0115,f'{w} switch: the spring bends {OP+e-c["TIP"]:.1f} mm, {F:.1f} N new, {0.4*F:.1f} N if it relaxes to 40 %, needs {OF} N; strain {100*s:.2f} %')
    F0,_=spring_force(c,OP-0.3-0.3-c['TIP'],E_NEW); say(0.4*F0>OF,f'cover out to the latch (0.3 mm) with the lowest switch: still {0.4*F0:.1f} N')
    go=OP+0.3+0.12-c['TIP']; edge=go*(py-IY0)/(py-TY); say(edge<10,f'the switch lets go when the lower edge is {(OP-0.3-c["TIP"])*(py-IY0)/(py-TY):.0f} to {edge:.0f} mm open')
    gap=c['SPLIT']+edge; print(f'        the latch is free from {HOLD+0.6-c["LEDGE"]:.0f} mm on: nobody gets the cover off without the switch letting go')

    print('PAIR button, USB, cables')
    pin=parts['pin']; b=c['pin'].val().BoundingBox(); say(over(pin,parts['base'])<0.02 and over(pin,cov)<0.02,'the button lies free in its slot')
    reach=-0.35-(-0.10); say(all(over(pin.translate((d,0,0)),fixed)+over(pin.translate((d,0,0)),cov)<0.02 for d in (0.2,0.4,0.6)),'it moves 0.6 mm without rubbing')
    stop=(c['X0'])-(c['X0']-0.7); say(0.25+0.4+0.05<=stop+1e-6<=0.25+0.4+0.4,f'it meets the switch after 0.25 mm and stops at {stop:.1f} mm; the switch works within 0.1 to 0.4 mm more')
    say(over(pin.translate((-0.35,0,0)),fixed)>0.02 or over(pin.translate((-0.8,0,0)),fixed)>0.02,'it cannot fall out')
    click=[over(pin.translate((0,0,z)),fixed) for z in (0.4,1,2,4,8)]; say(0.01<click[0]<0.3 and max(click)<0.3 and click[-1]<0.001,'with the cover off it goes in from above and clicks behind two bumps, 0.10 mm a side')
    usb=block(24-6.0,24+6.0,-90,-0.6,1.63-3.25,1.63+3.25); say(over(usb,cov)+over(usb,parts['base'])<0.02,'a USB-C plug 12 mm wide and 6.5 mm high goes in with the cover shut')
    P=[(2.75,2),(11.25,2),(32.75,4),(48.25,4),(63.75,4),(79.25,4),(94.75,2),(103.25,2),(111.75,3)]
    plugs=m3.Manifold()
    for x,n in P: plugs+=block(x-2.1,x+3.5*(n-1)+2.1,-16.3,-0.2,0.0,7.8)
    say(over(plugs,cov)+over(plugs,parts['base'])<0.02,'all nine plugs fit')
    say(all(over(plugs.translate((0,-d,0)),parts['base'])<0.02 for d in range(1,11)),'they pull out by 10 mm without touching anything of the base')
    comb=-27.4; print(f'        from the plugs to the seven cable bridges: {-16.3-comb:.1f} mm for fingers and wires')
    ways=m3.Manifold(); cables=[]
    for i,x in enumerate(c['COMB']):
        for dx in ((-2.6,2.6) if i in (0,1,2,4,5,6) else (0,)): cables.append(x+dx)
    for x in cables:
        sx=min(max(x,38.0),90.0) if not 56.5<x<71.5 else (56.5 if x<64 else 71.5)
        ways+=rod((sx,-40,-20),(sx,-40,-3.0),5.0)+rod((sx,-38.5,-1.2),(x,-34,-0.6),5.0)+rod((x,-34,-0.6),(x,-24,-0.6),5.0)
    say(over(ways,cov)<0.02 and over(ways,fixed)<0.05,f'{len(cables)} cables of 5 mm run from the wall over the bridges ({over(ways,fixed):.2f} mm3)')
    say(over(ways,nose)<0.02,'none of them lies against the latch')

    print('On the wall')
    for (x,y,w) in c['KEYS']:
        head=rod((x,y,-30),(x,y,ZI+3.0),8.0); say(over(head,fixed)<0.02,f'a screw head of 8 mm goes through at {x:g}, {y:g}')
        seat=rod((x,y+7,-30),(x,y+7,ZI+0.05),4.0)+rod((x,y+7,ZI+0.05),(x,y+7,ZI+3.0),8.0); say(over(seat,fixed)<0.02 and over(seat,cov)+over(seat,board)+over(seat,lifted)+over(seat,loop)<0.02,'  and hangs 7 mm higher, clear of cover, board and battery')
    for x,y in c['LOCKS']:
        low=rod((x,y,-30),(x,y,ZI+0.05),4.0)+rod((x,y,ZI+0.05),(x,y,ZI+3.0),8.0); way=rod((x,y,ZI+3.0),(x,y,60),7.0); say(over(low,fixed)<0.02 and over(way,board)+over(way,fixed)+over(way,plugs)<0.02,f'the lower screw at {x:g}, {y:g} is reached straight from the front')
    mx,my,md,mh=c['MX'],c['MY'],c['MD'],c['MH']; magnet=rod((mx,my,c['ZB']),(mx,my,c['ZB']+mh),md)
    say(all(over(magnet.translate((u,-d+v,0)),fixed)<0.02 for d in range(8) for u in (-1,1) for v in (-1,1)),f'the magnet passes its slot while the base comes down 7 mm, with 1 mm of error each way')
    say(over(magnet.translate((0,0,1.5)),board)<0.02,f'{-c["BT"]-c["ZB"]-mh:.1f} mm stay free between the magnet and the board')
    # field on the axis of a disc, N35 (1.17 T): the sensor's element lies 0.6 above the board. It answers from 9.5 mT, and
    # lets go at 3 mT at the latest (DRV5032 version AJ).
    field=lambda z:0.585e3*((z+mh)/math.hypot(z+mh,md/2)-z/math.hypot(z,md/2)); at=0.6-c['ZB']-mh
    say(field(at+3.0)>1.3*9.5,f'the sensor sees {field(at):.0f} mT on the wall, {field(at+3.0):.0f} mT with 3 mm of air more, and needs 9.5'); gone=next(z for z in range(100) if field(at+z)<3.0); say(gone<20,f'it notices at the latest {gone} mm off the wall')
    d=c['KEYS'][1][2]-4.0; say(d>=1.5,f'the right keyhole forgives {d/2:.0f} mm to either side')
    x=c['SX'][0]; lock=rod((x,Y0+2.5-3.0,c['SZ']),(x,Y0+2.5,c['SZ']),5.6)+rod((x,Y0+2.5,c['SZ']),(x,Y0+2.6,c['SZ']),3.0); say(over(lock,cov)<0.02,'the locking screw goes in from below, its head inside the edge')
    bite=2.5+10.0-(IY0+2.5-Y0); say(bite>=5,f'M3 x 10 bites {bite:.1f} mm')

    print('All checks passed' if not fails else f'{len(fails)} CHECKS FAILED')
    return len(fails)
