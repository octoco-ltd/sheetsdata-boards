"""Run one compiling production edit at a time against the unmodified host tests."""
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
# Each needle must occur exactly once. A broken build is a harness error.
edits = {
    "messages.c": [
        ('fern/%s/state", id', 'fern/%s/data", id'),
        ('%08" PRIx32', '%04" PRIx32'),
        ('id, c->session, c->seq', 'id, c->session, c->seq+1'),
        ('PRId64, s->ts', 'PRId64, s->ts*1000'),
        ('(s->pct, c->usb)', '(100-s->pct, c->usb)'),
        ('? s->soil :', '? 2*s->soil :'),
        ('? s->temp :', '? s->rh :'),
        ('? s->rh :', '? s->temp :'),
        ('? s->light :', '? s->raw :'),
        ('light ? s->raw :', 'light ? s->raw+1 :'),
        ('.125, .25, 1', '.125, .5, 1'),
        ('bat ? s->bat :', 'bat ? s->bat*2 :'),
        ('bat && !c->usb', 'bat && c->usb'),
        ('believable(s->pct, c->usb)', 's->pct'),
        ('believable(s->pct, c->usb)', 'believable(s->pct, true)'),
        ('believable(s->pct, c->usb)', '(c->usb ? NAN : s->pct)'),
        ('? s->rssi :', '? -s->rssi :'),
        ('c->low ?', 'c->usb ?'),
        ('"light_sat"', '"light_error"'),
        ('homeassistant/%s/', 'ha/%s/'),
        ('"Probe ADC"', '"Probe"'),
        ('"signal_strength"', '"voltage"'),
        ('"°C"', '"°F"'),
        ('9000', '900'),
        ('value_json.%s }}', 'value_json.temp_%s }}'),
        ('if value_json.%s else', 'if not value_json.%s else'),
        ('Fern Rev C', 'Fern Rev B'),
        ('send(ctx, &m, 1, true);', 'send(ctx, &m, 0, true);'),
        ('send(ctx, &m, 1, true))', 'send(ctx, &m, 1, false))'),
        ('c->discovery = false', 'c->discovery = true'),
    ],
    "form.c": [
        ('number > 65535', 'number > 99999'),
        ('number > 65535', 'number >= 65535'),
        ('cap <= 1', 'cap < 1'),
        ('!strcmp(s.host, saved->host) && ', ''),
        (' && s.port == saved->port', ''),
        ('!strcmp(s.user, saved->user) &&', ''),
        ('!strcmp(saved->ssid, s.ssid)', 'strcmp(saved->ssid, s.ssid)'),
        ('number : 1883', 'number : 1884'),
        ('strlen(s->pass) >= 8', 'strlen(s->pass) >= 7'),
        ('if (*clear) {', 'if (!*clear) {'),
        ('if (strcmp(token, nonce))', 'if (!strcmp(token, nonce))'),
        ('s.resistive == draft->resistive', 's.resistive != draft->resistive'),
        ('octet > 255', 'octet > 256'),
        ('value > 0x10ffff', 'value > 0x11ffff'),
    ],
    "settings.c": [
        ('!nvs_commit(h)', 'true'),
        ('r.crc = checksum(&r);', 'r.data.port++; r.crc = checksum(&r);'),
        ('*s = r.data;', '*s = r.data; s->name[0] = 0;'),
        (' || r.crc != checksum(&r)', ''), (' || r.version != 1', ''),
        ('&& !nvs_commit(h);', '&& (nvs_commit(h), true);'),
        ('pack_mv(pin, low, high)', 'pack_mv(pin, high, low)'),
    ],
    "rules.c": [
        ('0.2688', '0.5376'), ('100000', '200000'),
        ('-6 + 125.0', '-6 + 120.0'), ('175.0', '170.0'),
        ('mv < 3600', 'mv <= 3600'), ('mv < 3300', 'mv <= 3300'),
        ('mv >= 3700', 'mv > 3700'), ('mv < 3750', 'mv < 3700'),
        ('10800000', '1080000'), ('if (brownout)', 'if (!brownout)'),
        ('? read_mv() : mv', '? mv : mv'),
        ('c->failures < 4', 'c->failures < 3'),
        ('regular && !c->skip', 'regular && c->skip'),
        ('++c->daily == 96', '++c->daily == 95'),
        ('c->next = now + PERIOD;', 'c->next = now;'),
        ('c->fault_wait = true;', 'c->fault_wait = false;'),
        ('if (!c->skip) c->fault_wait = false;', ''),
        ('{\n    c->fault_wait = false;', '{'),
        ('if (!c->skip) c->fault_wait', 'if (c->skip) c->fault_wait'),
        ('span > 5 *', 'span > 4 *'),
        ('(double)soil/bat', '(double)soil/(2*bat)'),
        ('71*pin', '40*pin'), ('71*pin', '70*pin'),
        ('if (mv < 2500 || mv > 4400) return -1;\n    if (low', 'if (low'),
        ('return mv >= 2500 && mv <= 4400 ? mv : -1;', 'return mv;'),
        ('low >= 3300 && ', ''), ('low <= 3700 && ', ''),
        ('high >= 4000 && ', ''), (' && high <= 4400)', ')'),
        ('(mv - low) * 700', '(mv - 3500) * 700'),
        ('usb && soil_pct < 5', '(void)usb, soil_pct < 5'), ('soil_pct < 5', 'soil_pct <= 5'),
        ('soil_pct < 5', 'soil_pct < 4'), ('usb && soil_pct < 5', 'usb'),
    ],
    "main.c": [
        ('if (!retained) c->air_after = c->next + PERIOD;', ''),
        ('if (!retained) c->air_after', 'c->air_after'),
        ('c->next + PERIOD;', 'c->next + PERIOD + 1;'),
        ('if (c->air_after > now + PERIOD) c->air_after = now + PERIOD;', ''),
        ('if (c->air_after > now + PERIOD) ', ''),
        ('c->air_after = now + PERIOD;', 'c->air_after = now + PERIOD - 1;'),
        ('if (c->brown_until > now + 3600000) c->brown_until = now + 3600000;', ''),
        ('if (c->brown_until > now + 3600000) ', ''),
        ('c->brown_until = now + 3600000;', 'c->brown_until = now + PERIOD;'),
        ('rtc.sync_after = 0;\n        cable_change', 'cable_change'),
        ('            action = NONE;\n', ''),
        ('!c->usb && c->fault_wait', 'c->fault_wait'),
        ('blink(flashes(c, power, true, false));\n            action = NONE;', 'action = NONE;'),
        ('c->fault_wait && now_ms()', 'action == TAP && c->fault_wait && now_ms()'),
        ('c->fault_wait && now_ms()', 'now_ms()'),
        ('now_ms() < c->next + c->skip * PERIOD', 'now_ms() < c->next'),
        ('now_ms() < c->next + c->skip * PERIOD', 'now_ms() <= c->next + c->skip * PERIOD'),
        ('now >= 1704067200 ? now : 0', 'now'), ('c->usb || now_ms() <', 'now_ms() <'),
        ('if (key_used()) attempt', 'if (key_pending(c)) attempt'), ('if (key_used()) attempt', 'if (false) attempt'),
        ('&settings, p == READY', '&settings, true'), ('manual = c->discovery = true', 'manual = true'),
        ('                rtc.channel = 0;\n', ''), ('mac[4], mac[5]);\n    conf', 'mac[3], mac[4]);\n    conf'),
        ('read_battery(), false) != READY) {', 'read_battery(), false) <= EMPTY) {'),
    ],
    "power.c": [
        ('plan.key && !held()', 'false'),
        ('plan.key && !held()', 'plan.key'),
        ('plan.key && !held()', '!held()'),
        ('fault && power > EMPTY', 'fault && power == READY'),
        ('fault && power > EMPTY', 'fault && power >= EMPTY'),
        ('.ms = PERIOD, .key', '.ms = 30000, .key'),
        ('start < 60000', 'start < 30000'), ('start < 60000', 'start < 300000'),
        ('since < 20000', 'since < 2000'),
        ('> 500000) return true', '> 5000000) return true'),
        ('> 500000) return true', '> 500000) return false'),
        ('(!key.locked && (key.raw || key.down))', 'false'), ('(!key.locked && (key.raw', '((key.raw'),
        (' || memory.crc != checksum()', ''), ('memory.version != 2 || ', ''),
        ('ESP_GPIO_WAKEUP_GPIO_LOW', 'ESP_GPIO_WAKEUP_GPIO_HIGH'),
        ('usb_enable(false);\n    cable_stable', 'cable_stable'), ('enable && cable_stable', 'enable'),
        ('BIT(1) | BIT(LED), GPIO', 'BIT(LED), GPIO'),
        ('.locked = down};\n    c->locked = down;', '};\n    c->locked = false;'),
    ],
    "sensors.c": [
        ('adc_input(BAT, ADC_ATTEN_DB_6)', 'adc_input(BAT, ADC_ATTEN_DB_12)'),
        ('adc_input(SOIL, ADC_ATTEN_DB_12)', 'adc_input(SOIL, ADC_ATTEN_DB_6)'),
        ('calibration[channel], v', 'calibration[SOIL], v'),
        ('calibration[channel], v', 'calibration[BAT], v'),
        ('channel = {.atten = atten', 'channel = {.atten = ADC_ATTEN_DB_12'),
        ('median(BAT, 1000)', 'median(SOIL, 1000)'),
        ('-1 : corrected_mv(mv)', '-1 : 2*mv'),
        ('if (power_ok)', 'if (power_ok || true)'),
        ('    probe_off(NULL);\n    last_off', '    last_off'), ('(cutoff, 250000)', '(cutoff, 2500000)'),
        ('last_off + 500000', 'last_off + 50000'), ('26000 : 150000', '26000 : 15000'),
        ('abs(a-b) > 30', 'abs(a-b) > 300'), ('b < 10 ? ZERO', 'b < 0 ? ZERO'),
        ('uint16_t raw =', 'int16_t raw ='), ('data[0] | data[1] << 8', 'data[1] | data[0] << 8'),
        ('start + 220000', 'start + 20000'), ('0x1000, 0x1800', '0x1800, 0x1000'),
        ('if (!write_word(0, 1)) {', 'if (!write_word(0, 0)) {'), ('+ 10000);', '+ 1000);'),
    ],
    "setup.c": [
        ('+ 300000000;', '+ 3000000000;'), ('    done = true;\n    return false;', '    return true;'),
        ('if (!local_host(req) || ', 'if ('), ('content_len >= sizeof', 'content_len > sizeof'),
        ('saved->ssid, saved->host', 'saved->ssid, saved->pass'), ('            *saved = candidate;\n', ''),
        ('store_settings(&candidate))', '(store_settings(&candidate), true))'),
        ('if (!error && active()) draft', 'if (active()) draft'), ('&soil) != GOOD', '&soil) == FAILED'),
        ('        candidate->wet = (Endpoint){0};\n', ''), ('(unsigned long)esp_random()', '0ul'),
        ('vSemaphoreDelete(lock);\n    radio_off();', 'vSemaphoreDelete(lock);'),
    ],
    "rules.h": [
        ('SESSION_MS = 6100', 'SESSION_MS = 8100'), ('STOP_MARGIN_MS = 650', 'STOP_MARGIN_MS = 950'),
        ('JOIN_MS = 2200', 'JOIN_MS = 3200'), ('LOGIN_MS = 2000', 'LOGIN_MS = 400'),
        ('RECONNECT_MS = 100', 'RECONNECT_MS = 10000'), ('ATTEMPTS = 2', 'ATTEMPTS = 1'),
    ],
}


