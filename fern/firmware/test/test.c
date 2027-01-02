#include "settings.c"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void conversions(void)
{
    // SHT4x p. 11, CRC example.
    assert(crc8(0xbeef) == 0x92);
    uint8_t data[] = {0x66,0x66,0x93,0x80,0,0xa2};
    double t, rh;
    assert(air_decode(data, &t, &rh));
    assert(t == 25 && fabs(rh - 56.50095) < .00001);
    for (int bit = 0; bit < 48; ++bit) {
        data[bit/8] ^= 1 << (bit%8);
        assert(!air_decode(data, &t, &rh));
        data[bit/8] ^= 1 << (bit%8);
    }
    memset(data, 0, sizeof data);
    data[2] = data[5] = crc8(0);
    assert(air_decode(data, &t, &rh) && t == -45 && rh == 0);
    memset(data, 255, sizeof data);
    data[2] = data[5] = crc8(65535);
    assert(air_decode(data, &t, &rh) && t == 130 && rh == 100);

    // Vishay 84323 p. 5, 5581 counts at quarter gain.
    assert(round(lux(5581, 1, 1)) == 1658);
    assert(fabs(lux(5581, 1, 2) - 3316.697748) < .00001);
    assert(lux(1, 0, 1) == .5376 && lux(1, 2, 1) == .0672);
    assert(isnan(lux(65535, 0, 1)));
    assert(next_range(0,100) == 1 && next_range(1,100) == 2);
    assert(next_range(0,101) == -1 && next_range(1,101) == -1);
    assert(next_range(2,1488) == -1 && next_range(2,1489) == 0);
    assert(next_range(1,65535) == 0 && next_range(0,65535) == -1);

    assert(battery(0) == 0 && battery(3600) == 0 && battery(3650) == 10);
    assert(battery(3700) == 20 && battery(3850) == 50 && battery(4000) == 80);
    assert(battery(4100) == 90 && battery(4200) == 100 && battery(5000) == 100);
    for (int i = 2500; i < 4400; ++i) assert(battery(i) <= battery(i+1));
    assert(lux(40655,0,1) < 100000 && isnan(lux(40656,0,1)));
    assert(isnan(lux(65534,0,1)));
    assert(lux(1,1,1) == .2688);
    double captures[] = {1002,1001,999,1000,998};
    Settings s = {.dry = endpoint(captures)};
    assert(s.dry.value == 1000 && s.dry.spread == 4 && isnan(moisture(&s, 900, 4000)));
    s.wet = (Endpoint){950,10,true};
    assert(!calibrated(&s));
    s.wet.spread = 9;
    assert(calibrated(&s) && moisture(&s,975,4000) == 50);
    assert(moisture(&s,800,4000) == 100 && moisture(&s,1050,4000) == 0);
    s.wet.value++;
    assert(!calibrated(&s));
    s = (Settings){.resistive=true, .dry={.2,.002,true}, .wet={.215,0,true}};
    assert(calibrated(&s) && fabs(moisture(&s,830,4000)-50) < .001);
    s.wet.value = .21499;
    assert(!calibrated(&s));
    captures[4] = NAN;
    assert(!endpoint(captures).set);
}

static void dividers(void)
{
    assert(pack_mv(-1,0,0) == -1 && pack_mv(704,0,0) == -1 && pack_mv(1240,0,0) == -1);
    assert(pack_mv(705,0,0) == 2503 && pack_mv(1239,0,0) == 4398);
    for (int bat = 2503; bat <= 4398; ++bat)
        assert(abs(pack_mv(round(bat*200/710.), 0, 0) - bat) <= 2);
    // A meter found 3450 at 3500 mV and 4250 at 4200 mV.
    assert(pack_mv(972,3450,4250) == 3500 && pack_mv(1197,3450,4250) == 4199);
    assert(pack_mv(1085,3450,4250) == 3851);
    // Marks out of range change nothing. A result outside the window is refused.
    assert(pack_mv(1000,3299,4200) == 3550 && pack_mv(1000,3701,4200) == 3550);
    assert(pack_mv(1000,3500,3999) == 3550 && pack_mv(1000,3500,4401) == 3550);
    assert(pack_mv(1000,0,4200) == 3550 && pack_mv(1239,3300,4000) == -1);
    // This firmware on revision B, which halves BAT: no voltage and no correction may pass.
    const int marks[][2] = {{0,0},{3300,4000},{3300,4400},{3700,4000},{3700,4400},{3500,4200}};
    for (int bat = 2500; bat <= 4400; ++bat) {
        for (size_t i = 0; i < sizeof marks/sizeof marks[0]; ++i) {
            Cycle c = {0};
            int mv = pack_mv(bat/2, marks[i][0], marks[i][1]);
            assert(mv == -1 && protect(&c,0,mv,false) == INVALID_BAT);
        }
    }
}

