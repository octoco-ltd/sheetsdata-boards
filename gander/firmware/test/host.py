"""Run with no argument for current firmware or with a pristine old project root for differential tests."""
from pathlib import Path
import subprocess as sp
import sys, tempfile, re

old=__name__=="__main__" and len(sys.argv)>1
root=Path(sys.argv[1] if old else '.').resolve()
src=root/'main'
def shims(folder):
    for file in ['main.c','board.c','i2c.c','auth.c','net.c','store.c','web.c']:
        for h in re.findall(r'#include "([^"]+)"',(src/file).read_text()):
            if (src/h).exists():continue
            path=folder/h
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()

def build(d,name,extra=()):
    flags=['cc','-std=c11','-O1','-g','-I'+str(d),'-I'+str(src)]
    if old:flags+=['-DOLD']
    flags+=list(extra)
    sources=['test/'+name+'.c']+[src/(n+'.c') for n in
        dict(guard=['zones','panel','outputs','power','source','log','messages'],auth=['setup'],drivers=['zones'],transport=['messages'],web=['setup','messages'],store=['log','outputs'])[name]]
    sp.run(flags+sources+['-o',d/name],check=True)

def checks(d):
    def check(n,result):
        print(n, 'old failed' if not result else 'observed',flush=True)
        assert result!=old,n
    for name in ['drivers','auth','guard']+([] if old else ['transport','web','store']):
        build(d,name,['-fsanitize=address,undefined','-fno-sanitize-recover=all'])
        cases={'web':[9],'store':[31],'transport':[23],'drivers':[1], 'auth':[8], 'guard':[2,3,4,5,6,7,10,13,14,15,16]+([] if old else [12,17,18,19,20,21,22,24,25,26,27,28,29,30,*range(32,68),*range(70,95)])}[name]
        for n in cases:
            r=sp.run([d/name,str(n)],capture_output=True,text=True,cwd=d,timeout=150)
            print((r.stderr or r.stdout).strip()[:300])
            if r.returncode:assert 'assert' in r.stderr.lower()
            check(n,r.returncode==0)
    if not old:
        config=(root/'sdkconfig.defaults').read_text()
        check('12 config','CONFIG_USJ_ENABLE_USB_SERIAL_JTAG=n' in config)
        # Exercise the production join scheduler and SPI calls, including #11.
        sp.run(['sh','test/radio.sh',d/'radio'],check=True)
if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        d=Path(tmp)
        shims(d)
        checks(d)
