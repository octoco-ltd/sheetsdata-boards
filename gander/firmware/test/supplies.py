"""Runs the guard and the supply task together on a model of the supplies, and checks what comes of it."""
from pathlib import Path
import re, subprocess as sp, sys, tempfile

root = Path(__file__).resolve().parents[1]
last = lambda out, text: [l for l in out.splitlines() if '== ' + text in l][-1]
number = lambda line, what: int(re.search(what + r'[= ]?(\d+)|(\d+) ' + what, line)[1] or re.search(r'(\d+) ' + what, line)[1])
whole = lambda out: 'collapsed' not in out

CASES = {
    # a rectified supply that ripples, with good USB: three tries, then quiet, and it is named
    'ripple': lambda o: number(last(o, '20 minutes'), 'switchings') <= 1 and 'trouble=1 wrong=1' in last(o, '20 minutes') and o.rstrip().endswith('mode triggered'),
    # an adapter that cuts out when it is loaded
    'hiccup': lambda o: number(last(o, '20 minutes'), 'switchings') <= 1 and o.rstrip().endswith('mode triggered'),
    'weak': lambda o: number(last(o, '10 min alarm'), 'switchings') <= 8 and 'aux=1' in last(o, '10 min alarm') and 'wrong=1' in last(o, '10 min alarm'),
    # one that limits its own current stays, and the battery helps it with the siren. That is one outage, not many
    'cc': lambda o: 'bell=1' in o and '0 switchings, mains_lost 1, restored 0' in last(o, '10 min alarm') and 'shed=0 aux=1' in last(o, '10 min alarm'),
    # U13 silent: trouble for as long as it lasts, and the detectors stay on
    'deaf': lambda o: 'aux=1' in last(o, '15:20') and 'trouble=1' in last(o, '15:20') and o.rstrip().endswith('mode triggered'),
    'deaflong': lambda o: 'aux=1' in last(o, 'half an hour') and 'trouble=1' in last(o, 'half an hour'),
    # USB in and out while the adapter carries the board
    'plug': lambda o: all('mains_lost 0, restored 0' in last(o, t) for t in ('USB in', 'USB out')),
    # a good adapter after a transformer
    'again': lambda o: 'feed=2 sw=DC_OFF' not in o and 'wrong=0' in last(o, 'after the change'),
    # one missed message at the start is no magnet
    'magnet': lambda o: 'mode=triggered' not in o and 'tamper=256' not in o,
    # nothing behind U11
    'deadpack': lambda o: 'wrong=1' in last(o, 'U11 dead') and number(last(o, 'U11 dead'), 'switchings') <= 2,
    # without a pack nothing may dip: start, arming, siren, and either supply coming or going
    'deadloop': whole, 'nopack': whole, 'nopackcold': whole, 'nopackarmed': whole, 'nopackswap': whole,
    'nopackalarm': lambda o: whole(o) and 'bell=1' in o,
    'sirenout': lambda o: whole(o) and o.count('bell 1') == 2, 'sirenin': lambda o: whole(o) and o.count('bell 1') == 2,
    # after the siren the battery charges again, also when nobody disarms
    'holiday': lambda o: 'siren 1 charge 0' in o and 'later triggered siren 0 charge 1' in o,
    'holidaytripped': lambda o: 'later triggered siren 0 charge 1 tripped 0 aux 1' in o,
    # BAT that the charger holds up is no pack
    'pulled': lambda o: 'tested 0 ready 0' in o and number(o, 'battery') < 5800,
    'pulledmute': lambda o: 'tested 0 ready 0' in o and number(o, 'battery') < 5800,
    'bare': lambda o: 'pack 0 service 0 faults 0 events 0 brownouts 0' in o and number(o, 'top') < 5800,
    # a pack whose protection has tripped comes back
    'tripped': lambda o: 'before 2500' in o and 'charge 1 tripped 0' in o and 'end 6509 mA 120 charge 1' in o,
    'trippedlow': lambda o: 'before 2500' in o and 'charge 1 tripped 0' in o.split('later')[1] and 'end 6509 mA 120 charge 1' in o,
    'nine': lambda o: 'charge 1 mA 120 weak 1 trouble 0' in o, 'five': lambda o: 'charge 0 mA 0 weak 2 trouble 1' in o,
    'ninebare': lambda o: whole(o) and re.search(r'bell 0 pending [1-9][\s\S]*bell 1 pending 0', o),
    'restart': lambda o: 'bell=1' in o, 'coldaway': lambda o: 'mode=triggered' in o,
}

with tempfile.TemporaryDirectory() as folder:
    d = Path(folder)
    for f in ('esp_mac.h', 'esp_rtc_time.h', 'esp_system.h', 'esp_task_wdt.h', 'esp_timer.h', 'freertos/FreeRTOS.h', 'freertos/task.h', 'freertos/queue.h'):
        p = d/'inc'/f
        p.parent.mkdir(parents=True, exist_ok=True)
        if f != 'freertos/task.h': p.touch()
    cc = ['cc', '-std=gnu11', '-g', '-O1', '-w', '-I' + str(root/'main')]
    (d/'inc/freertos/task.h').touch()
    sp.run([*cc, '-I' + str(d/'inc'), '-I' + str(root/'test'), '-c', root/'test/supplies.c', '-o', d/'model.o'], check=True)
    sp.run([*cc, '-I' + str(root/'test'), '-c', root/'main/charger.c', '-o', d/'charger.o'], check=True)
    sp.run([*cc, d/'model.o', d/'charger.o', *(root/'main'/(n + '.c') for n in ('power', 'source', 'zones', 'panel', 'outputs', 'log', 'messages')), '-lm', '-o', d/'model'], check=True)
    for name in sys.argv[1:] or CASES:
        out = sp.run([d/'model', name], capture_output=True, text=True, timeout=60, check=True).stdout
        if not CASES[name](out): sys.exit(name + ' failed\n' + out[-2500:])
print(len(sys.argv[1:] or CASES), 'runs of the guard and the supplies together passed')
