"""Render the actual discovery templates against states emitted by the C harness."""
import json
from pathlib import Path
import sys
from jinja2 import Environment, StrictUndefined

lines = Path(sys.argv[1]).read_text().splitlines()
records = list(map(json.loads, lines[2:22]))
states = list(map(json.loads, lines[36:]))
assert len(states)==7
env = Environment(undefined=StrictUndefined)
for cfg in records:
    key = cfg['unique_id'].split('_')[-1]
    template = env.from_string(cfg['value_template'])
    for state in states:
        output = template.render(value_json=state)
        if key=='clear':
            assert cfg['state_topic'] and not cfg['optimistic']
            assert output=='' and cfg.get('min',0)==0 and 'pattern' not in cfg
            assert env.from_string(cfg['command_template']).render(value='012345')=='CLEAR 012345'
        elif key=='panel':
            assert output in {'disarmed','arming','armed_away','armed_home','pending','triggered'}
        elif key.startswith('z'):
            assert output=={'closed':'OFF','open':'ON','short':'ON','cut':'ON',
                            'trouble':'ON','unknown':'None','unavailable':'None'}[state[key]]
        elif 'payload_on' in cfg:
            assert output==cfg['payload_on' if state[key] else 'payload_off']
        else:
            assert int(output)==state[key]
            if key!='last':
                assert cfg['unit_of_measurement']=={'battery':'mV','rssi':'dBm'}[key]
print('20 discovery templates rendered for 7 states each')
