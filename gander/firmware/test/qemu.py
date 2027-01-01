"""Run against the test build with a private, temporary flash image."""
import asyncio
import json
import os
from pathlib import Path
import sys
import tempfile

build = Path(sys.argv[1]).resolve()
connections = asyncio.Queue()
states = asyncio.Queue()
events = asyncio.Queue()
serial = asyncio.Queue()
lines = []
slow = False
received = []
# The guest clock follows the computer's clock, and on a busy computer it runs ahead of
# the guest. With more patience it follows the guest's own instructions instead.
patience = float(os.environ.get('GANDER_PATIENCE', 1))
clock = ['-accel', 'tcg,thread=single', '-icount', 'shift=2'] if patience > 1 else []


def write(*args):
    print(*args, flush=True)


async def packet(reader):
    kind = (await reader.readexactly(1))[0]
    size = 0
    for shift in range(0, 28, 7):
        digit = (await reader.readexactly(1))[0]
        size |= (digit & 127) << shift
        if digit < 128:
            return kind, await reader.readexactly(size)
    raise AssertionError("length")


async def broker(reader, writer):
    try:
        kind, body = await packet(reader)
        assert kind == 16 and b'/availability' in body and b'offline' in body
        assert body[7] & 0x3c == 0x2c
        writer.write(b'\x20\x02\x00\x00')
        while True:
            kind, body = await packet(reader)
            if kind == 0x82:
                topic = body[4:-1]
                assert topic.endswith((b'/set',b'/ha'))
                writer.write(b'\x90\x03' + body[:2] + b'\x01')
                if topic.endswith(b'/set'):
                    await connections.put((writer, topic))
            elif kind == 0x40:
                assert body == b'\x00\x77'
            elif kind == 0xc0:
                writer.write(b'\xd0\x00')
            elif kind in (0x32, 0x33, 0x3a, 0x3b):
                end = 2 + int.from_bytes(body[:2], "big")
                topic = body[2:end]
                payload = body[end+2:]
                if not slow or not topic.endswith(b'/event'):
                    writer.write(b'\x40\x02' + body[end:end+2])
                if topic.endswith(b'/state'):
                    assert kind & 1
                    await states.put(json.loads(payload))
                elif topic.endswith(b'/event'):
                    event = json.loads(payload)
                    received.append(event)
                    write('withhold ACK' if slow else 'PUBACK', event['seq'], event['event'])
                    await events.put(event['event'])
                elif topic.endswith(b'/config') and payload:
                    assert json.loads(payload)['state_topic'].endswith('/state')
            else:
                raise AssertionError(kind)
    except (asyncio.IncompleteReadError, ConnectionResetError, BrokenPipeError):
        pass
    finally:
        writer.close()


async def monitor(proc):
    while line := await proc.stdout.readline():
        line = line.decode(errors='replace').strip()
        lines.append(line)
        if line.startswith(('GUARD', 'RADIO', 'ESP-ROM:', 'abort()', 'Rebooting', 'CHARGE', 'BATTERY')):
            write(line)
            serial.put_nowait(line)


async def within(work, timeout):
    return await asyncio.wait_for(work, timeout * patience)


async def wait_for(queue, check, timeout=20):
    async with asyncio.timeout(timeout * patience):
        while True:
            item = await queue.get()
            if check(item):
                return item