static void soil_on_usb(void)
{
    assert(isnan(believable(0,true)) && isnan(believable(4.99,true)) && believable(5,true) == 5);
    assert(believable(54,true) == 54 && believable(0,false) == 0 && believable(4.99,false) == 4.99);
    assert(isnan(believable(NAN,true)) && isnan(believable(NAN,false)));
}

static int values[2], reads;
static int read_mv(void)
{
    assert(reads < 2);
    return values[reads++];
}

static void power(void)
{
    Cycle c = {.next=PERIOD};
    assert(protect(&c,0,3700,false) == READY && !c.low);
    assert(protect(&c,0,3699,false) == READY && c.low);
    assert(flashes(&c,READY,true,true) == 3 && !flashes(&c,READY,false,false));
    assert(protect(&c,0,3600,false) == READY);
    assert(protect(&c,0,3599,false) == LIMITED);
    assert(protect(&c,0,3699,false) == LIMITED);
    assert(protect(&c,0,3700,false) == READY);
    assert(protect(&c,0,3800,false) == READY && c.low);
    assert(protect(&c,0,3801,false) == READY && !c.low);
    assert(flashes(&c,READY,true,true) == 1 && flashes(&c,READY,true,false) == 2);
    assert(protect(&c,0,3300,false) == LIMITED);
    assert(protect(&c,0,3299,false) == EMPTY && !flashes(&c,EMPTY,true,false));
    for (int i = 0; i < 5; ++i) {
        values[0] = (int[]){-1,2499,3299,3699,4401}[i];
        values[1] = 3850;
        reads = 0;
        assert(checked_battery(read_mv) == 3850 && reads == 2);
    }
    reads = 0;
    values[0] = 3700;
    assert(checked_battery(read_mv) == 3700 && reads == 1);
    assert(protect(&c,0,2500,false) == EMPTY);
    assert(protect(&c,0,-1,false) == INVALID_BAT && protect(&c,0,4401,false) == INVALID_BAT);
    assert(protect(&c,0,2499,false) == INVALID_BAT);
    Sleep invalid = sleep_plan(&c,0,INVALID_BAT);
    assert(invalid.ms == 10800000 && !invalid.key && invalid.cable);
    assert(!flashes(&c,INVALID_BAT,true,false));
    Sleep p = sleep_plan(&c,0,EMPTY);
    assert(p.cable && !p.key && !p.ms);
    assert(cable_change(&c,1,true) && !cable_change(&c,2,true));
    invalid = sleep_plan(&c,0,INVALID_BAT);
    assert(invalid.ms == 10800000 && !invalid.key && !invalid.cable);
    p = sleep_plan(&c,0,EMPTY);
    assert(!p.cable && !p.key && p.ms == 3600000 && !flashes(&c,READY,true,true));
    p = sleep_plan(&c,0,READY);
    assert(p.key && !p.cable && p.ms == 60000);
    c.locked = true;
    p = sleep_plan(&c,0,READY);
    assert(!p.key && p.ms == 30000);
    assert(sleep_plan(&c,PERIOD-1,READY).ms == 1);
    assert(!cable_change(&c,200,false) && c.air_after == PERIOD+200);
    assert(!cable_change(&c,500,false) && c.air_after == PERIOD+200);
    assert(protect(&c,100,4400,true) == LIMITED);
    assert(protect(&c,3600099,3800,false) == LIMITED);
    assert(protect(&c,3600100,3749,false) == LIMITED);
    assert(protect(&c,3600100,3750,false) == READY);
}