def run(work):
    result = subprocess.run(["sh", "test/run.sh"], cwd=work, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=45)
    if result.returncode == 0:
        return False
    if not any(marker in result.stdout.lower() for marker in
               ("assertion failed", "assertionerror", "assertion `", "addresssanitizer:", "runtime error:")):
        raise RuntimeError(result.stdout)
    return True


def main():
    total = 0
    missed = []
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        for folder in ("main", "test"):
            shutil.copytree(root / folder, work / folder)
        if run(work):
            raise RuntimeError("Baseline failed")
        for name, changes in edits.items():
            source = work / "main" / name
            original = source.read_text()
            for before, after in changes:
                assert original.count(before) == 1 and before != after, (name, before)
                source.write_text(original.replace(before, after))
                total += 1
                label = f"{total}: {name} {before!r} -> {after!r}"
                caught = run(work)
                source.write_text(original)
                print("caught" if caught else "SURVIVED", label, flush=True)
                if not caught:
                    missed.append(label)
    print(f"{total-len(missed)}/{total} caught, {len(missed)} survived", *missed, sep="\n")
    if missed or total < 40:
        raise SystemExit(1)


def radio_tests(work):
    import asyncio
    import network

    # First prove all scenarios pass on the same setup without the change.
    asyncio.run(network.run(work))
    for case, before, after in [
        ("silent", "i < ATTEMPTS", "i < 1"),
        ("slow600", ".timeout_ms = LOGIN_MS", ".timeout_ms = 400"),
        ("no DHCP", "SESSION_MS * 1000", "SESSION_MS * 1300"),
    ]:
        try:
            asyncio.run(network.run(work, case, (before, after)))
        except network.RadioMismatch as exc:
            print(f"caught {before} -> {after}: {exc}", flush=True)
        else:
            raise AssertionError(f"survived {before} -> {after}")
    print("3/3 network faults caught")


if __name__ == "__main__":
    import sys
    if sys.argv[1:2] == ["--network"]:
        with tempfile.TemporaryDirectory() as tmp:
            radio_tests(Path(sys.argv[2] if len(sys.argv) > 2 else tmp).resolve())
    else:
        main()
