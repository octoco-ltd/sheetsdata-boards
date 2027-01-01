#include "rules.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const Settings config = {.entry_s = 10, .exit_s = 30, .gate_ms = 500};

static void table(void)
{
    // Rows follow Mode, columns follow Action. Delays have not expired yet.
    static const Mode expected[][TEST_BELL+1] = {
        {OFF,EXITING,EXITING,OFF,OFF,OFF,OFF,ALARM,OFF,OFF,OFF,OFF,OFF,OFF},
        {EXITING,EXITING,EXITING,OFF,EXITING,EXITING,EXITING,ALARM,ALARM,EXITING,EXITING,EXITING,EXITING,EXITING},
        {AWAY,AWAY,AWAY,OFF,AWAY,ENTRY,ALARM,ALARM,ALARM,AWAY,AWAY,AWAY,AWAY,AWAY},
        {HOME,HOME,HOME,OFF,HOME,ENTRY,ALARM,ALARM,ALARM,HOME,HOME,HOME,HOME,HOME},
        {ENTRY,ENTRY,ENTRY,OFF,ENTRY,ENTRY,ALARM,ALARM,ALARM,ENTRY,ENTRY,ENTRY,ENTRY,ENTRY},
        {ALARM,ALARM,ALARM,OFF,ALARM,ALARM,ALARM,ALARM,ALARM,ALARM,ALARM,ALARM,ALARM,ALARM}
    };
    for (int i = OFF; i <= ALARM; ++i) {
        for (int a = TICK; a <= TEST_BELL; ++a) {
            Machine m = {.panel = {.mode = i, .trigger = 8}, .deadline = 1000};
            step(&m, &config, a, 3, true, 100);
            assert(m.panel.mode == expected[i][a]);
            assert((m.gate != 0) == (a == GATE));
            assert((m.light != 0) == (a == LIGHT_ON));
            assert((m.test != 0) == (a == TEST_BELL && i == OFF));
            if (i == ALARM) assert(m.panel.trigger == 8);
            if (m.panel.mode == ALARM && i != ALARM) assert(m.panel.trigger == 3);
        }
    }
    for (int home = 0; home < 2; ++home) {
        Machine m = {0};
        Action a = home ? ARM_HOME : ARM_AWAY;
        step(&m, &config, a, 0, false, 1);
        assert(m.panel.mode == OFF);
        step(&m, &config, a, 0, true, 10);
        step(&m, &config, TICK, 0, true, 30009);
        assert(m.panel.mode == EXITING);
        step(&m, &config, TICK, 0, true, 30010);
        assert(m.panel.mode == (home ? HOME : AWAY));
        step(&m, &config, DELAYED, 5, true, 31000);
        step(&m, &config, DELAYED, 1, true, 40999);
        assert(m.panel.mode == ENTRY && m.panel.trigger == 5);
        step(&m, &config, TICK, 0, true, 41000);
        assert(m.panel.mode == ALARM && m.panel.trigger == 5);
    }
    Machine m = {0};
    step(&m, &config, GATE, 0, true, 1);
    assert(m.gate == 501);
    step(&m, &config, GATE, 0, true, 500);
    assert(m.gate == 501);
    step(&m, &config, LIGHT_ON, 0, true, 501);
    assert(!m.gate && m.light == 3600501);
    step(&m, &config, LIGHT_OFF, 0, true, 502);
    assert(!m.light);
    step(&m, &config, TEST_BELL, 0, true, 1000);
    assert(bell_allowed(&m, 1999) && !bell_allowed(&m, 2000));
    step(&m, &config, ARM_HOME, 0, true, 2010);
    step(&m, &config, RESET, 0, true, 2020);
    step(&m, &config, TICK, 0, false, 2021);
    assert(m.panel.mode == HOME);
    step(&m, &config, DELAYED, 1, false, 2022);
    step(&m, &config, RESET, 0, false, 2023);
    step(&m, &config, TICK, 0, false, 2024);
    assert(m.panel.mode == ALARM);
}

static uint32_t random_word(void)
{
    static uint32_t x = 314159;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return x;
}

static void random_walk(void)
{
    Machine m = {0};
    Journal j = {0};
    uint64_t now = 0, started = 0;
    unsigned alarms = 0;
    for (int i = 0; i < 1000000; ++i) {
        now += 1 + random_word()%10000;
        Mode was = m.panel.mode;
        Action a = random_word() % (TEST_BELL+1);
        if (was == ALARM && a == DISARM && random_word()%20) a = DENIED;
        uint8_t spent = m.panel.spent;
        unsigned zone = 1+random_word()%8;      // drawn one after the other: C leaves the order of a call's arguments open
        bool ready = random_word()&1;
        step(&m, &config, a, zone, ready, now);
        if (a == RESET) {
            assert(!m.gate && !m.light && !m.test && m.panel.spent == spent);

        }
        if (was != OFF && a != DISARM) assert(m.panel.mode != OFF);
        if (a == DENIED && was == ALARM) assert(m.panel.mode == ALARM);
        if (guarded(was) && a == INSTANT) assert(m.panel.mode == ALARM);
        if (m.panel.mode == ALARM && was != ALARM) {
            started = now;
            ++alarms;
        }
        j.panel = m.panel;
        bool bell = siren_window(&j, false, now);
        if (guarded(was) && a == INSTANT) assert(bell);
        if (bell && m.panel.mode == ALARM) assert(now-started < 900000);
        assert(m.panel.spent <= 15);
    }
    assert(alarms > 1000);
    printf("1,000,000 transitions, %u new alarms\n", alarms);
}

static void timeout(void)
{
    Journal j = {.panel.mode=ALARM};
    assert(siren_window(&j,true,0));
    for (int i=1;i<=20;i++) {
        j.clock=(i-1)*1000;
        j.rtc=100+j.clock;
        uint64_t now=resume_clock(&j,j.rtc+1000,true);
        assert(now==i*1000u && siren_window(&j,false,now));
        assert(resume_clock(&j,0,false)==j.clock+60000);
    }
    assert(siren_window(&j,false,899999));
    assert(!siren_window(&j,false,900000));
    assert(!siren_window(&j,true,1499999));
    assert(siren_window(&j,true,1500000));
    j.repeats[0]=0;j.until=j.quiet=900000;
    uint64_t t=2099999;
    for(int i=0;i<4;i++,t+=900000){
        assert(siren_window(&j,true,t));
        assert(siren_window(&j,true,t+299999));
        assert(!siren_window(&j,false,t+300000));
    }
    assert(!siren_window(&j,true,t));
    assert(siren_window(&j,true,2099999+86400000));
}

static double factor(int mask, int bit) { return mask & (1<<bit) ? 1.01 : .99; }

