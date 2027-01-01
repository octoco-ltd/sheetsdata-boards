import subprocess as sp, sys
from pathlib import Path
from host import shims
d=Path(sys.argv[1]).resolve()
shims(d)
objs=[]
for src in ['test/guard.c','main/zones.c','main/panel.c','main/outputs.c','main/power.c','main/source.c','main/log.c']:
    obj=d/(Path(src).stem+'.o')
    sp.run(['cc','-std=c11','-DDAY','-O2','-Imain','-I'+str(d),'-c',src,'-o',obj],check=True)
    objs.append(obj)
sp.run(['c++','-std=c++20','-DDAY','-DRADIOLIB_STATIC_ONLY=1','-Itest','-I'+str(d),'-Imain','-Icomponents/RadioLib/src',
        'test/radio.cpp',*objs,d/'messages.o',d/'libRadioLib.a','-o',d/'day'],check=True)
sp.run([d/'day','day'],check=True,timeout=120)
