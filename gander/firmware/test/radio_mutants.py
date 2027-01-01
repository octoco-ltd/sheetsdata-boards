"""Run after the RadioLib host build. Only assertion failures count."""
from pathlib import Path
import subprocess as sp
import sys

folder = Path(sys.argv[1]).resolve()
original = Path('main/lora.cpp').read_text()
faults = [
    ('if (channel != 868100000', 'if (false && channel != 868100000', 'limits'),
    ('dbm > 10 ? 10 : dbm', 'dbm', 'limits'),
    ('authenticate(body, UINT32_MAX)', 'request(DISARM)', 'disarm'),
    ('disarm && len >= 11', 'disarm && len >= 5', 'disarm'),
    ('event.seq && result > 0 && rx.confirming', 'event.seq', 'lost'),
    ('if (!urgent && now < saved.retry)', 'if (now < saved.retry)', 'tamper'),
    ('!urgent && last == e.seq', 'last == e.seq', 'lost'),
    ('remember(reserved);', '', 'rx-reset'),
    ('warm && usageCrc == checksum(usage)', 'warm', 'air-crc'),
    ('snapshot().sounding ? 120000u : 1800000u', '1800000u', 'listen'),
    ('snapshot().sounding ? 120000u : 1800000u', '120000u', 'listen'),
    ('|| (fallback() && node.isActivated()', '|| (node.isActivated()', 'quiet'),
    ('&& now < retry && !daily)', '&& now < retry)', 'outage'),
    ('sent = began;', '', 'listen'),
    ('saved.life = due;', '', 'dead'),
    ('++refused < 5)', '++refused < 500000)', 'dead'),
    ('else if (refused == 5) part_error(4);', 'else part_error(4);', 'dead'),
    ('refused = 0;\n            sent', 'sent', 'flaky'),
    ('channelMasks[0] = 7;', '', 'listen'),
    ('part_error(4);\n            silent', 'service_error();\n            silent', 'hang'),
]
for before, after, case in faults:
    assert before in original
    (folder/'lora.cpp').write_text(original.replace(before, after, 1))
    sp.run(['c++','-std=c++20','-DRADIOLIB_STATIC_ONLY=1','-Itest','-I'+str(folder),
            '-Imain','-Icomponents/RadioLib/src','test/radio.cpp',folder/'messages.o',
            folder/'libRadioLib.a','-o',folder/'mutant'],check=True)
    (folder/'lora.cpp').unlink()
    result=sp.run([folder/'mutant',case],cwd=folder,capture_output=True,timeout=15)
    assert result.returncode and b'assert' in result.stderr.lower(), (before,result.stderr)
print(len(faults),'radio mutations caught by assertions')