static void zones(void)
{
    for (int n = -1; n <= 2901; ++n) {
        Line expected = n < 0 || n > 2900 ? INVALID : n <= 750 ? SHORTED :
            n >= 950 && n <= 1430 ? CLOSED : n >= 1550 && n <= 2040 ? OPEN :
            n >= 2230 ? CUT : UNKNOWN;
        assert(classify(n, 3300) == expected);
    }
    assert(classify(1200,3099) == INVALID && classify(1200,3481) == INVALID);
    for (int mask = 0; mask < 2048; ++mask) {
        double up = 4700*factor(mask,0), down = 15000*factor(mask,1);
        double series = 1000*factor(mask,2), bias = 22000*factor(mask,3)*90e-6;
        double end = 2200*factor(mask,4), parallel = 6800*factor(mask,5);
        int rail = mask&64 ? 3100 : 3480;
        int measured = rail + (mask&128 ? 35 : -35);
        if (measured < 3100 || measured > 3480) {
            assert(classify(1200,measured) == INVALID);
            rail = measured < 3100 ? 3135 : 3445;
            measured = rail + (mask&128 ? 35 : -35);
        }
        double wire = mask&256 ? 30 : 0;
        double paths[] = {0,wire,wire+end,wire+end+parallel,mask&512 ? 1e6 : 1e12};
        for (Line state = SHORTED; state <= CUT; ++state) {
            double h = 1/(1/up + 1/down + 1/(series+paths[state]));
            int pin = lround(rail*h/up + (mask&1024 ? 1 : -1)*(h*.01+bias+50+40));
            int noisy[9] = {0,pin,2900,pin,pin,0,pin,2900,pin};
            assert(classify(median(noisy), measured) == state);
        }
    }
    Filter f = {0};
    assert(filter(&f, CLOSED, 0) == UNKNOWN);
    assert(filter(&f, CLOSED, 20) == UNKNOWN);
    assert(filter(&f, CLOSED, 40) == CLOSED);
    for (int i = 0; i < 25; ++i) assert(filter(&f, i%2 ? OPEN : UNKNOWN, 60+i*20) == CLOSED);
    assert(filter(&f, UNKNOWN, 560) == INVALID);
    for (int i = 0; i < 3; ++i) filter(&f, OPEN, 580+20*i);
    assert(f.stable == OPEN && filter(&f, INVALID, 640) == OPEN);
    assert(filter(&f, INVALID, 660) == OPEN);
    assert(filter(&f, INVALID, 680) == INVALID);
    for (int i = 0; i < 32; ++i) {
        Zone z = {.kind=i%4,.home=!!(i&4),.delay=!!(i&8)};
        bool available = i&16;
        for (int home = 0; home < 2; ++home) {
            assert(sense(&z, CUT, available, home) == (z.kind ? TAMPER : TICK));
            assert(sense(&z, SHORTED, available, home) == (z.kind ? TAMPER : TICK));
            assert(sense(&z, INVALID, available, home) == (z.kind ? TAMPER : TICK));
            assert(sense(&z, CLOSED, available, home) == TICK);
            Action expect = z.kind == ALWAYS ? ROUND_CLOCK :
                !z.kind || (home && !z.home) || (z.kind == MOTION && !available) ?
                TICK : z.delay ? DELAYED : INSTANT;
            assert(sense(&z, OPEN, available, home) == expect);
        }
    }
}