static void timing(void)
{
    assert(SESSION_MS == 6100 && STOP_MARGIN_MS == 650 && JOIN_MS == 2200);
    assert(ATTEMPTS == 2 && LOGIN_MS == 2000 && RECONNECT_MS == 100);
    Cycle fault = {0};
    for (unsigned i = 1; i <= 6; ++i) {
        uint64_t when = UINT32_MAX + (uint64_t)i * 900000;
        fault_pause(&fault, when);
        unsigned failures = i > 4 ? 4 : i;
        assert(fault.next == when + 900000 && fault.failures == failures);
        assert(fault.skip == (1u << (failures-1))-1 && fault.error == RESET_FAULT);
        assert(!scheduled(&fault, when+899999));
    }
    Key k = {0};
    key_update(&k,0,true);
    key_update(&k,19,false);
    key_update(&k,40,false);
    assert(!k.down && !k.event);
    uint32_t start = UINT32_MAX-1000;
    key_update(&k,start,true);
    key_update(&k,start+20,true);
    key_update(&k,start+4999,true);
    assert(k.down && !k.event);
    key_update(&k,start+5000,true);
    assert(k.event == HOLD && k.locked);
    k.event = NONE;
    key_update(&k,start+30000,true);
    key_update(&k,start+30100,false);
    key_update(&k,start+30120,false);
    assert(!k.locked && !k.event);
    key_update(&k,40000,true);
    key_update(&k,40020,true);
    key_update(&k,44999,false);
    key_update(&k,45019,false);
    assert(k.event == TAP);

    uint64_t now = UINT32_MAX - 500;
    Cycle c = {.next=now+500,.seq=UINT32_MAX,.session=1};
    assert(!scheduled(&c,now) && eligible(&c,false,true));
    sampled(&c,false,1);
    assert(c.session != 1 && c.seq == 1 && c.next == now+500);
    now += 500;
    assert(scheduled(&c,now) && !scheduled(&c,now));
    assert(c.next == now+PERIOD);
    c.skip = 7;
    assert(scheduled(&c,now+4*PERIOD+501) && c.next == now+5*PERIOD);
    assert(!eligible(&c,true,false) && c.skip == 3);
    assert(eligible(&c,false,true) && c.skip == 3);
    reported(&c,true);
    assert(!c.skip);
    for (int i = 0; i < 95; ++i) sampled(&c,true,0);
    assert(!c.discovery);
    sampled(&c,true,0);
    assert(c.discovery);
}

static void month(void)
{
    Cycle c = {.next=4200000000ULL};
    int ok = 0, failed = 0, skipped = 0, retry = 0, interval = 1;
    double charge = 0;
    for (int i = 0; i < 30*96; ++i) {
        uint64_t slot = 4200000000ULL + (uint64_t)i * PERIOD;
        assert(!scheduled(&c, slot-1) && scheduled(&c,slot+300));
        assert(sleep_plan(&c,slot+3000,READY).ms == PERIOD-3000);
        sampled(&c,true,0);
        assert(c.seq == (unsigned)i+1);
        charge += 54;
        bool down = (96 <= i && i < 384) || (1200 <= i && i < 1210) ||
                    (2000 <= i && i < 2496);
        bool attempt = eligible(&c,true,false);
        assert(attempt == (i >= retry));
        if (!attempt) {
            ++skipped;
            charge += 19.6;
            continue;
        }
        reported(&c,!down);
        if (down) {
            ++failed;
            retry = i + interval;
            if (interval < 8) interval *= 2;
            charge += 19.6 + 7*100 + .25*30;
        } else {
            ++ok;
            interval = 1;
            charge += 180.6;
        }
    }
    assert(ok == 2067 && failed == 108 && skipped == 705 && fabs(charge - 621165) < .1);
    assert(charge/3600 < 350);
    fprintf(stderr, "30 days simulated: %d modeled successes, %d failures, %d skips, %.2f mAh modeled\n",
            ok, failed, skipped, charge/3600);
}

