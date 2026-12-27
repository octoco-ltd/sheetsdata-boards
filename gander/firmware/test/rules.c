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
        step(&m, &config, a, 1+random_word()%8, random_word()&1, now);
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
    Sample s = {.valid=true,.usb=true,.pd1=0x48,.pd0=0x44,.status=9,
                .bat=8000,.sys=7900,.ts=560,.bus=15000};
    Supply p = {0};
    assert(!budget(&p,&s,0,false,true).qualified);
    s.at = 499;
    assert(!budget(&p,&s,499,false,true).qualified);
    assert(budget(&p,&s,500,false,true).charge);
    assert(!budget(&p,&s,500,true,true).charge);
    assert(!budget(&p,&s,500,false,false).charge);
    assert(!budget(&p,&s,950,false,true).charge);
    s.at = 500;
    budget(&p,&s,500,false,true);
    s.at = 1000;
    for (int i = 0; i < 1024; ++i) {
        s.ts = i;
        assert(budget(&p,&s,1000,false,true).charge == (i >= 500 && i <= 654));
    }
    s.ts = 570;
    for (int i = 0; i <= 9000; ++i) {
        s.bat = i;
        Budget b = budget(&p,&s,1000,false,true);
        assert(b.pack == (i >= 6600 && i <= 8455));
        assert(b.low == (i < 7000));
        Budget flat=budget(&p,&s,1000,false,false);
        assert(flat.charge==(i>=5800 && i<7200));
        assert(!flat.charge || flat.slow);
    }
    s.bat = 7900;
    s.sys = 5799;
    assert(budget(&p,&s,1000,false,true).floor);
    s.sys = 5800;
    assert(!budget(&p,&s,1000,false,true).floor);
    Supply healthy={0};
    s.sys=8000;
    s.at=500;
    budget(&healthy,&s,500,false,true);
    s.at=1000;
    assert(budget(&healthy,&s,1000,false,true).charge);
    p=healthy;
    s.ts_status = 1;
    assert(!budget(&p,&s,1000,false,true).charge);
    s.ts_status = 0;
    p=healthy;
    s.fault[1] = 4;
    assert(!budget(&p,&s,1000,false,true).charge);
    s.fault[1] = 0;
    p=healthy;
    s.fault[0] = 32;
    assert(!budget(&p,&s,1000,false,true).charge);
    s.fault[0] = 0;
    s.status = 0;
    assert(!budget(&p,&s,1000,false,true).mains && contract(&s).ma == 350);
    s.status = 9;
    int mv[] = {0,5000,9000,12000,15000,18000,20000};
    for (int v = 0; v <= 6; ++v) {
        for (int i = 0; i < 16; ++i) {
            s.bus = mv[v];
            s.pd0 = v*16+i;
            Limit l = contract(&s);
            int ma = i < 4 || v < 1 || v > 4 ? 350 : v == 1 && i >= 6 ? 1850 : 1450;
            assert(l.ma == ma);
            assert(l.dpm == (ma == 350 || v == 1 ? 43 : v == 2 ? 76 : 106));
        }
    }
    s.pd0 = 0;
    s.bus = 5000;
    for (int i = 0; i < 4; ++i) {
        s.pd1 = 0x44+i;
        assert(contract(&s).ma == (i == 0 ? 350 : i == 1 ? 1450 : 1850));
    }
    s.pd1 = 0x48;
    s.bus = 12000;
    s.pd0 = 0x44;
    assert(contract(&s).ma == 350);
    s.usb = false;
    assert(contract(&s).ma == 350);
    s.dc_only = true;
    assert(contract(&s).ma == 1600);
    s.usb = true;
    s.pd0 = 0x34;
    s.pd1 = 8;
    assert(contract(&s).ma == 350);
    s.pd1 = 0x58;
    assert(contract(&s).ma == 350);
    s.pd1 = 0x48;
    p = (Supply){0};
    budget(&p,&s,1000,false,true);
    s.at = 1500;
    assert(budget(&p,&s,1500,false,true).charge);
    s.status |= 128;
    assert(!budget(&p,&s,1500,false,true).charge);
    s.at = 2600;
    s.bat -= 50;
    assert(budget(&p,&s,2600,false,true).deficit);
    s.pd0++;
    assert(!budget(&p,&s,2600,false,true).qualified);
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
        assert(!parse_settings(copy,&s,c));
    }
    assert(parse_settings(form,&s,c) && s.dev_eui == 0x1122334455667788 &&
           s.app_key[15] == 0xef && s.zones[7].home);
    char body[768], topic[128];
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
    for (unsigned i = 1; i <= 13; ++i) {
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

int main(void)
{
    table();
    timeout();
    zones();
    supplies();
    random_walk();
    wire();
}