static void supplies(void)
{
    Sample s = {.valid=true,.guarded=true,.usb=true,.pd1=0x48,.pd0=0x44,.status=9,
                .bat=8000,.sys=7900,.ts=560,.bus=15000};
    Supply p = {0};
    assert(!budget(&p,&s,0,false,PASSED).qualified);
    s.at = 499;
    assert(!budget(&p,&s,499,false,PASSED).qualified);
    assert(budget(&p,&s,500,false,PASSED).charge);
    assert(!budget(&p,&s,500,true,PASSED).charge);
    assert(!budget(&p,&s,500,false,FAILED).charge);
    Budget fresh = budget(&p,&s,500,false,UNTESTED);
    assert(fresh.charge && fresh.slow && !budget(&p,&s,500,false,PASSED).slow);
    s.guarded = false;
    assert(!budget(&p,&s,500,false,PASSED).charge && budget(&p,&s,500,false,PASSED).qualified);
    s.guarded = true;
    assert(!budget(&p,&s,950,false,PASSED).charge);
    s.at = 500;
    budget(&p,&s,500,false,PASSED);
    s.at = 1000;
    // From inside the range, then from outside it.
    for (int out = 0; out < 2; ++out) for (int i = 0; i < 1024; ++i) {
        s.ts = i;
        p.outside = out;
        p.warmth = FINE;
        Budget b = budget(&p,&s,1000,false,PASSED);
        bool in = out ? i >= 433 && i <= 672 : i >= 415 && i <= 685;
        assert(b.charge == in && b.outside == !in);
        assert(b.warmth == (i <= 90 || i >= 840 ? NO_SENSOR : i <= 355 ? HOT : i >= 750 ? COLD : FINE));
    }
    p.warmth = HOT;
    s.ts = 370; assert(budget(&p,&s,1000,false,PASSED).warmth == HOT);
    s.ts = 371; assert(budget(&p,&s,1000,false,PASSED).warmth == FINE);
    p.warmth = COLD;
    s.ts = 737; assert(budget(&p,&s,1000,false,PASSED).warmth == COLD);
    s.ts = 736; assert(budget(&p,&s,1000,false,PASSED).warmth == FINE);
    // Every combination of a 5 % bead, 0.75 % B value, 1 % resistors and half
    // a percent of reading error. The cells stay between 7.7 and 44.5 °C.
    for (int mask = 0; mask < 32; ++mask) {
        double hot = 0, cold = 100;
        for (double t = -20; t <= 70; t += .05) {
            double k = t+273.15, r = 10*exp(-14.6337+4791.842/k-115334/k/k-3.730535e6/k/k/k);
            r *= (mask&1 ? 1.05 : .95)*exp((mask&2 ? 1 : -1)*.0075*3977*(1/k-1/298.15));
            double q = 36.5*(mask&4 ? 1.01 : .99), par = r*q/(r+q);
            s.ts = lround(1024*par/(par+6.34*(mask&8 ? 1.01 : .99))) + (mask&16 ? 5 : -5);
            p.outside = false;
            p.warmth = FINE;
            if (!budget(&p,&s,1000,false,PASSED).charge) continue;
            if (t > hot) hot = t;
            if (t < cold) cold = t;
        }
        assert(hot >= 39.8 && hot <= 44.5 && cold >= 7.7 && cold <= 12.5);
    }
    s.ts = 570;
    p.outside = false;
    for (int i = 0; i <= 9000; ++i) {
        s.bat = i;
        Budget b = budget(&p,&s,1000,false,PASSED);
        assert(b.pack == (i >= 6600 && i <= 8455));
        assert(b.low == (i < 7000));
        assert(b.charge == (i >= 5800 && i <= 8455));
        assert(!b.charge || b.slow == (i < 7000));
        Budget flat=budget(&p,&s,1000,false,FAILED);
        assert(flat.charge==(i>=5800 && i<7800));
        assert(!flat.charge || flat.slow);
    }
    s.bat = 7900;
    s.sys = 5799;
    assert(budget(&p,&s,1000,false,PASSED).floor);
    s.sys = 5800;
    assert(!budget(&p,&s,1000,false,PASSED).floor);
    Supply healthy={0};
    s.sys=8000;
    s.at=500;
    budget(&healthy,&s,500,false,PASSED);
    s.at=1000;
    assert(budget(&healthy,&s,1000,false,PASSED).charge);
    // Hot and cold stop charging, cool and warm go on. So do 16 and 32 for a hot charger and no pack.
    for (int bits = 0; bits < 64; ++bits) {
        p=healthy;
        s.ts_status = bits;
        assert(budget(&p,&s,1000,false,PASSED).charge == !(bits & ~6));
    }
    s.ts_status = 0;
    p=healthy;
    s.fault[1] = 4;
    assert(!budget(&p,&s,1000,false,PASSED).charge);
    s.fault[1] = 0;
    p=healthy;
    s.fault[0] = 32;
    assert(!budget(&p,&s,1000,false,PASSED).charge);
    s.fault[0] = 0;
    s.status = 0;
    assert(!budget(&p,&s,1000,false,PASSED).mains && contract(&s,false).ma == 350);
    s.status = 9;
    int mv[] = {0,5000,9000,12000,15000,18000,20000};
    for (int v = 0; v <= 6; ++v) {
        for (int i = 0; i < 16; ++i) {
            s.bus = mv[v];
            s.pd0 = v*16+i;
            Limit l = contract(&s,false);
            int ma = i < 4 || v < 1 || v > 4 ? 350 : v == 1 && i >= 6 ? 1850 : 1450;
            assert(l.ma == ma);
            assert(l.dpm == (ma == 350 || v == 1 ? 43 : v == 2 ? 76 : 106));
        }
    }
    // 14.25 V at the charger, 0.35 ohm of cable and 0.06 V of switch at 1.45 A leave 13.68 V.
    s.pd0 = 0x44;
    for (s.bus = 10000; s.bus <= 16000; ++s.bus) {
        assert(contract(&s,false).ma == (s.bus >= 13400 && s.bus <= 15750 ? 1450 : 350));
        assert(contract(&s,true).ma == (s.bus >= 12600 && s.bus <= 15750 ? 1450 : 350));
    }
    p = (Supply){0};
    s.bus = 14250;
    budget(&p,&s,1000,false,PASSED);
    s.at = 1500;
    assert(budget(&p,&s,1500,false,PASSED).charge);
    s.bus = 13680;
    for (int i = 0; i < 500; ++i) {
        s.at += 20;
        Budget b = budget(&p,&s,s.at,false,PASSED);
        assert(b.qualified && b.charge && b.limit.ma == 1450);
    }
    s.at = 1000;
    s.pd0 = 0;
    s.bus = 5000;
    for (int i = 0; i < 4; ++i) {
        s.pd1 = 0x44+i;
        assert(contract(&s,false).ma == (i == 0 ? 350 : i == 1 ? 1450 : 1850));
    }
    s.pd1 = 0x48;
    s.bus = 12000;
    s.pd0 = 0x44;
    assert(contract(&s,false).ma == 350);
    s.usb = false;
    assert(contract(&s,false).ma == 350);
    // The 12 V adapter alone, then next to every USB answer, then USB alone.
    s.dc_only = true;
    for (s.bus = 9000; s.bus <= 15000; ++s.bus) {
        assert(contract(&s,false).ma == (s.bus >= 11000 && s.bus <= 13800 ? 1600 : 350));
        assert(contract(&s,true).ma == (s.bus >= 10800 && s.bus <= 13800 ? 1600 : 350));
    }
    s.usb = true;
    s.bus = 12000;
    for (int v = 0; v < 16; ++v) for (int i = 0; i < 16; ++i) for (int r = 0; r < 8; ++r) {
        s.pd0 = v*16+i;
        s.pd1 = 0x40 | r<<3;
        // USB below 12 V cannot feed IN against the adapter. At 12 V or more it may.
        bool fine = v < 3 || (v <= 4 && r == 1 && i >= 4);
        assert(contract(&s,false).ma == (fine ? 1450 : 350));
    }
    s.pd0 = 0xff; // the USB chip answered once and then not
    s.pd1 = 0;
    assert(contract(&s,false).ma == 350);
    s.pd1 = 0x48;
    s.pd0 = 0x44;
    s.bus = 15000;
    assert(contract(&s,false).ma == 1450);
    s.bus = 5000;
    s.pd0 = 0x14;
    assert(contract(&s,false).ma == 1450 && contract(&s,false).dpm == 43);
    s.bus = 12000;
    p = (Supply){0};
    budget(&p,&s,1000,false,PASSED);
    s.at = 1500;
    assert(budget(&p,&s,1500,false,PASSED).charge);
    s.status |= 128;
    assert(!budget(&p,&s,1500,false,PASSED).charge);
    s.at = 2600;
    s.bat -= 50;
    assert(budget(&p,&s,2600,false,PASSED).deficit);
    s.pd0++;
    assert(!budget(&p,&s,2600,false,PASSED).qualified);
}