#define BASE "action=save&nonce=abc&mode=sen&ssid=Pot+plant&pass=12345678&host="
#define END "&port=&user=owner&password=a%3D%26%2B&name=Fern"
static void forms(void)
{
    Settings saved = {0}, draft = {0};
    const char *valid = BASE "broker.home" END;
    assert(parse_form(valid,strlen(valid),"abc",&saved,&draft) == SAVE);
    assert(!strcmp(draft.ssid,"Pot plant") && !strcmp(draft.password,"a=&+") && draft.port == 1883);
    assert(!strcmp(draft.name,"Fern") && !strcmp(draft.pass,"12345678"));
    assert(!strcmp(draft.user,"owner") && !strcmp(draft.host,"broker.home"));
    saved = draft;
    assert(store_settings(&draft));
    Settings loaded = {0};
    assert(load_settings(&loaded) && !memcmp(&loaded,&saved,sizeof loaded));
    const char *bad[] = {"", "&", "abc", "nonce=abc&action=cancel&",
        BASE "host" END "&name=x", BASE "h" END "&extra=x", BASE "h" END "%00",
        BASE "h" END "%", BASE "h" END "%0", BASE "h" END "%0a", BASE "h" END "%xx",
        BASE "h" END "%FF", BASE "h" END "123456789012345678901234567890123456789012345678",
        BASE "-bad" END, BASE "x..y" END, BASE "1.2.3.256" END, BASE "10.0.0" END,
        BASE "host:1883" END, BASE "x/" END, BASE "mqtt%3A%2F%2Ffoo" END,
        BASE "x&port=65536&name=x&user=&password=", BASE "x&port=65537&name=x&user=&password=",
        BASE "x&port=99999&name=x&user=&password=", BASE "x&port=000001&name=x&user=&password=",
        BASE "x" END "%C0%80", BASE "x" END "%ed%a0%80", BASE "x" END "%C3",
        BASE "x" END "%e0%80%80", BASE "x" END "%f4%90%80%80", BASE "x" END "%C2%80", BASE "x&port=-1&name=x&user=&password=",
        BASE "x&port=0&name=x&user=&password=", BASE "x&port=1a&name=x&user=&password=",
        "action=save&nonce=abc&mode=sen&ssid=new&pass=&host=x" END,
        "action=save&nonce=abc&mode=sen&ssid=q&pass=1234567&host=x" END,
        "action=save&nonce=abc&mode=sen&ssid=123456789012345678901234567890123&pass=12345678&host=x" END,
        "action=wet&nonce=abc&mode=res"};
    for (size_t i=0; i<sizeof bad/sizeof bad[0]; ++i) {
        assert(parse_form(bad[i],strlen(bad[i]),"abc",&saved,&draft) == INVALID);
        assert(!memcmp(&saved,&draft,sizeof draft));
    }
    assert(parse_form(valid,strlen(valid),"wrong",&saved,&draft) == STALE);
    assert(!memcmp(&draft,&saved,sizeof draft));
    const char *utf = "action=save&nonce=abc&mode=sen&ssid=B%C3%BCro&pass=12345678"
                      "&host=broker&port=1&name=Gr%C3%BCn&user=&password=";
    assert(parse_form(utf,strlen(utf),"abc",&saved,&draft) == SAVE);
    assert(!strcmp(draft.name,"Grün") && !strcmp(draft.ssid,"Büro") && draft.port == 1);
    Message cfg;
    assert(discovery(&cfg,"aabbccdd03af",draft.name,0) && strstr(cfg.body, "Grün"));
    const char *changes[] = {
        BASE "other.home&port=1883&user=owner&password=&name=New",
        BASE "broker.home&port=1884&user=owner&password=&name=New",
        BASE "broker.home&port=1883&user=new&password=&name=New"};
    for (unsigned i=0; i<3; ++i) {
        assert(parse_form(changes[i],strlen(changes[i]),"abc",&saved,&draft) == SAVE);
        assert(!*draft.password && *draft.user);
    }
    const char *keep = "action=save&nonce=abc&mode=sen&ssid=Pot+plant&pass=&host=broker.home"
                       "&port=1883&user=owner&password=&name=New";
    assert(parse_form(keep,strlen(keep),"abc",&saved,&draft) == SAVE);
    assert(!strcmp(saved.pass,draft.pass) && !strcmp(saved.password,draft.password));
    assert(!strcmp(draft.name,"New") && draft.port == 1883);
    draft.dry = (Endpoint){500,0,true};
    const char *clear = BASE "10.0.0.1&port=65535&user=x&password=&name=Fern&clear=1";
    assert(parse_form(clear,strlen(clear),"abc",&saved,&draft) == SAVE);
    assert(draft.port == 65535 && !*draft.user && !*draft.password && draft.dry.set);
    assert(store_settings(&draft) && load_settings(&loaded));
    assert(loaded.dry.set && loaded.dry.value == 500 && !loaded.wet.set);
    assert(!*loaded.user && !*loaded.password && loaded.port == 65535);
    const char *dry = "action=dry&nonce=abc&mode=res";
    assert(parse_form(dry,strlen(dry),"abc",&saved,&draft) == DRY && !draft.dry.set && draft.resistive);
    draft.dry = (Endpoint){.1,.001,true};
    const char *wet = "action=wet&nonce=abc&mode=res";
    assert(parse_form(wet,strlen(wet),"abc",&saved,&draft) == WET && draft.dry.set);
    char buf[BODY_SIZE];
    memset(buf, 'A', sizeof buf);
    assert(parse_form(buf,sizeof buf,"abc",&saved,&draft) == INVALID);
    for (size_t i = 0; i < strlen(valid); ++i) {
        memcpy(buf,valid,strlen(valid));
        buf[i] = 0;
        assert(parse_form(buf,strlen(valid),"abc",&saved,&draft) == INVALID);
        parse_form(valid,i,"abc",&saved,&draft);
    }
}