async def run(work):
    global slow
    flash = bytearray(b'\xff' * 8388608)
    for line in (build / 'flash_args').read_text().splitlines()[1:]:
        offset, name = line.split()
        start = int(offset, 16)
        data = (build / name).read_bytes()
        flash[start:start+len(data)] = data
    (work / 'flash.bin').write_bytes(flash)
    proc = None

    async def boot(expect):
        nonlocal proc, writer, topic
        for q in (connections, serial, states, events):
            while not q.empty():
                q.get_nowait()
        proc = await asyncio.create_subprocess_exec(
            'qemu-system-xtensa', '-M', 'esp32s3', '-nographic', '-no-reboot', *clock,
            '-nic', 'user,model=open_eth,id=net0,hostfwd=tcp:127.0.0.1:18884-:80', '-drive', 'file=flash.bin,if=mtd,format=raw',
            cwd=work, stdin=asyncio.subprocess.DEVNULL, stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.STDOUT)
        asyncio.create_task(monitor(proc))
        first = await wait_for(serial, lambda s: s.startswith('GUARD'))
        assert expect in first and 'gate=0' in first and int(first.split()[1]) < 3000 * patience, first
        writer, topic = await within(connections.get(), 25)
        restored = await state(expect)
        assert restored['light'] == 0 and restored['gate'] == 0
        if expect == "triggered":
            if not restored["siren"]: restored=await state(expect,siren=1)
            assert restored["last"] in (1,2)
        return restored

    async def public_state():
        reader,conn=await asyncio.open_connection('127.0.0.1',18884)
        conn.write(b'GET /state HTTP/1.1\r\nHost: 10.0.2.15\r\nConnection: close\r\n\r\n')
        response=await within(reader.readuntil(b'\r\n\r\n'),12)
        import re
        count=int(re.search(rb'Content-Length:\s*(\d+)',response,re.I)[1])
        response+=await reader.readexactly(count)
        conn.close()
        assert set(json.loads(response.split(b'\r\n\r\n')[1]))=={'panel'}
        write("public state",response.split(b'\r\n\r\n')[1])

    async def idle_reconnect():
        nonlocal writer,topic
        idle=[]
        for _ in range(8):
            try:
                _,conn=await asyncio.open_connection('127.0.0.1',18884)
                idle.append(conn)
            except ConnectionError:
                pass
        assert len(idle)==8
        writer.close()
        writer,topic=await within(connections.get(),60)
        write("broker resubscribed with eight idle web clients")
        for conn in idle:conn.close()

    async def web(action):
        reader, conn = await asyncio.open_connection('127.0.0.1', 18884)
        body = (action+' 041290').encode()
        conn.write(b'POST /do HTTP/1.1\r\nHost: 10.0.2.15\r\nX-Gander: 1\r\n' +
                   b'Content-Length: ' + str(len(body)).encode() + b'\r\n\r\n' + body)
        status = await within(reader.readline(), 20)
        write('web', action, status.decode().strip())
        conn.close()
        assert b'200 OK' in status

    async def send(text, retain=False, dup=False):
        write('command', text.split()[0], 'retained' if retain else '')
        dest = topic[:-3]+b'ha' if text.startswith('CLEAR ') else topic
        payload = len(dest).to_bytes(2, 'big') + dest + (b'\x00\x77' if dup else b'') + text.encode()
        writer.write(bytes([0x30 | retain | (10 if dup else 0), len(payload)]) + payload)
        await writer.drain()

    async def state(mode, **conditions):
        item = await wait_for(states, lambda v: v['panel'] == mode and
                              all(v[k] == x for k, x in conditions.items()))
        write('state', mode, 'bell', item['siren'], 'ready', item['ready'])
        return item

    async def crash(mode, after):
        write('CRASH in', mode)
        # Writing a new state to flash takes a moment. A cut within it finds the state before.
        await asyncio.sleep(.5)
        await send('!crash')
        await wait_for(serial, lambda s: s.startswith('abort()'))
        await within(proc.wait(), 12)
        return await boot(after)

    # Every state of the battery once. A reversed pack blows F3 and then counts as missing.
    async def battery():
        nonlocal proc
        async def pack(name, orders, charge=None, **want):
            for q in (states, serial):
                while not q.empty(): q.get_nowait()
            for order in orders.split(','):
                await send(order)
            if charge is not None:
                await wait_for(serial, lambda s: s.startswith(f'CHARGE {charge}'), 30)
            v = await wait_for(states, lambda v: all(v[k] == x for k, x in want.items()), 45)
            write(f'PACK {name}:', *(f'{k}={v[k]}' for k in ('panel','siren','aux','mains','ready','trouble','battery','low','tested','warmth')))
        await boot('disarmed')
        await pack('good', '!dc', 1, feed=2, mains=1, ready=1, tested=1, warmth=0)
        await pack('cold, 1 degree', '!cold', 0, ready=1, warmth=0)
        await pack('frozen', '!ice,!nocold', warmth=1, ready=0, trouble=1)
        await pack('hot', '!hot,!noice', warmth=2, ready=0, trouble=1)
        await pack('no bead', '!nobead,!nohot', warmth=3, ready=0, trouble=1)
        await pack('good again', '!nonobead', 1, warmth=0, ready=1)
        await send('ARM_AWAY 041290')
        await state('armed_away')
        await pack('pulled out while armed', '!nopack', 0, panel='armed_away', battery=2500, mains=1, trouble=1, tested=0)
        await pack('missing in an alarm', '!open', panel='triggered', siren=1, mains=1)
        await send('!close')
        await send('DISARM 041290')
        await state('disarmed')
        await pack('missing, arming refused', 'ARM_AWAY 041290', panel='disarmed', refusal=3, tested=0)
        # A pack whose protection has tripped looks like none. The charger wakes it with 120 mA. Then it is flat.
        await pack('tripped', '!flat,!tripped,!nonopack', battery=2500, low=1, ready=0, mains=1)
        await pack('woken, flat', '!flat', battery=6100, low=1, ready=0, mains=1)
        await pack('flat, mains lost', '!outage,!nodc', low=1, mains=0, aux=0, ready=0)
        await pack('full again, not tested', '!noflat,!nooutage', low=0, mains=1, tested=0, ready=0)
        await send('!key')
        await wait_for(states, lambda v: v['trouble'] and v['refusal'] == 3, 30)
        await asyncio.sleep(6)
        await send('!nokey')
        await send('!outage')
        await wait_for(states, lambda v: v['mains'] == 0, 30)
        await send('!test')
        await wait_for(states, lambda v: v['tested'] == 1, 30)
        await pack('tested good', '!nooutage', mains=1, tested=1, ready=1)
        await pack('old, on battery', '!old,!outage', mains=0, tested=1)
        await send('!test')
        await wait_for(states, lambda v: v['tested'] == 2, 30)
        await pack('old, test failed', '!nooutage', mains=1, tested=2, ready=0)
        await pack('old, arming refused', 'ARM_AWAY 041290', panel='disarmed', refusal=3, tested=2)
        # The protection opens on battery: everything stops, and mains brings it back.
        write('every state of the battery seen')

    writer = topic = None
    async with await asyncio.start_server(broker, '127.0.0.1', 18883) as server:
        try:
            if sys.argv[2:] == ['battery']:
                await battery()
                return
            await boot('disarmed')
            await public_state()
            await idle_reconnect()
            await web('LIGHT_ON')
            await state('disarmed', light=1)
            await crash('disarmed', 'disarmed')
            await send('ARM_AWAY 041290')
            await state('arming')
            await crash('arming', 'armed_away')
            await crash('armed_away', 'armed_away')
            await send('!open')
            await state('triggered', siren=1, last=1)
            await send('DISARM 041290', retain=True)
            await asyncio.sleep(.5)
            await send('DISARM 041290', dup=True)
            await asyncio.sleep(2.5)
            assert 'triggered' in [s for s in lines if s.startswith('GUARD')][-1]
            await send('DISARM 000000')
            await wait_for(events, lambda e: e == 'wrong_code')
            await crash('triggered', 'triggered')
            await web('DISARM')
            await state('disarmed', siren=0)
            await send('ARM_HOME 041290')
            await state('armed_home')
            await crash('armed_home', 'armed_home')
            await send('!entry')
            await state('pending', last=2)
            restored = await crash('pending', 'triggered')
            assert restored["last"] == 2
            await send('DISARM 041290')
            await state('disarmed')
            await send('!motion')
            await asyncio.sleep(.3)
            await send('ARM_AWAY 041290')
            await state('armed_away', bypass=4)
            await wait_for(events,lambda e:e=='bypass')
            await send('!nomotion')
            await send('!cold')
            await send('!outage')
            await state('armed_away', mains=0, bypass=0)
            while not events.empty(): events.get_nowait()
            await send('!flash')
            await send('!open')
            await wait_for(events,lambda e:e=='alarm', 3)
            await state('triggered',siren=1)
            await send('!bus')
            await state('triggered',siren=1,battery=0,aux=1)
            await send('!nobus')
            await send('!sag')
            await state('triggered',siren=1,low=1)
            while not serial.empty(): serial.get_nowait()
            await send('!floor_mv')
            await wait_for(serial,lambda x:'triggered bell=0' in x and 'tx=1' in x)
            await send('!bus')
            await state('triggered',siren=0,battery=0)
            await asyncio.sleep(2)
            assert 'bell=0' in [s for s in lines if s.startswith('GUARD')][-1]
            await send('!nobus')
            await send('!nofloor_mv')
            await wait_for(serial,lambda x:'triggered bell=1' in x and 'tx=1' in x)
            await send('!nosag')
            await send('!nooutage')
            await send('!nocold')
            await send('!noflash')
            await send('!close')
            await state('triggered',siren=1,mains=1)
            await web('DISARM')
            await state('disarmed',ready=1,tested=1,due=30,warmth=0)
            await send('CLEAR 041290')
            await wait_for(events,lambda e:e=='cleared')
            await send('ARM_AWAY 041290')
            await state('armed_away')
            # Revision B: the adapter takes over, USB goes, and a transformer is refused.
            async def feed(value, **more):
                return await wait_for(states, lambda v: v['feed'] == value and all(v[k] == x for k, x in more.items()), 30)
            await feed(1, limited=0)
            await send('!dc')
            await feed(2, limited=0, mains=1)
            await send('!outage')
            await asyncio.sleep(3)
            await feed(2, limited=0, mains=1)
            await send('!nooutage')
            await send('!ac')
            await feed(3, trouble=1)
            await send('!noac')
            await send('!nodc')
            write('supplies checked')
            await send('!wall')
            await state('triggered', siren=1, last=9, wall=1)
            await send('!nowall')
            await send('!deaf')
            await state('triggered', siren=1, feed=0)
            await send('!nodeaf')
            await web('DISARM')
            await state('disarmed', siren=0, wall=0)
            await asyncio.sleep(62)
            await feed(1, limited=0)
            await send('CLEAR 041290')
            await state('disarmed', ready=1)
            await send('ARM_AWAY 041290')
            await state('armed_away')
            write('revision B checked')
            slow=True
            while not serial.empty(): serial.get_nowait()
            await send('!aux')
            await state('triggered',siren=1,last=10)
            await wait_for(serial,lambda s:'fake confirmed alarm' in s)
            slow=False
            while not events.empty(): events.get_nowait()
            await send('!lid')
            await wait_for(events,lambda e:e=='tamper')
            await send('!cut')
            await state('triggered',siren=1,last=11)
            await send('!nocut')
            await send('!nolid')
            await send('!noaux')
            await web('DISARM')
            await state('disarmed')
            await crash('disarmed','disarmed')
            await send('ARM_AWAY 041290')
            await state('arming')
            await state('armed_away')
            await wait_for(events, lambda e: e=='armed')
            await asyncio.sleep(.5)
            await send('!stall')
            line=await wait_for(serial,lambda s:s.startswith('RADIO guard fallback after'))
            assert 5000<=int(line.split()[-2])<6000
            await state('triggered',siren=1,last=1)
            await send('!close')
            await send('DISARM 041290')
            await state('disarmed')
            await send('ARM_AWAY 041290')
            await state('arming')
            write('broker gone')
            server.close()
            writer.close()
            await wait_for(serial, lambda s: 'fake confirmed armed' in s)
            write('observed',len(received),'event publications')
        except BaseException:
            print(*lines[-30:], sep='\n', file=sys.stderr)
            raise
        finally:
            if proc and proc.returncode is None:
                proc.terminate()
                await proc.wait()


with tempfile.TemporaryDirectory() as directory:
    asyncio.run(run(Path(directory)))