// What the page gets is what the form sends back, with empty secrets for unchanged.
static void stored(void)
{
    static const char *zones = "Door\n1\n1\n1\n5\nHall\n2\n0\n0\n60\n\n0\n0\n0\n0\n\n0\n0\n0\n0\n"
                               "\n0\n0\n0\n0\n\n0\n0\n0\n0\n\n0\n0\n0\n0\n\n0\n0\n0\n0\n";
    Settings none = {0}, a, b;
    char c[9], text[1024], json[1536];
    assert(settings_json(json,sizeof json,&none) == 2 && !strcmp(json,"[]"));
    snprintf(text,sizeof text,"My \"net\"\nabcdefgh\nbroker\n1883\nme\nsecret\n246813\nZA\n30\n20\n500\n1\n500\n100\n1\n"
             "0000000000000001\n1122334455667788\n0123456789abcdef0123456789abcdef\n%s",zones);
    assert(parse_settings(text,&none,&a,c) && !strcmp(c,"246813"));
    memset(a.hash,7,sizeof a.hash);
    memset(a.salt,8,sizeof a.salt);
    assert(settings_json(json,sizeof json,&a) > 0);
    assert(!strncmp(json,"[\"My \\\"net\\\"\",\"\",\"broker\",1883,\"me\",\"\",\"\",\"ZA\",30,20,500,1,500,100,1,"
                    "\"0000000000000001\",\"1122334455667788\",\"\",\"Door\",1,1,1,5,\"Hall\",2,0,0,60,\"\",0,",120));
    assert(!strstr(json,"abcdefgh") && !strstr(json,"secret") && !strstr(json,"0123456789abcdef") && !strstr(json,"246813"));
    const char *same = "My \"net\"\n\nbroker\n1883\nme\n\n\nZA\n30\n20\n500\n1\n500\n100\n1\n"
                       "0000000000000001\n1122334455667788\n\n%s";
    snprintf(text,sizeof text,same,zones);
    assert(parse_settings(text,&a,&b,c) && !*c && !memcmp(&a,&b,sizeof a));
    snprintf(text,sizeof text,same,zones);
    assert(!parse_settings(text,&none,&b,c)); // nothing stored, nothing to keep
    for (int typed = 0; typed < 2; ++typed) {
        snprintf(text,sizeof text,"home\nabcdefgh\nbroker\n1883\n\n\n%s\nZA\n30\n20\n500\n1\n500\n100\n0\n%s",
                 typed ? "246813" : "",zones);
        assert(parse_settings(text,&none,&b,c) == typed);
    }
    // A stored secret never moves to another network, broker login or radio.
    for (int typed = 0; typed < 2; ++typed) {
        snprintf(text,sizeof text,"Other\n%s\nbroker\n1883\nme\n\n\nZA\n30\n20\n500\n1\n500\n100\n0\n%s",
                 typed ? "typed again" : "",zones);
        assert(parse_settings(text,&a,&b,c) == typed);
    }
    snprintf(text,sizeof text,"home\nabcdefgh\nbroker\n1883\n\n\n246813\nUK\n30\n20\n500\n1\n500\n100\n0\n%s",zones);
    { Settings uk; char c[9]; assert(parse_settings(text,&(Settings){0},&uk,c)&&!strcmp(uk.country,"GB")); }
    snprintf(text,sizeof text,"My \"net\"\n\nbroker\n1883\nyou\n\n\nZA\n30\n20\n500\n1\n500\n100\n0\n%s",zones);
    assert(parse_settings(text,&a,&b,c) && !*b.password);
    snprintf(text,sizeof text,"My \"net\"\n\nelsewhere\n1883\nme\n\n\nZA\n30\n20\n500\n1\n500\n100\n0\n%s",zones);
    assert(parse_settings(text,&a,&b,c) && !*b.password && !strcmp(b.wifi,"abcdefgh") && !b.app_key[0]);
    snprintf(text,sizeof text,"My \"net\"\n\nbroker\n1883\nme\n\n\nZA\n30\n20\n500\n1\n500\n100\n1\n"
             "0000000000000001\n1122334455667789\n\n%s",zones);
    assert(!parse_settings(text,&a,&b,c));
    // The longest settings still fit the web buffer.
    memset(a.ssid,'"',32);a.ssid[32]=0;memset(a.host,'h',96);a.host[96]=0;memset(a.user,'\\',48);a.user[48]=0;
    for(int i=0;i<NZONE;++i){memset(a.zones[i].name,'n',24);a.zones[i].name[24]=0;a.zones[i].warm=240;}
    int n = settings_json(json,sizeof json,&a);
    assert(n > 0);
    char exact[1536];
    assert(settings_json(exact,n+4,&a) == n);
    for (int cap = 1; cap <= n; ++cap) {
        exact[cap] = 85;
        assert(settings_json(exact,cap,&a) < 0 && exact[cap] == 85);
    }
}

static void wire(void)
{
    uint8_t data[] = {0x13,0,0,0,1};
    uint32_t last = 0;
    assert(downlink(data,4,&last) == DENIED);
    assert(downlink(data,5,&last) == DISARM);
    assert(downlink(data,5,&last) == DENIED);
    data[0] = 0x11;
    data[1] = 128;
    assert(downlink(data,5,&last) == ARM_AWAY && last == 0x80000001);
    data[0] = 0x12;
    data[4]++;
    assert(downlink(data,5,&last) == ARM_HOME);
    data[0]++;
    data[1] = 1;
    assert(downlink(data,5,&last) == DENIED);
    data[0] = 0x14;
    data[1] = 255;
    assert(downlink(data,5,&last) == DENIED);
    Ledger ledger={0};
    assert(!duty(&ledger,0,0) && !duty(&ledger,0,3001));
    for(int i=0;i<11;++i) assert(duty(&ledger,0,3000));
    assert(!duty(&ledger,0,1) && !duty(&ledger,3899999,1));
    assert(duty(&ledger,3900000,1) && !duty(&ledger,0,1));
    uint64_t t[5000]={0};
    unsigned air[5000]={0}, sum=0, front=0;
    for(int i=0;i<5000;++i) {
        t[i]=4000000+i*30000ULL;
        unsigned amount=1+random_word()%3000;
        air[i]=duty(&ledger,t[i],amount)?amount:0;
        sum+=air[i];
        while(t[i]-t[front]>=3600000) sum-=air[front++];
        assert(sum<=33000);
    }
    const char *p="DISARM 041290";
    assert(accept_command(false,false,0,13,13,p,"set",3,"set"));
    assert(!accept_command(true,false,0,13,13,p,"set",3,"set"));
    assert(!accept_command(false,true,0,13,13,p,"set",3,"set"));
    assert(!accept_command(false,false,1,13,13,p,"set",3,"set"));
    assert(!accept_command(false,false,0,14,13,p,"set",3,"set"));
    assert(!accept_command(false,false,0,14,14,p,"set",3,"set"));
    assert(!accept_command(false,false,0,13,13,p,"set",3,"get"));
    Reporter r={0}; View state={.bat=8001};char msg[768];
    assert(state_update(&r,state,0,msg,sizeof msg));
    state.bat=8002;
    assert(!state_update(&r,state,2000,msg,sizeof msg));
    assert(state_update(&r,state,30000,msg,sizeof msg));
    state.bat=8100;
    assert(!state_update(&r,state,31000,msg,sizeof msg));
    state.mode=ALARM;
    assert(state_update(&r,state,31001,msg,sizeof msg));
    Journal j = {0};
    View v = {.mode=AWAY,.bat=8010,.mains=true};
    record(&j,ARMED,0,&v);record(&j,UNSET,0,&v);record(&j,ARMED,0,&v);
    assert(j.count==2&&j.events[0].reason==UNSET&&j.events[1].seq==3);
    record(&j,LOST,0,&v);record(&j,RESTORED,0,&v);record(&j,LOST,0,&v);
    assert(j.count==4&&j.events[3].reason==LOST&&j.events[3].seq==6);
    j=(Journal){0};
    for(int i=0;i<100;i++) record(&j,WRONG,0,&v);
    assert(j.count==1 && !j.overflow);
    for(int i=1;i<50;i++) record(&j,ARMED,i,&v);
    assert(j.count==40 && j.overflow);
    for(int i=0;i<12;i++) record(&j,SABOTAGE,i,&v);
    for(int i=0;i<13;i++) record(&j,TRIGGER,i,&v);
    assert(j.count==64 && priority(&j)->reason==TRIGGER);
    assert(!acknowledge(&j,1));
    for(int i=0;i<12;i++) {
        assert(priority(&j)->reason==TRIGGER && priority(&j)->zone==(i==11?0:12-i));
        assert(acknowledge(&j,priority(&j)->seq));
    }
    assert(priority(&j)->reason==SABOTAGE);
    while (j.count) assert(acknowledge(&j,priority(&j)->seq));
    assert(!priority(&j) && !acknowledge(&j,1));
    assert(digits("000000") && digits("01234567") && !digits("12345") &&
           !digits("123456789") && !digits("12345a"));
    char c[9], valid[] = "DISARM 000000", invalid[] = "DISARM 000000 ";
    assert(command(valid,c) == DISARM && !strcmp(c,"000000"));
    assert(command(invalid,c) == DENIED);
    char clear[]="CLEAR 001234";
    assert(command(clear,c)==CLEAR);
    Settings s;
    char form[768] = "ssid\nabcdefgh\nbroker\n1883\n\n\n000000\nZA\n30\n10\n500\n0\n500\n100\n1\n"
                     "0000000000000000\n1122334455667788\n0123456789abcdef0123456789abcdef\n";
    for (int i = 0; i < 8; ++i) strcat(form,"Door\n1\n0\n1\n0\n");
    for (size_t i = 0; i < strlen(form); ++i) {
        char copy[768];
        memcpy(copy,form,i);
        copy[i] = 0;
        assert(!parse_settings(copy,&(Settings){0},&s,c));
    }
    assert(parse_settings(form,&(Settings){0},&s,c) && s.dev_eui == 0x1122334455667788 &&
           s.app_key[15] == 0xef && s.zones[7].home);
    char body[768], topic[128];
    View full = {.mode=ALARM,.bat=-32768,.ibat=-32768,.rail=-32768,.rssi=-127,.tamper=65535,.trigger=255,.seq=UINT32_MAX,
                 .pending=255,.phase=255,.flags={255,255},.bypass=65535,.refusal=255,.tested=255,.days=255,.warmth=255,
                 .unavailable=65535};
    for (int i = 0; i < NZONE; ++i) full.lines[i] = OPEN;
    assert(state_json(body,sizeof body,&full) > 0);
    assert(state_json(body,4,&v) < 0);
    assert(state_json(body,sizeof body,&v) > 0);
    puts(body);
    for (int i = 0; i < 20; ++i) {
        assert(discover(topic,sizeof topic,body,sizeof body,"0123456789ab",&s,i) > 0);
        if ((i>=1 && i<=7) || (i>=11 && i<=18)) assert(strstr(topic,"/binary_sensor/"));
        if (i>=1 && i<=7) assert(strstr(body,"\"payload_on\":\"1\",\"payload_off\":\"0\""));
        if (i>=11 && i<=18) assert(strstr(body,"'OFF' if value_json.") && strstr(body,"'closed' else 'ON'"));
        if(i==19)assert(strstr(body,"CLEAR {{ value }}") && strstr(body,"password"));
        puts(body);
    }
    for (unsigned i = 1; i <= DUE; ++i) {
        Event e = {.reason=i,.mode=i%6,.seq=0xf1020304,.flags=5,.zone=8,.battery=8010};
        uint8_t frame[FRAME_SIZE];
        encode(&e,frame);
        for (int k = 0; k < FRAME_SIZE; ++k) printf("%02x", frame[k]);
        puts("");
    }
    for(int n=0;n<7;n++){
        View sample={.mode=n%6,.bat=n?7800:0,.rssi=-45,.tamper=n%2,.bell=n%2,
            .mains=n%2,.low=n%2,.trouble=n%2,.light=n%2,.gate=n%2,.trigger=n,
            .unavailable=n==6?255:0};
        for(int i=0;i<8;i++)sample.lines[i]=n==6?OPEN:n;
        assert(state_json(body,sizeof body,&sample)>0);
        puts(body);
    }
}