static void limits(void)
{
    Settings saved = {0}, draft = {0};
    char body[BODY_SIZE], field[130];
    memset(field, 'Q', sizeof field);
    field[129] = 0;
    for (int extra = -1; extra < 6; ++extra) {
        int n = snprintf(body, sizeof body,
                         "nonce=abc&action=save&mode=sen&ssid=%.*s&pass=%.*s"
                         "&host=%.63s.%.63s.%.63s.%.*s&port=1&user=%.*s&password=%.*s&name=%.*s",
                         32+(extra==0), field, 63+(extra==1), field,
                         field, field, field, 61+(extra==2), field, 64+(extra==3), field,
                         128+(extra==4), field, 48+(extra==5), field);
        assert(n > 0 && (size_t)n < sizeof body);
        assert(parse_form(body,n,"abc",&saved,&draft) == (extra < 0 ? SAVE : INVALID));
    }
    assert(strlen(draft.host) == 253 && strlen(draft.name) == 48);
    Message m;
    memset(draft.name, '"', 48);
    assert(discovery(&m,"ffffffffffff",draft.name,7));
    assert(!discovery(&m,"ffffffffffff",draft.name,ENTITIES));
    assert(!discovery(&m,field,draft.name,0));
    const char *cancel = "nonce=abc&action=cancel";
    assert(parse_form(cancel,strlen(cancel),"abc",&saved,&draft) == CANCEL);
    uint32_t seed = 314159;
    for (int trial = 0; trial < 5000; ++trial) {
        size_t len = 1 + seed % sizeof body;
        for (size_t i = 0; i < len; ++i) {
            seed = seed * 1664525u + 1013904223u;
            body[i] = seed >> 24;
        }
        assert(parse_form(body,len,"abc",&saved,&draft) == INVALID);
    }
}

