"""Compile one altered rule at a time. Only a failed assertion counts as a kill."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys
import tempfile

faults = {
    "zones": [
        *[(f"v {op} {n}", f"v {op[0]} {n}") for op, n in
          [("<=",750),(">=",950),("<=",1430),(">=",1550),("<=",2040),(">=",2230),("<=",2900)]],
        ("rail < 3100", "rail < 3099"), ("rail > 3480", "rail > 3481"),
        ("mv < 0", "mv < -1"), ("return a[4]", "return a[1]"),
        ("streak == 3", "streak == 2"), (">= 500", "> 500"),
        ("now - f->changed >= 500", "value == INVALID || now - f->changed >= 500"),
        ("line == SHORTED ||", ""), ("line == CUT ||", ""),
        ("line == INVALID", "line == UNKNOWN"), ("home && !z->home", "home && z->home"),
        ("!available", "available"), ("z->delay ?", "!z->delay ?"),
        ("z->kind == ALWAYS", "z->kind == UNUSED"),
    ],
    "panel": [
        ("state == AWAY ||", ""), ("state == HOME ||", ""),
        ("state == ENTRY", "state == OFF"), ("p->mode = OFF", "p->mode = HOME"),
        ("m->panel.mode = ALARM", "m->panel.mode = ENTRY"),
        ("m->panel.mode == ALARM) return", "m->panel.mode == OFF) return"),
        ("m->test = m->gate = m->light = 0", "m->test = 0"),
        ("p->mode == OFF && ready", "p->mode == OFF || ready"),
        ("p->home = a == ARM_HOME", "p->home = a == ARM_AWAY"),
        ("s->exit_s * 1000u", "s->exit_s * 999u"),
        ("s->entry_s * 1000u", "s->entry_s * 1001u"),
        ("p->mode = ENTRY", "p->mode = ALARM"),
        ("p->mode == EXITING ||", ""), ("p->mode == HOME)", "p->mode == ENTRY)"),
        ("p->trigger = zone", "p->trigger = 0"),
        ("ready && !m->gate", "ready"), ("now + s->gate_ms", "now + 1"),
        ("3600000", "360000"), ("m->light = 0;\n        break;", "m->light = 1;\n        break;"),
        ("now + 1000;", "now + 1001;"), ("now >= m->deadline", "now > m->deadline"),
        ("case DENIED:", "case DENIED: p->mode = OFF; break;"),
        ("m->panel.mode == OFF && now", "m->panel.mode == ALARM && now"), ("now < m->test", "now <= m->test"),
    ],
    "power": [
        ("350, 43", "500, 43"), ("(s->dc_only || s->deaf) &&", ""), ("s->rev_b && !s->deaf", "s->rev_b"), ("s->bat < 6600;", "false;"), ("== ADAPTER ? ADAPTER :", "== 9 ? 0 :"), ("1600, 106", "1850, 106"),
        ("!(s->pd1 & 64)", "!(s->pd1 & 8)"), ("response != 1", "response == 1"),
        ("i < 4", "i < 3"), ("i >= 6", "i >= 5"), ("1450, 76", "1450, 43"),
        ("v == 3", "v == 5"), ("v == 4", "v == 6"),
        ("held ? 12600 : 13400", "13900"), ("held ? 12600 : 13400", "13400"),
        ("held ? 12600 : 13400", "11000"), ("held ? 10800 : 11000", "11300"),
        ("v > 4 ||", ""), ("v >= 3 && (response", "v >= 4 && (response"), ("|| i < 4)) ? safe", ")) ? safe"),
        ("s->guarded &&", ""), ("? 433 : 415", "? 433 : 500"), ("? 433 : 415", "? 415 : 415"),
        ("? 672 : 685", "? 672 : 654"), ("? 672 : 685", "? 685 : 685"), ("s->ts >= 840 ||", ""), ("|| s->ts <= 90", ""),
        ("? 370 : 355", "? 355 : 355"), ("? 737 : 750", "? 750 : 750"),
        ("tested != PASSED ||", ""), ("s->look == WAKE ? 38 : 6", "s->look == WAKE ? 38 : 7"), ("1850, 1850", "1850, 1450"),
        ("> 450", "> 500"), ("s->sys < 5800", "s->sys <= 5800"),
        ("s->bat < 7000", "s->bat <= 7000"), ("s->bat >= 6600", "s->bat > 6600"),
        ("s->bat <= 8455", "s->bat < 8455"),         ("!(s->fault[0] & ~32) &&", ""), ("!(s->fault[1] & ~64)", "true"), ("!(s->fault[0] & ~32)", "!s->fault[0]"),
        ("!(s->fault[1] & ~64)", "!s->fault[1]"), ("!s->fault[0] && !s->fault[1] &&", "!s->fault[1] &&"), ("!s->fault[0] && !s->fault[1] &&", "!s->fault[0] &&"),
        # what a supply carries
        ("power >= 15000000", "power >= 9000000"), ("power >= 15000000", "power >= 16000000"), ("power >= 8000000", "power >= 7000000"),
        ("power >= 8000000", "power >= 9000000"), ("|| b.low || b.weak", "|| b.low"), ("b.weak < 2 &&", ""), ("s->ibus >= 0 &&", ""),
        ("good_since >= 5000", "good_since >= 500"), ("!(sane && p->held && s->bat < 6600)", "true"), ("!(sane && p->held && s->bat < 6600)", "!(sane && p->held)"),
        # is there a pack?
        ("s->ibat >= 50,", "s->ibat >= 20,"), ("s->ibat >= 50,", "s->ibat >= 60,"), ("(s->fault[0] & 32) ||", ""), ("(s->fault[1] & 64);", "false;"),
        ("!quiet || s->expired", "!quiet"), ("quiet && !alarm &&", "quiet &&"), ("now >= p->probe && ", ""),
        ("now - p->flow >= 60000", "now - p->flow >= 600000"), ("now >= p->wake &&", ""), ("now - p->low >= 30000", "now - p->low >= 3000"),
        ("p->since + 700", "p->since"), ("p->probe = now + PAUSE;", ""), ("if (p->woke) p->wake", "p->wake"), ("p->woke = false;", ""), ("s->raw < 8100", "s->raw < 8050"), ("s->raw < 8100", "s->raw <= 8100"), ("was->charge || p->full;", "was->charge;"),
        ("8100 : 8150", "8100 : 8149"), ("8100 : 8150", "8100 : 8151"), ("8100 : 8150", "8150 : 8150"), ("p->hold || p->full", "p->hold"), ("? WHOLE_DAY : PAUSE", "? PAUSE : PAUSE"), ("? WHOLE_DAY : PAUSE", "? WHOLE_DAY : WHOLE_DAY"),
        ("p->over && s->raw >= 5800", "false"), ("p->over && s->raw >= 5800", "s->raw >= 5800"), ("p->since + 2500", "p->since + 250"),
        ("!p->masked && s->raw >= 5800", "s->raw >= 5800"), ("(alarm || now", "(now"), ("if (over) next = SINK;\n        else", ""), ("2*HOUR", "3*HOUR"),
        ("now - p->since >= 5000", "now - p->since >= 50000"), ("now - p->flow >= 3000", "now - p->flow >= 300"),
        ("if (p->masked) s->bat = p->before;", ""), ("now < p->hold ||", ""), ("s->fault[0] &= ~32;", ""), ("s->fault[1] &= ~64;", ""),
        ("s->look == WAKE || (s->look", "(s->look"), ("s->look == REST && s->bat", "s->bat"), ("s->look == WAKE ? 38", "s->look == WAKE ? 6"),
        ("&& !alarm && !droop", "&& !droop"), ("!droop && temperature", "temperature"), ("tested != FAILED ||", "true ||"),
        ("since >= 500;", "since > 500;"), ("s->bat < p->baseline", "s->bat > p->baseline"),
    ],
    "source": [
        ("hi - lo <= 600", "hi - lo <= 6000"), ("10200 : 11000", "10200 : 10000"), ("14600 : 14300", "15500 : 14300"),
        ("since >= 500)", "since >= 600)"), ("(fed && usb < 3000)", "false"), ("lo < 3000 || (fed", "(fed"),
        ("now - a->last >= 60000", "false"), ("hi > 15500", "false"), ("fits >= 10000", "fits >= 20000"),
        ("lit >= 1500", "lit >= 3000"), ("if (!a->ok || fed)", "if (!a->ok || !fed)"), ("if (!a->ok) a->both = now;", ""),
        ("ADAPTER : usb >= 4000", "ADAPTER : usb >= 400"), ("if (a->wrong) return 4;", ""), ("if (feed == USB) return 4;", "if (feed == USB) return 8;"),
        (">= 100 ? 8 : 0", ">= 100 ? 12 : 0"), ("(on ? s->bell", "(!on ? s->bell"), ("!s->rev_b", "s->rev_b"), ("s->bell < 8000", "s->bell < 3000"), ("cut ? 5500 : 6000", "6000"), ("cut ? 500 : 400", "400"),
        ("fell >= 600000", "fell >= 60000"),
        ("&& !rests", ""), ("++a->poor < 3", "++a->poor < 1"), ("a->falls == 3", "a->falls == 9"), ("&& !a->wrong &&", "&&"), ("usb >= 4000;", "true;"),
    ],
    "messages": [
        ("counter <= *last", "counter < *last"), ("len != 5", "len != 4"),
        ("bytes[0] > 0x13", "bytes[0] > 0x14"), ("ms > 3000", "ms >= 3000"),
        ("now < ledger->time","false"), ("sum + ms > 33000","sum + ms > 36000"),
        ("!retained &&",""),("!duplicate &&",""),("offset == 0 &&",""),
        ("length == total &&",""),("!memchr(data, 0, length)","true"),
        ("!memcmp(topic, expected, topic_len)","true"),
        (r'payload_on\":\"1\",\"payload_off\":\"0', r'payload_on\":\"0\",\"payload_off\":\"1'),
        ("'OFF' if value_json.", "'ON' if value_json."),
        ("i >= 11) ?", "i > 11) ?"), ("CLEAR {{ value }}","DISARM {{ value }}"),
        ("now + 30000","now + 30001"), ("r->last == v.mode","true"),
    ],
    "outputs": [("900000", "910000"), ("300000", "310000"),
        ("600000", "600001"), ("86400000", "86400001"), ("i < 4", "i < 3"),
        ("rtc - j->rtc", "60000"), ("? 60000", "? 30000")],
    "log": [("40 : 12", "41 : 12"), ("40 : 12", "40 : 11"),
            ("old->reason == why && old->zone == zone", "false"), ("e->reason == TRIGGER ||", ""),
            ("seq != seq", "seq == seq")],
    "setup": [("n >= 6", "n >= 5"), ("n <= 8", "n <= 9"),
        ("&& !strcmp(s->ssid, stored->ssid)", ""), ("!strcmp(s->user, stored->user) &&", ""),
        ("&&\n        !strcmp(s->host, stored->host)", ""), ("&& s->dev_eui == stored->dev_eui", ""),
        ("(known && !*code)", "!*code"), ("strcpy(s->country, \"GB\")", "0"), ("if (*s == '\"' ||", "if ("), ("n+4 > cap", "n > cap")],
}

only = sys.argv[1:] # some groups by name, or all
with tempfile.TemporaryDirectory() as tmp:
    folder = Path(tmp)
    binary = folder / 'run'
    flags = ['cc', '-std=c11', '-Imain', '-O1']
    sources = [Path('main', k+'.c') for k in faults] + [Path('test/rules.c')]
    objects = {}
    for source in sources:
        obj = folder / (source.stem+'.o')
        subprocess.run(flags + ['-c', source, '-o', obj], check=True)
        objects[source.stem] = obj
    # Faults prove nothing unless the tests pass without them.
    subprocess.run(flags + [*objects.values(),'-lm','-o',binary],check=True)
    subprocess.run([binary],cwd=tmp,stdout=subprocess.DEVNULL,check=True)
    survivors = []
    total = 0
    for name, cases in faults.items():
        if only and name not in only: continue
        original = Path('main',name+'.c').read_text()
        def kill(number):
            old,new = cases[number]
            assert old in original, (name,old)
            mutant = folder / f'fault{number}.c'
            mutant.write_text(original.replace(old,new,1))
            subprocess.run(flags + [mutant] + [p for k,p in objects.items() if k != name] +
                           ['-lm','-o',f'{binary}{number}'],check=True)
            run = subprocess.run([f'{binary}{number}'], cwd=tmp, capture_output=True, timeout=30)
            return [] if run.returncode and b'assert' in run.stderr.lower() else [(name,old,new,run.returncode)]
        with ThreadPoolExecutor() as pool:
            for survivor in pool.map(kill, range(len(cases))):
                survivors += survivor
        total += len(cases)
        print(name, len(cases), flush=True)
    from host import build,shims
    shims(folder)
    more = {
        "web": ("web", [
            ('setup_network() && !strcmp(ip, "192.168.4.1")','setup_network()',9),
            ('strcmp(marker, "1")','false',9),
            ('time_ms() >= expires[fd]', 'false',9)]),
        "store": ("store", [
            ('*j = mirror;\n    else', '*j = mirror, j->until = 0;\n    else',31),
            ('if (outgoing) xQueueOverwrite', 'if (false) xQueueOverwrite',31)]),
        "auth": ("auth", [
            ("sizeof hash) == 0","1) == 0",8),
            ("b->retry > now","false",8),
            ("return &broker","return &web[0]",8),
            (" : b->delay * 2"," : b->delay",8),
            ("return &web[i]", "return &web[1]",8),
            ("20000, 32", "1000, 32",8)]),
        "guard": ("main", [
            ("!settings.port || view.setup ||", "view.setup ||",45),
            ("!settings.port || view.setup ||", "!settings.port ||",43),
            ("view.usb || view.mode == EXITING", "view.mode == EXITING",44),
            ("view.mode == EXITING || view.mode == ENTRY", "view.mode == ENTRY",48),
            ("view.mode == EXITING || view.mode == ENTRY", "view.mode == EXITING",49),
            ("journal.lost = origin + now;", "journal.lost = 0;",46),
            ("journal.lost >= 895000", "journal.lost > 895000",46),
            ("journal.lost = 0;", "(void)0;",47),
            *[("if (durable ||", f"if ((durable && view.mode != {mode}) ||",50)
              for mode in ("EXITING","AWAY","HOME","OFF")],
            ("view.tamper = journal.tamper;", "view.tamper = 0;",51),
            ("machine.panel = journal.panel;", "machine.panel = journal.panel; journal.until=0;",42),
            ("if (view.tamper) return 4;", "if (view.tamper) return 0;",32),
            ("if (xQueueReceive(receipts, &id, 0)) acknowledge(&journal, id);",
             "if (priority(&journal)) acknowledge(&journal, priority(&journal)->seq);",37),
            ("if (restart) {","if (false) {",35),
            ("view.rescue = now >=", "view.rescue = false && now >=",36),
            ("z.kind == ALWAYS ||", "false ||",33),
            ("if (lid == 7 ||", "if (",17),
            ("esp_task_wdt_add(NULL)", "0",17),
            ("esp_task_wdt_reset()", "0",17),
            (".trigger_panic = true",".trigger_panic = false",17),
            ("pdMS_TO_TICKS(20)", "pdMS_TO_TICKS(40)",17),
            ("view.floor = journal.floor;", "view.floor = s.valid && journal.floor;",22),
            ("s.sys < 6100", "s.sys < 5900",22),
            ("journal.floor = false;", "(void)0;",47),
            ("journal.pack_test = UNTESTED;\n        journal.floor", "journal.floor",47),
            ("    if ((journal.outage &&", "    if (s.valid && (journal.outage &&",54),
            ("now - blind >= 895000", "false",55),
            ("(blind && now", "(now",57),
            ("!available && !journal.shed", "!available",52),
            (" == CLOSED && !off)", " == CLOSED)",52),
            ("view.lines[i] == OPEN || off)", "view.lines[i] == OPEN)",62),
            ("view.warmth && view.warmth != IDLE", "false",56),
            ("(view.warmth == FINE || view.warmth == IDLE)", "true",56),
            ("(view.warmth == FINE || view.warmth == IDLE)", "!view.warmth",57),
            ("s.bat >= 8000", "false",57),
            (">= 14400000", ">= 14500000",57),
            ("!view.days ||", "",58),
            ("? 2 : left <= 7*day", "? 2 : 0",58),
            ("!left ? 2 :", "",58),
            ("journal.pack_test = before;", "(void)0;",59),
            ("(view.mains || journal.pack_test != FAILED)", "journal.pack_test != FAILED",63),
            ("(view.mains || journal.pack_test != FAILED)", "true",63),
            ("journal.pack_test = FAILED;", "(void)0;",59),
            ("baseline - view.bat > settings.sag_mv", "false",59),
            ("baseline - view.bat <= settings.recovery_mv", "true",59),
            ("now - start >= 3000 && !loaded", "false",59),
            ("settings.port ? now + 600000 : UINT64_MAX", "now + 600000",60),
            ("!view.floor && !wait", "!view.floor && view.pack && !wait",15),
            ("!power.budget.qualified && now < 3000", "!power.budget.qualified && now < 300000",81), ("!power.budget.qualified && now < 3000", "false",81),
            ("cold && !met && now < 3000", "false",83), ("cold && !met && now < 3000", "!met && now < 30000",83),
            ("power.budget.weak && !rung", "false && !rung",82), ("&& !rung && view.pending", "&& view.pending",84), ("&& view.pending && now - start", "&& now - start",84),
            ("now - start < 30000", "now - start < 300000",82),
            ("view.ibat <= -250", "view.ibat <= -500",59), ("view.ibat <= -250", "view.ibat <= -240",59), ("view.small = rang ? 1 : 2;", "view.small = 1;",59), ("view.small = rang ? 1 : 2;", "view.small = 2;",59), ("now - start >= 3000 && !loaded", "now - start >= 3000 && rang && !loaded",59),
            ("        view.small = 0;\n", "",59),
            ("s.valid && s.bat < 6000;", "s.bat < 6000;",76), ("if (!view.bell) view.cut = false;", "view.cut = false;",76),
            ("b.deficit && !view.sounding", "b.deficit",77),
            ("!settings.port && machine.panel.mode == ALARM", "false",78), ("!settings.port && machine.panel.mode == ALARM", "machine.panel.mode == ALARM",79),
            ("view.weak == 2 && view.bat < 7900", "false",80), ("view.weak == 2 && view.bat", "view.bat",80),
            ("& 0xffff;", "& 15;",64), ("if (sees && !wall) journal.walled", "if (sees && !(wall & 1)) journal.walled",67), ("view.magnet = journal.walled;", "",64),
            ("samples_seen == 3 && !asking", "samples_seen == 3",85),
            ("view.tamper &= ~(1u<<i); // switched", "// switched",86), ("journal.outage && view.bat < 6600", "false",87),
            ("view.setup && a == USB_ON", "a == USB_ON",88), ("|| lazy || atomic_load(&part);", "|| lazy;",91),
            ("if (live || again ||", "if (live ||",94), ("unsigned char fresh = 2;", "unsigned char fresh = 1;",94),
            ("if (!watches) return 9;", "",92), ("(!home || (z.home && z.kind != ALWAYS))", "(z.home && z.kind != ALWAYS)",92),
            ("(z.home && z.kind != ALWAYS)", "z.home",92), ("(z.home && z.kind != ALWAYS)", "(z.home || z.kind == ALWAYS)",92), ("watches |= z.kind &&", "watches |=",92),
            ("v.bat < 7600 ||", "",93), ("v.bat < 7600", "v.bat <= 7600",93), ("view.cut || bell_fault ||\n", "view.cut || journal.bell_failed ||\n",93), ("a == TEST_BELL && !view.setup", "false",88),
            ("{.panel.mode = ALARM, .service = true}", "{.service = true}",89), ("journal.due = origin + now + 30*day", "journal.due = now + 30*day",90), ("wall && !(s.valid && (s.deaf", "wall && !((s.deaf",85),
            ("now-start >= 100","now-start >= 500",4),
            ("    bool wake = changed","    if (view.bell) view.tx = false; bool wake = changed",10),
            ("view.tx = settings.port","view.tx = true || settings.port",40),
            ("now + 600000 :", "now + 1000 :",25),
            ("usb_end = now + 600000","usb_end = now + 6000000",12),
            ("usb_end = pair_end = 0","pair_end = 0",25),
            ("triple = now + 750", "triple = now + 500",24),
            ("record(&journal, BYPASS", "record(&journal, FAULT",24),
            ("s.fault[0] & ~4", "s.fault[0] & ~32",27),
            ("fault_since >= 3000", "fault_since >= 5000",26),
            ("fresh || edges","fresh",29),
            ("journal.bypass |= bit", "journal.bypass = 0",13),
            ("aux_retry = now + 30000", "aux_retry = now + 60000",14),
            ("if (aux_fault) view.tamper","if (0) view.tamper",14),
            ("if (view.cut || bell_fault)","if (0)",18),
            ("now + 400", "now",19),
            ("healthy >= 600000","healthy >= 601000",20),
            ("if (a == CLEAR) {", "if (0) {",20),
            ("power.sample.deaf || lazy", "lazy",73), ("power.sample.deaf || lazy", "power.sample.deaf",75),
            ("250 : 3000", "250 : 250",71), ("!b.qualified || view.sounding));", "!b.qualified));",74), ("!b.qualified || view.sounding));", "!b.qualified || machine.panel.mode == ALARM));",74),
            ("if (view.wall && machine.panel.mode == OFF) journal.walled = false;", "",67),
            ("if (!wall || !journal.walled) view.wall = false;", "if (!wall) view.wall = false;",67)]),
        "transport": ("net", [
            ('esp_wifi_set_country_code("01", true);', ';',23), ("esp_wifi_set_country_code(settings.country, false) != ESP_OK", "true",23),
            ("!= ESP_OK && desired == 1) return false;", "!= ESP_OK) return false;",23),
            ("esp_mqtt_client_subscribe_single(client, ha_commands, 1)", "1",23),
            (" || snapshot().rescue", "", 23),
            ("e->retain, e->dup", "false, e->dup",23),
            ("e->retain, e->dup", "e->retain, false",23),
            ("now - sent >= 5000","now - sent > 5000",23),
            ("id == inflight","id != inflight",23),
            ("v.tx && loop_alive()", "v.tx && !v.chirp && loop_alive()",23),
            ("body, 0, 0, false","body, 0, 1, false",23),
            ("inflight < 0 ? 1000", "inflight < 0 ? 30000",23),
            ("!atomic_load(&online)", "false",23),
            ("e->current_data_offset,", "0,",23)]),
        "drivers": ("board", [
            ("if (!release_bell) ESP_ERROR_CHECK(gpio_hold_dis(21));", "",1),
            ("gpio_hold_en(21)","0",1),
            ("level(21, v->bell)", "level(21, false)",1),
            ("gpio_get_level(44)", "false",1),
            ("v->chirp ? 128", "v->chirp ? 64",1),
            ("raw >= 4095", "raw > 4095",1),
            ("gpio_hold_en(38)", "0",1),
            ("phy_enable_pad(enabled)", "phy_enable_pad(true)",1)])}
    charger = [
        ("bus_read(0x6b, 0x0a, &cells, 1) && (cells >> 6) == 1 &&", "true &&"), ("* 11 * rail / 4096;", "* 11 * 3300 / 4096;"),
        ("s->bell = bell * 11 * rail", "s->bell = bell * 11 * 3300"), ("b.slow ? 6 : 4", "4"), ("b.slow ? 6 : 4", "6"),
        ("b.slow ? 12 : 60) && field(0x0e", "60) && field(0x0e"), ("sinks ? 0 : 0x40", "0"), ("sinks = !sinks;", ""),
        ("find_pack(&pack, s, &power.budget, alarm, now);", "s->bat = s->raw;"), ("st[4] & 15", "0"), ("st[3] & 14", "1"),
        ("s->deaf = rev_b;", "s->deaf = false;"), ("if (off == 8 && s->bat < 6600) off = 0;", ""), ("s->wall = pins & 32;", "s->wall = false;"), ("v.sounding || v.bell", "v.mode == ALARM || v.bell"), ("v.sounding || v.bell", "v.bell")]
    original = Path('main/charger.c').read_text()
    subprocess.run(['cc','-std=c11','-Imain','-Itest','-w','test/charger.c','main/charger.c','main/power.c','main/source.c','-o',folder/'charge'],check=True)
    subprocess.run([folder/'charge'],stdout=subprocess.DEVNULL,check=True)
    for old,new in charger if not only or 'charger' in only else []:
        assert old in original,old
        (folder/'charger_.c').write_text(original.replace(old,new,1))
        subprocess.run(['cc','-std=c11','-Imain','-Itest','-w','test/charger.c',folder/'charger_.c','main/power.c','main/source.c','-o',folder/'charge'],check=True)
        r=subprocess.run([folder/'charge'],capture_output=True,timeout=10)
        total+=1
        if r.returncode==0 or b'assert' not in r.stderr.lower(): survivors.append(('charger',old,new,r.returncode))
    print('charger',len(charger),flush=True)
    def try_one(job):
        fixture, name, old, new, case = job
        original=Path("main",name+".c").read_text()
        assert old in original,old
        with tempfile.TemporaryDirectory() as own:
            own=Path(own)
            shims(own)
            (own/(name+'.c')).write_text(original.replace(old,new,1))
            build(own,fixture)
            r=subprocess.run([own/fixture,str(case)],cwd=own,capture_output=True,timeout=40)
        if old == new: assert not r.returncode,(name,case,r.stderr)
        elif not r.returncode or b'assert' not in r.stderr.lower(): return [(name,old,new,r.returncode)]
        return []
    for fixture,(name,cases) in more.items():
        if only and name not in only: continue
        with ThreadPoolExecutor() as pool:
            # Every case has to pass untouched first.
            clean = [(fixture,name,'#include','#include',c) for c in sorted({c[2] for c in cases})]
            list(pool.map(try_one, clean))
            for survivor in pool.map(try_one, [(fixture,name,*c) for c in cases]): survivors += survivor
        total+=len(cases)
        print(name,len(cases),flush=True)
    print(total-len(survivors), 'of', total, 'caught by assertions')
    if survivors:
        raise SystemExit(str(survivors))