static void both_inputs(void)
{
    // Direct voltages that are in range get the adapter, after 500 ms and not before.
    for (int mv = 0; mv <= 20000; mv += 50) {
        Adapter a = {0};
        int v[] = {mv, mv, mv};
        for (unsigned t = 0; t <= 480; t += 20) assert(choose(&a, v, 0, true, t) == NEITHER || t >= 500);
        Feed f = choose(&a, v, 15000, true, 520);
        assert(f == (mv >= 11000 && mv <= 14300 ? ADAPTER : USB));
        assert(a.wrong == (mv > 15500));
        v[0] = v[1] = v[2] = mv < 11000 ? 10200 : 14600;
        assert((choose(&a, v, 5000, true, 540) == ADAPTER) == (f == ADAPTER));
        v[1] = mv < 11000 ? 10199 : 14601;
        // A dip counts when it lasts three passes, too much voltage at once.
        for (unsigned t = 560; mv < 11000 && t < 600; t += 20) assert(choose(&a, v, 3999, true, t) == NEITHER);
        assert(choose(&a, v, 3999, true, 600) == NEITHER);
    }
    // Transformers from 9 to 24 V, 50 and 60 Hz, every phase, also drifting against the loop.
    for (int rms = 9; rms <= 24; ++rms) for (int hz = 50; hz <= 60; hz += 10)
        for (int phase = 0; phase < 360; ++phase) for (int drift = 0; drift < 2; ++drift) {
            Adapter a = {0};
            for (unsigned k = 0; k < (drift ? 800 : 250); ++k) {
                int v[3];
                const double at[] = {0, 1.8, 5.0};
                for (int i = 0; i < 3; ++i) {
                    double s = rms*1414.2*sin(6.283185*hz*(k*(drift ? 20.013 : 20.0) + at[i])/1000 + phase*6.283185/360);
                    v[i] = s > 0 ? s : 0;
                }
                assert(choose(&a, v, 15000, true, 20*k) == USB && switches(&a, USB, 20*k) == 4);
                if (a.wrong && k == (drift ? 799 : 249)) { int z[3] = {0}; choose(&a, z, 0, true, a.last+59999); assert(a.wrong && switches(&a, NEITHER, 0) == 4); choose(&a, z, 0, true, a.last+60000); assert(!a.wrong); a.wrong = true; }
            }
            if (drift && rms >= 12) assert(a.wrong);
        }
    Adapter a = {0};
    int good[] = {12000, 12100, 12000}, spike[] = {12000, 15000, 12000}, off[] = {0, 0, 0};
    for (unsigned t = 0; t < 600; t += 20) choose(&a, good, 15000, true, t);
    assert(a.ok && switches(&a, ADAPTER, 500) == 0 && switches(&a, ADAPTER, 600) == 8);
    // A 9 V or a 15 V adapter is not switched off, but after ten seconds it is reported.
    for (int k = 0; k < 2; ++k) {
        Adapter o = {0}; int w[3] = {k ? 14900 : 9000, k ? 14950 : 9050, k ? 14900 : 9000}, none[3] = {0};
        choose(&o, none, 15000, true, 1000);
        for (unsigned t = 1020; t < 11000; t += 20) { assert(choose(&o, w, 15000, true, t) == USB); assert(!o.outside); }
        choose(&o, w, 15000, true, 11000); assert(o.outside && !o.wrong);
        choose(&o, none, 15000, true, 11020); assert(!o.outside);
    }
    // U11 is off or broken: USB comes back after 1.5 s and stays until the adapter is unplugged.
    Adapter d = {0};
    for (unsigned t = 0; t < 500; t += 20) assert(choose(&d, good, 15000, true, t) == USB);
    for (unsigned t = 500; t < 1980; t += 20) assert(choose(&d, good, 15000, false, t) == ADAPTER);
    assert(choose(&d, good, 15000, false, 1980) == USB && d.dead && switches(&d, USB, 1980) == 4);
    for (unsigned t = 2000; t < 9000; t += 20) assert(choose(&d, good, 15000, true, t) == USB);
    assert(choose(&d, good, 0, true, 9000) == NEITHER && !d.dead && choose(&d, good, 0, true, 9500) == ADAPTER);
    d.dead = true; choose(&d, off, 15000, true, 9520); assert(!d.dead);
    assert(choose(&a, spike, 15000, true, 620) == USB && !a.wrong);
    assert(choose(&a, off, 15000, true, 640) == USB && choose(&a, off, 0, true, 660) == NEITHER && switches(&a, NEITHER, 660) == 0);
    Sample s = {.valid = true, .rev_b = true, .status = 9, .feed = ADAPTER, .bus = 12000, .bat = 8000};
    assert(contract(&s, false).ma == 1600 && contract(&s, false).dpm == 106);
    s.bus = 14601; assert(contract(&s, true).ma == 350);
    s.bus = 10199; assert(contract(&s, true).ma == 350);
    // No pack: USB stays on beside the adapter, so its 15 V are fine and its 1.5 A count.
    s.usb = true; s.bat = 0; s.bus = 15000; assert(contract(&s, true).ma == 1450 && contract(&s, true).dpm == 106);
    s.bus = 15751; assert(contract(&s, true).ma == 350);
    s.bat = 6600; s.bus = 15000; assert(contract(&s, true).ma == 350);
    // The same when USB is not there yet, or plugging it in would start the budget afresh.
    s.usb = false; s.bat = 0; s.bus = 12000; assert(contract(&s, true).ma == 1450);
    s.bus = 10200; s.feed = NEITHER; s.dc_only = true; assert(contract(&s, true).ma == 350);
    s.feed = USB; s.usb = true; s.pd1 = 0x48; s.pd0 = 0x44; s.bus = 15000; assert(contract(&s, false).ma == 1450);
    s.pd0 = 0x14; s.bus = 12000; assert(contract(&s, false).ma == 350);
    s = (Sample){.valid = true, .rev_b = true, .bell = 2000};
    assert(!siren_wire(&s, false, false, false) && siren_wire(&s, true, false, false) && siren_wire(&s, false, true, false));
    s.bell = 399; assert(siren_wire(&s, false, false, false)); s.bell = 400; assert(!siren_wire(&s, false, false, false));
    s.bell = 6000; assert(!siren_wire(&s, false, false, false)); s.bell = 6001; assert(siren_wire(&s, false, false, false));
    // Once reported it has to come back a little further.
    s.bell = 499; assert(siren_wire(&s, false, false, true)); s.bell = 500; assert(!siren_wire(&s, false, false, true));
    s.bell = 5500; assert(!siren_wire(&s, false, false, true)); s.bell = 5501; assert(siren_wire(&s, false, false, true));
    s.bell = 7999; assert(siren_wire(&s, true, false, false));
    s.bell = 8000; assert(!siren_wire(&s, true, false, false)); s.rev_b = false; assert(!siren_wire(&s, false, false, false));
    // Ripple of more than 0.6 V is no adapter, also with every reading inside the limits.
    Adapter r = {0}; int dip[] = {12000, 12601, 12000};
    for (unsigned t = 0; t < 600; t += 20) assert(choose(&r, dip, 15000, true, t) == USB);
    dip[1] = 12600; for (unsigned t = 600; t < 1200; t += 20) choose(&r, dip, 15000, true, t);
    assert(r.ok);
    // The minute after a wrong supply ends by the clock.
    Adapter w = {0}; int high[] = {16000, 16000, 16000};
    for (unsigned t = 0; t < 200; t += 20) choose(&w, high, 15000, true, t);
    for (unsigned t = 200; t < 1200; t += 20) assert(choose(&w, good, 15000, true, t) == USB && switches(&w, USB, t) == 4);  // not while its switch is off
    for (unsigned t = 1200; t < 60180; t += 20) { choose(&w, off, 15000, true, t); assert(w.wrong); }
    choose(&w, off, 15000, true, 60180); assert(!w.wrong);
    // No supply named: 350 mA, whatever USB promised before.
    s = (Sample){.valid = true, .rev_b = true, .status = 9, .usb = true, .pd1 = 0x48, .pd0 = 0x44, .bus = 15000};
    assert(contract(&s, false).ma == 350);
    // U13 silent: the rules of revision A, and an IN of 12 V without USB is the adapter.
    s.deaf = true; assert(contract(&s, false).ma == 1450);
    s.usb = false; s.bus = 12000; assert(contract(&s, false).ma == 1600);
    // A USB cable plugged in or out leaves the adapter's budget alone.
    Supply p = {0}; s = (Sample){.valid = true, .guarded = true, .rev_b = true, .feed = ADAPTER, .status = 9, .bus = 12000, .bat = 8000, .sys = 8000, .ts = 560};
    for (unsigned t = 20; t < 2000; t += 20) { s.at = t; if (t == 1000) s.usb = true, s.pd1 = 0x48, s.pd0 = 0x44; if (t == 1500) s.bat = 0; Budget b = budget(&p, &s, t, false, PASSED); assert(b.qualified == (t >= 520) && b.limit.ma == (t < 520 ? 350 : t < 1500 ? 1600 : 1450)); }
    // An adapter that gives way each time it is loaded: three tries, then USB for an hour, and trouble.
    Adapter x = {0}; unsigned takes = 0; bool had = false;
    for (unsigned t = 0; t < 600000; t += 20) {
        bool on = choose(&x, t % 1500 > 1200 ? dip + 0 : good, 15000, true, t) == ADAPTER;
        dip[1] = 12700; takes += on && !had; had = on;
    }
    assert(takes == 3 && x.falls == 3);
    // While it rests it is used all the same if USB goes, and USB comes back with the cable.
    for (unsigned t = 600000; t < 600600; t += 20) choose(&x, good, 0, true, t);
    assert(choose(&x, good, 0, true, 600600) == ADAPTER && choose(&x, good, 15000, true, 600620) == ADAPTER);
    for (unsigned t = 600640; t < 600700; t += 20) choose(&x, good, 15000, true, t);
    assert(choose(&x, good, 15000, true, 600700) == USB);
    for (unsigned t = 600720; t < 605900; t += 20) choose(&x, off, 15000, true, t);
    assert(!x.falls && !x.rest);
    // Two falls are forgiven after ten good minutes, not before.
    Adapter g = {0};
    for (unsigned t = 0; t < 2000; t += 20) choose(&g, t == 1000 ? off : good, 15000, true, t);
    assert(g.ok && g.falls == 1 && g.fell == 1000);
    choose(&g, good, 15000, true, 600980); assert(g.falls == 1);
    choose(&g, good, 15000, true, 601000); assert(!g.falls);
    char body[832]; View v = {.wall = true, .magnet = true, .feed = ADAPTER, .weak = 1, .small = true, .ill = 2, .online = true};
    assert(state_json(body, sizeof body, &v) > 0 && strstr(body, "\"wall\":1,\"magnet\":1,\"feed\":2,\"weak\":1,\"small\":1,\"ill\":2,\"online\":1,"));
    v.wall = false; v.wrong_supply = true;
    assert(state_json(body, sizeof body, &v) > 0 && strstr(body, "\"wall\":0,\"magnet\":1,\"feed\":3"));
}