// What comes back from flash is the last complete record, or nothing.
static void storage(void)
{
    Settings old = {.ssid="net", .pass="12345678", .host="broker", .port=1883, .name="Old"};
    Settings new = old, got;
    strcpy(new.name, "New");
    writes = 0;
    assert(store_settings(&old) && writes == 1 && stored_size == sizeof(Record));
    full = true;
    assert(!store_settings(&new));
    full = false;
    assert(load_settings(&got) && !strcmp(got.name, "Old"));
    for (size_t i = 0; i < offsetof(Record, crc) + 4; ++i) {
        committed[i] ^= 1;
        assert(!load_settings(&got));
        committed[i] ^= 1;
    }
    Record r = {.version = 2, .data = old};
    r.crc = checksum(&r);
    memcpy(committed, &r, sizeof r);
    assert(!load_settings(&got));

    marks[0] = 3450;
    marks[1] = 4250;
    load_settings(&got);
    assert(corrected_mv(972) == 3500 && corrected_mv(1197) == 4199);
    char key[17];
    marks[0] = marks[1] = low = high = 0;
    assert(!setup_key(key));
    const char *bad[] = {"", "0123456789abcde", "0123456789abcdefg", "0123456789abcde "};
    for (int i = 0; i < 4; ++i) {
        identity = bad[i];
        assert(!setup_key(key));
    }
    identity = "0123456789abcdef";
    assert(setup_key(key) && !strcmp(key, identity));
}

static bool broker(void *arg, const Message *m, int qos, bool retain)
{
    assert(qos == 1 && retain);
    if (arg) return --*(int *)arg != 0;
    printf("%s\t%s\n",m->topic,m->body);
    return true;
}

static void messages(void)
{
    const char id[] = "aabbccdd03af", name[] = "Pot \"A\" \\ south";
    Cycle c = {.discovery=true,.session=0x123,.seq=42};
    Sample s = {.soil=870,.pct=54,.temp=22.5,.rh=51.2,.light=432.8,.raw=805,.bat=3850,.rssi=-61};
    for (int i=1; i<=11; ++i) {
        int n=i;
        assert(!send_report(broker,&n,&c,&s,id,name));
        assert(c.discovery == (i <= 10) && n == 0);
    }
    c.discovery=true;
    assert(send_report(broker,NULL,&c,&s,id,name) && !c.discovery);
    c.low = true;
    s=(Sample){.ts=1800000001,.bat=3650,.raw=5581,.range=1,.light=lux(5581,1,1),
               .probe=ZERO,.soil=0,.temp=-3.26,.rh=76.18,.rssi=-80};
    assert(send_report(broker,NULL,&c,&s,id,name));
    s.raw=1;
    s.range=2;
    s.light=lux(1,2,1);
    assert(send_report(broker,NULL,&c,&s,id,name));
    s.raw=50000;
    s.range=0;
    s.light=lux(50000,0,1);
    assert(send_report(broker,NULL,&c,&s,id,name));
    c.low=false;
    c.usb=true;
    s=(Sample){.ts=1800000000,.bat=4100,.raw=65535,.air_inhibit=true,
               .probe=UNSTABLE,.soil=250,.uncalibrated=true};
    assert(send_report(broker,NULL,&c,&s,id,name));
    s=(Sample){.ts=1800000900,.bat=4150,.raw=805,.light=432.8,.air_inhibit=true,
               .probe=GOOD,.soil=1450,.pct=3,.rssi=-61};
    assert(send_report(broker,NULL,&c,&s,id,name));
    s.soil=870;
    s.pct=54;
    assert(send_report(broker,NULL,&c,&s,id,name));
    c.usb=false;
    s.soil=1450;
    s.pct=3;
    s.bat=3850;
    assert(send_report(broker,NULL,&c,&s,id,name));
    s=(Sample){.bat=-1,.raw=-1,.rh=NAN,.temp=NAN,.probe=FAILED};
    assert(send_report(broker,NULL,&c,&s,id,name));
}

int main(void)
{
    conversions();
    dividers();
    soil_on_usb();
    power();
    timing();
    month();
    forms();
    limits();
    storage();
    messages();
    return 0;
}