// What a supply can carry, and what the pack gets of it.
static void charging(void)
{
    static const struct { uint8_t pd1, pd0; int bus; bool charge, slow; uint8_t weak; } run[] = {
        {0x48, 0x44, 15000, true, false, 0}, {0x48, 0x34, 12000, true, false, 0}, {0x48, 0x34, 10800, true, false, 0},
        {0x48, 0x24, 9000, true, true, 1}, {0x48, 0x24, 9900, true, true, 1}, {0x48, 0x16, 5000, true, true, 1},
        {0x48, 0x16, 4400, true, true, 1}, {0x48, 0x14, 5000, false, true, 2}, {0x48, 0x14, 5500, false, true, 2}};
    for (unsigned i = 0; i < sizeof run / sizeof *run; ++i) {
        Supply p = {0}; Budget b = {0};
        Sample s = {.valid = true, .guarded = true, .usb = true, .pd1 = run[i].pd1, .pd0 = run[i].pd0,
                    .status = 9, .bus = run[i].bus, .bat = 7500, .sys = 7700, .ts = 560, .ibus = 300};
        for (unsigned t = 20; t < 7000; t += 20) {
            s.at = t; b = budget(&p, &s, t, false, PASSED);
            assert(b.weak == (b.qualified ? run[i].weak : 0));
        }
        assert(b.charge == run[i].charge && b.slow == run[i].slow);
        // The charger's own current sense: backwards or at the limit is no surplus.
        s.ibus = -1; assert(!budget(&p, &s, 7000, false, PASSED).charge);
        s.ibus = b.limit.ma; assert(!budget(&p, &s, 7020, false, PASSED).charge);
    }
    // A supply that gave way is trusted again after five quiet seconds.
    Supply p = {0};
    Sample s = {.valid = true, .guarded = true, .usb = true, .pd1 = 0x48, .pd0 = 0x44, .status = 9, .bus = 15000,
                .bat = 7500, .sys = 7700, .ts = 560};
    unsigned t = 20;
    for (; t < 7000; t += 20) s.at = t, budget(&p, &s, t, false, PASSED);
    s.status = 0; s.at = t; assert(budget(&p, &s, t, false, PASSED).deficit);
    s.status = 9;
    for (unsigned from = t; t < from + 5000; t += 20) { s.at = t; assert(budget(&p, &s, t, false, PASSED).deficit); }
    s.at = t; assert(budget(&p, &s, t, false, PASSED).deficit == false);
    // A pulled pack shows as overvoltage. That ends the charge and leaves the supply alone.
    for (int k = 0; k < 2; ++k) {
        t += 20; s.at = t; s.fault[k] = k ? 64 : 32;
        Budget b = budget(&p, &s, t, false, PASSED); assert(!b.charge && b.qualified && b.limit.ma == 1450);
        s.fault[k] = k ? 128 : 16; b = budget(&p, &s, t, false, PASSED); assert(!b.qualified && b.limit.ma == 350);
        s.fault[k] = 0; for (unsigned end = t + 6000; t < end; t += 20) s.at = t, b = budget(&p, &s, t, false, PASSED);
        assert(b.charge);
    }
    // A wake call charges what looks like no battery. While the question is open nothing else does.
    for (int look = REST; look <= HOLD; ++look) for (int k = 0; k < 2; ++k) {
        t += 20; s.at = t; s.look = look; s.bat = k ? 2500 : 7500; s.ts_status = k ? 32 : 0;
        Budget b = budget(&p, &s, t, false, PASSED);
        assert(b.charge == (look == WAKE || (look == REST && !k)) && (!k || b.slow));
    }
    s.look = REST; s.bat = 7500; s.ts_status = 0;
    // Another offer starts half a second afresh, but not without a pack.
    for (int k = 0; k < 2; ++k) {
        s.bat = k ? 2500 : 7500; s.pd0 = 0x44; for (unsigned end = t + 6000; t < end; t += 20) s.at = t, budget(&p, &s, t, false, PASSED);
        s.pd0 = 0x45; s.at = t; assert(budget(&p, &s, t, false, PASSED).limit.ma == (k ? 1450 : 350));
    }
}

// The question whether there is a pack. Each run gives the line and the current as the charger sees them.
static Sample at(unsigned t, int raw, int ibat)
{
    return (Sample){.valid = true, .at = t, .raw = raw, .ibat = ibat};
}
// As it is when the mains comes, at one second.
static Pack afresh(void)
{
    Pack p = {0}; Sample s = at(1000, 0, 0);
    find_pack(&p, &s, &(Budget){0}, false, 1000);
    return p;
}
static void pack_there(void)
{
    Budget on = {.mains = true, .qualified = true, .charge = true}, off = {.mains = true, .qualified = true};
    Sample s; unsigned t;
    // Charging and nothing flows: after a minute one second of drain, then a quarter of an hour of peace.
    Pack p = afresh();
    unsigned sinks = 0, last = 0, first = 0;
    for (t = 1000; t < 2000000; t += 20) {
        s = at(t, 8000, 0); find_pack(&p, &s, &on, false, t);
        assert(s.bat == 8000 && s.look != WAKE && s.look != HOLD);
        if (s.look == SINK && last != SINK) { if (!sinks++) first = t; }
        last = s.look;
    }
    assert(first >= 61000 && first < 61100 && sinks == 3);
    // A full pack rests until it is down at 8.1 V, and is still asked. A pulled plug shows at once.
    p = afresh(); sinks = last = 0; bool rests = false;
    for (t = 1000; t < 2000000; t += 20) {
        s = at(t, rests ? 8100 : 8150, 0); find_pack(&p, &s, rests ? &off : &on, false, t);
        sinks += s.look == SINK && last != SINK; last = s.look;
        if (sinks) assert(s.look == SINK || s.look == HOLD);
        rests |= s.look == HOLD;
    }
    assert(sinks == 3 && rests);
    Pack q = p; s = at(t, 8099, 0); find_pack(&q, &s, &off, false, t); assert(s.look == REST && s.bat == 8099);
    s = at(t, 2500, 0); find_pack(&p, &s, &off, false, t); assert(s.look == REST && s.bat == 2500);
    p = afresh(); for (t = 1000; p.look != SINK; t += 20) s = at(t, 8149, 0), find_pack(&p, &s, &on, false, t);
    for (; p.look == SINK; t += 20) s = at(t, 8149, 0), find_pack(&p, &s, &off, false, t);
    assert(s.look == REST);
    // While current flows there is no need to ask, nor once the charger's timer has run out.
    for (int k = 0; k < 2; ++k) {
        p = afresh();
        for (t = 1000; t < 2000000; t += 20) {
            s = at(t, 8000, k ? 0 : 50); s.expired = k; find_pack(&p, &s, k ? &on : &on, false, t); assert(s.look == REST);
        }
    }
    // Not in an alarm either.
    p = afresh();
    for (t = 1000; t < 200000; t += 20) { s = at(t, 8300, 0); find_pack(&p, &s, &on, true, t); assert(s.look == REST); }
    // The drain lasts until a fresh reading: 0.7 s after it began.
    p = afresh(); s = at(1000, 8300, 0); find_pack(&p, &s, &on, false, 1000);
    s = at(1020, 8600, 0); s.fault[0] = 32; s.fault[1] = 64; find_pack(&p, &s, &on, false, 1020);
    assert(s.look == SINK && !s.fault[0] && !s.fault[1]);
    s = at(1719, 8300, 0); find_pack(&p, &s, &off, false, 2500); assert(s.look == SINK);
    s = at(1720, 7900, 0); find_pack(&p, &s, &off, false, 2520);
    // BAT jumped and there is a pack: its protection has had enough. Leave it alone for a while.
    assert(s.look == HOLD && s.bat == 7900);
    for (t = 2540; t < 902520; t += 20) { s = at(t, 7900, 0); find_pack(&p, &s, &off, false, t); assert(s.look == HOLD); }
    s = at(t, 7900, 0); find_pack(&p, &s, &off, false, t); assert(s.look == REST);
    // Nothing there: five seconds of charge each quarter of an hour, and BAT never counts.
    for (int quiet = 0; quiet < 2; ++quiet) {
        p = afresh(); unsigned wakes = 0; int raw = 2500; last = 0; first = 0;
        for (t = 1000; t < 1900000; t += 20) {
            s = at(t, raw, 30); if (raw > 8600) s.fault[0] = 32;
            find_pack(&p, &s, &off, false, t);
            assert(s.bat == 2500 && !s.fault[0]);
            if (s.look == WAKE && last != WAKE) { if (!wakes++) first = t; }
            last = s.look; raw = s.look == WAKE ? quiet ? 8300 : raw + 1000 > 8700 ? 8700 : raw + 1000 : s.look == SINK ? 2500 : raw;
        }
        assert(first >= 31000 && first < 31100 && wakes == 3);
    }
    // A tripped pack takes the current. Under 5.8 V the wake call goes on, above it the rules take over.
    p = afresh();
    for (t = 1000; t < 40000; t += 20) {
        s = at(t, t < 31100 ? 2500 : 5500, t < 31100 ? 0 : 120); find_pack(&p, &s, &off, false, t);
        assert(s.look == (t < 31000 ? REST : WAKE) && s.bat == (t < 33500 ? 2500 : 5500));
    }
    s = at(t, 5800, 120); find_pack(&p, &s, &on, false, t); assert(s.look == REST && s.bat == 5800);
    // The current stops: three seconds of grace.
    for (int k = 0; k < 2; ++k) {
        p = (Pack){.look = WAKE, .since = 1000, .began = 1000, .flow = 60000};
        for (t = 60020; t < 63000; t += 20) { s = at(t, 5500, 49); find_pack(&p, &s, &on, false, t); assert(s.look == WAKE); }
        s = at(t, 5500, 0); find_pack(&p, &s, &on, false, t); assert(s.look == SINK);
    }
    // Either overvoltage alone starts the drain, and ends a wake call.
    for (int k = 0; k < 2; ++k) for (int w = 0; w < 2; ++w) {
        p = afresh(); if (w) p.look = WAKE, p.since = 1000, p.masked = k;
        s = at(1500, 8700, 0); s.fault[k] = k ? 64 : 32; find_pack(&p, &s, &on, false, 1500); assert(s.look == SINK);
    }
    // An alarm ends it at once. So do two hours without 5.8 V, and then a day passes.
    p = (Pack){.look = WAKE, .since = 1000, .began = 1000}; s = at(5000, 5500, 120); find_pack(&p, &s, &on, true, 5000); assert(s.look == SINK);
    p = (Pack){.look = WAKE, .since = 1000, .began = 1000, .woke = true};
    for (t = 4000; t < 7201000; t += 20) { s = at(t, 5500, 120); find_pack(&p, &s, &on, false, t); assert(s.look == WAKE); }
    s = at(t, 5500, 120); find_pack(&p, &s, &on, false, t); assert(s.look == SINK);
    for (t += 20; p.look == SINK; t += 20) s = at(t, 2500, 0), find_pack(&p, &s, &off, false, t);
    for (unsigned end = t + 86300000; t < end; t += 1000) { s = at(t, 2500, 0); find_pack(&p, &s, &off, false, t); assert(s.look == REST); }
    bool again = false;
    for (unsigned end = t + 200000; t < end; t += 1000) { s = at(t, 2500, 0); find_pack(&p, &s, &off, false, t); again |= s.look == WAKE; }
    assert(again);
    // What was learnt from one supply ends with it.
    p = (Pack){.look = WAKE, .masked = true, .before = 2500, .since = 1000, .wake = 999999999, .hold = 999999999, .full = true};
    s = at(5000, 7000, 0); find_pack(&p, &s, &(Budget){0}, false, 5000);
    assert(p.look == REST && !p.masked && !p.wake && !p.hold && !p.full && s.bat == 7000 && s.look == REST);
    // A pack that has just gone is called after half a minute, also when an older call had no answer.
    p = afresh(); unsigned gone = 1500, called = 0;
    for (t = gone; t < 1100000; t += 20) {
        bool there = t >= 800000 && t < 810000;
        s = at(t, there ? 7600 : 2500, there ? 60 : 0);
        if (t == gone || t == 810000) s.raw = 8700, s.fault[0] = 32, gone = t;
        last = p.look; find_pack(&p, &s, t == gone || there ? &on : &off, false, t);
        if (p.look == WAKE && last != WAKE) ++called, assert(t > gone + 30000 && t < gone + (gone == 1500 ? 32000 : 130000));
    }
    assert(called == 2);
    // No mains, no questions. A pack that is plugged in counts at once.
    s = at(t, 2500, 0); find_pack(&p, &s, &(Budget){0}, false, t); assert(s.look == REST && s.bat == 2500);
    s = at(t, 7600, 0); find_pack(&p, &s, &off, false, t+20); assert(s.look == REST && s.bat == 7600);
}

int main(void)
{
    both_inputs();
    charging();
    pack_there();
    table();
    timeout();
    zones();
    supplies();
    stored();
    random_walk();
    wire();
}
