#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
#include "app.h"
#include <stdio.h>
#include <setjmp.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>
#define RTC_NOINIT_ATTR
#define ESP_ERROR_CHECK(x) assert((x)==0)
#define configASSERT assert
#define pdTRUE 1
#define pdPASS 1
#define ESP_MAC_WIFI_STA 0
typedef unsigned TickType_t;
#define pdMS_TO_TICKS(x) (x)
typedef struct {unsigned size,full;char data[512];} Queue;
typedef Queue *QueueHandle_t;
static Queue qs[4];
static int indexQ;
Queue *xQueueCreate(int n,int size){Queue *q=qs+indexQ++;q->size=size;return q;}
int xQueueSend(Queue *q,const void *data,int wait){memcpy(q->data,data,q->size);return q->full=1;}
int xQueuePeek(Queue *q,void *data,int wait){if(q->full)memcpy(data,q->data,q->size);return q->full;}
int xQueueReceive(Queue *q,void *data,int wait){int ok=xQueuePeek(q,data,wait);q->full=0;return ok;}
#define xQueueOverwrite(q,p) xQueueSend(q,p,0)
#define xQueueReset(q) ((q)->full=0)
static uint64_t t,rtc_base=1000;
static int watched,fed;
static Inputs input;
static unsigned writes,tx,ms;
static bool broken,usb;
static jmp_buf tick;
Settings settings;
char unit_key[17]="test";
typedef struct {int timeout_ms,trigger_panic;} esp_task_wdt_config_t;
int esp_task_wdt_reconfigure(esp_task_wdt_config_t *w){assert(w->timeout_ms==1000&&w->trigger_panic);return 0;}
int esp_task_wdt_add(void *unused){watched++;return 0;}
int esp_task_wdt_reset(void){fed++;return 0;}
uint64_t esp_timer_get_time(void){return t*1000;}
uint64_t esp_rtc_get_time_us(void){return (t+rtc_base)*1000;}
void vTaskDelay(int d){}
#ifdef DAY
#define pause_ms guard_pause
#endif
int xTaskGetTickCount(void){return t;}
void xTaskDelayUntil(TickType_t *w,TickType_t d){assert(d==20);longjmp(tick,1);}
static int reset_reason=1;
int esp_reset_reason(void){return reset_reason;}
int esp_read_mac(uint8_t *mac,int what){memset(mac,0,6);return 0;}
#define xTaskCreatePinnedToCore(...) pdPASS
#define xTaskCreate(...) pdPASS
#define ESP_RST_POWERON 1
static bool unreadable;
bool store_init(Journal *j){return !unreadable;}
void board_init(void){}
void start_network(void){}
void key_release(void){}
Inputs scan(void){return input;}
bool radio_quiet(void){return false;}
int signal_dbm(void){return -61;}
bool broker_online(void){return true;}
void usb_data(bool on){usb=on;}
void notify_network(void){}
static unsigned resets,held_bell;
static uint64_t reset_times[5];
void hold_bell(void){held_bell++;}
void esp_restart(void){assert(resets<4);reset_times[resets++]=t;}
void retain_journal(Journal *j){}
#include "main.c"
static Journal saved;
void checkpoint(Journal *j){++j->revision;++writes;saved=*j;}
uint32_t committed(void){return broken?0:journal.revision;}
void drive(const View *v){ms+=20*v->bell;tx+=v->tx;}
static Sample supply={.phase=3,.valid=true,.guarded=true,.usb=true,.pd1=0x48,.pd0=0x44,.status=9,
                      .bat=8000,.sys=7900,.ts=560,.bus=15000};
static Supply monitor;
static void run_ms(unsigned len){
    for(unsigned k=0;k<len;k+=20){
        t+=20;
        if(supply.valid)supply.at=t;
        Power state={.sample=supply,.failed=!supply.valid,
            .budget=budget(&monitor,&supply,t,view.bell,view.tested)};
        post_power(state);
        if(!setjmp(tick))guard(NULL);
        assert(watched && fed);
    }
}
static void configure(void){
    settings.port=1883;
    settings.exit_s=1;
    for(int i=0;i<8;++i){
        settings.zones[i].kind=i==2?MOTION:CONTACT;
        settings.zones[i].home=i!=2;
        input.mv[i]=1200;
    }
    settings.zones[1].delay=1;
    input.rail=3300;input.aux_ok=true;
}
static void begin(void){
    commands=xQueueCreate(8,sizeof(Action));receipts=xQueueCreate(4,sizeof(uint32_t));
    samples=xQueueCreate(1,sizeof(Power));views=xQueueCreate(1,sizeof(View));
    configure();
    journal.pack_test=PASSED;journal.due=40*day;storage_ok=true;
    run_ms(8000);
    assert(view.ready);
}
static void arm(void){
    request(ARM_AWAY);run_ms(1200);assert(view.mode==AWAY);
}
static void trip(void){
    input.mv[0]=1800;run_ms(300);assert(view.mode==ALARM);
}
#ifndef OLD
static uint32_t seed=77;
static int noise(void){seed=seed*1664525+1013904223;return (int)(seed>>24)%31-15;}
static unsigned messages,states,events;
static uint64_t start;
void day_start(void){
    begin();arm();start=t;
    writes=0;
}
void day_tick(uint64_t elapsed){
    static Reporter reporter;
    static unsigned config;
    while(t-start<elapsed && t-start<86400000){
        unsigned n=(t-start)/20;
        for(int i=0;i<8;i++) input.mv[i]=1200+noise();
        if(n%54000<10)input.mv[(n/54000)%8]=1800+noise();
        input.rail=3300+noise();
        input.key=n%703==0;input.lid=n%1591==0;
        input.bell_fault=n%1723==0;input.aux_ok=n%3011!=0;
        supply.bat=7000+noise();supply.ts=560+noise();supply.sys=8000+noise();
        supply.bus=15000+noise();supply.ibat=noise();supply.ibus=400+noise();
        supply.status=(n%180000<2500)?0:9;
        run_ms(20);
        assert(view.mode==ALARM || view.mode==AWAY);
        if(n%3000>=1500){
            const Event *e=priority(&journal);
            if(e){delivery(e->seq);++messages;}
            if(n%3000==1500){ reporter.previous[0]=0;config=(n/3000)%60==0?21:1; }
            if(n%5==0) {
                char body[768];
                if(state_update(&reporter,view,t,body,sizeof body))++states;
                if(config){--config;++events;}
            }
        }
    }
}
bool day_pending(Event *event){
    const Event *e=priority(&journal);
    if(e)*event=*e;
    return e!=NULL;
}
void day_end(void){
    printf("24h ticks=%llu events=%u broker ACKs=%u states=%u discovery+online=%u journal checkpoints=%u siren_ms=%u\n",
           (unsigned long long)((t-start)/20),journal.sequence,messages,states,events,writes,ms);
    assert(t-start==86400000 && journal.sequence>=80 && messages>=80 && messages<300 &&
        events==1920 && states<=5000 && writes<1500 && ms==2099500);
}
#endif
#ifndef DAY
#ifndef OLD
static void powered(unsigned duration){
    for(unsigned k=0;k<duration;k+=20){run_ms(20);assert(view.aux);}
}
// Start with fresh C statics. Pass only the checkpoint through an anonymous file.
static void reboot(char **argv){
    FILE *f=tmpfile();
    assert(f&&fwrite(&saved,sizeof saved,1,f)==1);
    rewind(f);
    assert(dup2(fileno(f),STDIN_FILENO)==STDIN_FILENO);
    execl(argv[0],argv[0],argv[1],"boot",(char *)NULL);
    abort();
}
static void after_boot(int test){
    configure();
    assert(fread(&journal,sizeof journal,1,stdin)==1);
    uint64_t restart=journal.clock;
    if(test==72){
        // Taken off the wall while the panel had no power.
        t=1000;supply.rev_b=supply.wall=true;supply.feed=USB;supply.bell=2000;
        app_main();run_ms(400);assert(journal.walled&&view.wall&&(view.tamper&256));return;
    }
    if(test==86){
        // A cut zone was switched off in setup: its old tamper goes, and the rest can be armed.
        t=1000;rtc_base=journal.rtc;reset_reason=2;settings.zones[5].kind=UNUSED;input.mv[5]=2513;
        app_main();assert(view.tamper==32);run_ms(7000);assert(!view.tamper&&view.ready);arm();return;
    }
    if(test==89){
        // The memory can't be read: nobody knows whether it was armed, so it sounds.
        t=1000;reset_reason=ESP_RST_POWERON;unreadable=true;settings=(Settings){0};journal=(Journal){0};
        app_main();run_ms(4000);assert(view.mode==ALARM&&view.bell&&view.trouble);return;
    }
    if(test==90){
        // The next battery test is 30 days from now, also when the clock did not start at zero.
        t=1000;rtc_base=journal.rtc+5*day;reset_reason=2;settings.sag_mv=500;settings.recovery_mv=100;
        app_main();run_ms(8000);input.key=true;run_ms(5100);input.key=false;supply.status=0;run_ms(1000);
        assert(begin_test());supply.ibat=-900;supply.bat=7800;run_ms(1000);supply.ibat=-60;supply.bat=7990;run_ms(2500);
        assert(journal.pack_test==PASSED&&view.days==30&&journal.due>35*day);return;
    }
    if(test==85){
        // Still off the wall after a restart: the same tamper, not a new one.
        t=1000;rtc_base=journal.rtc;reset_reason=2;supply.wall=true;supply.feed=USB;supply.bell=2000;supply.valid=supply.rev_b=false;
        uint32_t seq=journal.sequence;app_main();
        for(int i=0;i<100;i++){if(i==30)supply.valid=supply.rev_b=true;run_ms(20);assert(view.tamper&256);}
        assert(view.wall);for(int i=0;i<16;i++)assert(journal.history[i].seq<=seq||journal.history[i].reason!=SABOTAGE);return;
    }
    t=1000;rtc_base=journal.rtc;
    if(test>=81&&test<=84){
        // The power comes back in an alarm and there is no pack, or nobody knows yet.
        reset_reason=ESP_RST_POWERON;supply.bat=2500;input.mv[0]=1800;journal.outage=false;
        if(test==81)supply.pd1=supply.pd0=0;
        if(test==82||test==84)supply.pd0=0x24,supply.bus=9000;
        if(test==83)supply.valid=false,supply.bat=8000;
        app_main();run_ms(1000);assert(!view.bell&&view.mode==ALARM&&view.pending);
        if(test==81||test==83){run_ms(700);assert(!view.bell);run_ms(400);assert(view.bell);return;}
        // A 9 V charger may be too small for the siren: first the message, or half a minute.
        if(test==84){run_ms(2000);assert(!view.bell);while(journal.count)delivery(priority(&journal)->seq),run_ms(20);run_ms(40);assert(view.bell);
            input.mv[1]=1800;for(int i=0;i<50;i++){run_ms(20);assert(view.bell);}assert(view.pending);return;}
        run_ms(28500);assert(!view.bell);run_ms(1000);assert(view.bell);run_ms(5000);assert(view.bell);return;
    }
    reset_reason=test==47?ESP_RST_POWERON:2;
    if(test==51)input.lid=true;
    else supply.status=0;
    if(test==61)supply.valid=false;
    if(test==47)journal.floor=true;
    app_main();
    assert(journal.floor==(test==61));
    if(test==51){
        assert(view.tamper==256&&priority(&journal));
        uint32_t seq=priority(&journal)->seq;
        run_ms(600);
        assert(view.tamper==256&&priority(&journal)->seq==seq);
        input.lid=false;run_ms(60);assert(!view.tamper);
        input.lid=true;run_ms(60);assert(view.tamper==256&&priority(&journal)->seq>seq);
        return;
    }
    run_ms(20);
    assert(journal.outage&&view.mode==ALARM&&journal.pack_test==(test==47?UNTESTED:PASSED));
    if(test==61){
        run_ms(5000);assert(!view.bell&&view.floor);
        supply.valid=true;run_ms(100);assert(view.bell);return;
    }
    if(test==47){assert(journal.shed&&!view.aux);return;}
    assert(view.aux&&!journal.shed);
    delivery(priority(&journal)->seq);
    powered(400);assert(!(view.unavailable&4));
    input.mv[2]=1800;powered(60);
    assert(view.trigger==3&&priority(&journal)->zone==3);
    delivery(priority(&journal)->seq);
    // The outage preceded the alarm by two samples. Include the second spent rebooting.
    uint64_t loss=restart-60000-40;
    assert(logical_ms()==restart+t);
    powered(loss+895000-20-logical_ms());
    run_ms(20);assert(journal.shed&&!view.aux&&!resets);
}
#endif
int main(int argc,char **argv){
    int test=atoi(argv[1]);
#ifndef OLD
    if(argc==3){after_boot(test);printf("case %d restored checkpoint\n",test);return 0;}
#endif
    begin();
    switch(test){
    case 2:arm();trip();supply.valid=false;run_ms(5000);assert(view.bell&&view.tx&&view.aux);break;
    case 3:supply.ts=720;run_ms(1000);assert(!power.budget.charge);arm();supply.status=0;trip();assert(view.bell&&view.tx);break;
    case 4:arm();broken=true;trip();assert(view.bell&&view.pending);break;
    case 5:for(int i=0;i<100;i++){request(DENIED);run_ms(20);}arm();assert(journal.count<10);break;
    case 6:journal.pack_test=UNTESTED;supply.bat=6100;run_ms(2000);assert(power.budget.charge);break;
    case 7:arm();trip();run_ms(1500000);assert(!view.bell);input.mv[4]=1800;run_ms(300);
        assert(view.bell && view.trigger==5);break;
    case 10:arm();trip();assert(view.tx);break;
    case 13:input.mv[2]=1800;input.mv[1]=1800;run_ms(100);arm();
#ifndef OLD
        assert(view.bypass==6);input.mv[2]=1200;run_ms(100);input.mv[2]=1800;run_ms(100);
        assert(view.mode==ALARM);
#endif
        break;
    case 14:arm();input.aux_ok=false;run_ms(500);assert(view.mode==ALARM&&view.bell&&!view.aux);
        input.aux_ok=true;run_ms(31000);assert(view.aux);break;
    case 15:arm();trip();supply.status=0;supply.bat=6550;supply.sys=6550;run_ms(500);assert(view.bell);break;
    case 16:{
#ifdef OLD
        Lease lease={0};machine.panel.mode=ALARM;
        for(int i=0;i<20;i++){lease=(Lease){0};assert(siren(&machine,&lease,1,1,i*1000));}
#else
        journal.panel.mode=ALARM;
        for(int i=0;i<20;i++){journal.clock=t;journal.rtc=t+1000;
            t=resume_clock(&journal,t+2000,true);assert(siren_window(&journal,false,t));}
        assert(journal.until-t==881000);
#endif
        break;}
#ifndef OLD
    case 12:input.key=true;run_ms(5100);assert(view.setup);
        request(USB_ON);run_ms(40);assert(usb);run_ms(600000);assert(!usb);break;
    case 17:arm();input.lid=true;run_ms(200);assert(view.bell&&view.trigger==9);break;
    case 18:arm();input.bell_fault=true;run_ms(800);assert(view.bell&&view.trigger==11);break;
    case 19:input.mv[0]=1800;run_ms(100);request(ARM_AWAY);run_ms(100);
        assert(view.mode==OFF&&view.refusal==7&&view.chirp);break;
    case 20:healthy=t;journal.service=true;run_ms(599980);assert(journal.service);
        run_ms(20);assert(!journal.service);healthy=t;
        journal.overflow=true;request(CLEAR);run_ms(40);assert(!journal.overflow);break;
    case 21:arm();input.mv[0]=-1;run_ms(20);assert(view.mode==AWAY);run_ms(140);
        assert(view.mode==ALARM);break;
    case 22:arm();trip();supply.sys=5799;run_ms(40);assert(!view.bell&&view.tx);
        supply.valid=false;run_ms(60000);assert(!view.bell&&view.tx&&view.trouble);
        supply.valid=true;supply.sys=6099;run_ms(100);assert(!view.bell);
        supply.sys=6100;run_ms(100);assert(view.bell);break;
    case 24:{
        input.mv[1]=1800;run_ms(100);
        request(ARM_AWAY);run_ms(1000);
        unsigned chirps=0;bool tone=false;
        for(int i=0;i<40;i++){
            run_ms(20);
            if(!tone&&view.chirp)++chirps;
            tone=view.chirp;
        }
        assert(chirps==3&&view.bypass==2&&journal.events[0].reason==BYPASS);
        input.mv[1]=2300;run_ms(200);assert(view.bell&&view.trigger==2);
        break;}
    case 25:input.key=true;run_ms(5200);assert(view.setup);
        request(USB_ON);run_ms(40);assert(usb);arm();
        assert(!usb&&!view.setup);
        request(DISARM);run_ms(60);input.key=false;run_ms(60);
        input.key=true;run_ms(4900);assert(!view.setup);run_ms(200);assert(view.setup);
        input.key=false;run_ms(599000);assert(view.setup);run_ms(1000);assert(!view.setup);
        input.key=true;run_ms(5100);assert(view.setup);break;
    case 26:supply.valid=false;run_ms(100);assert(!view.ready);
        supply.valid=true;run_ms(3100);assert(view.ready);arm();break;
    case 27:supply.fault[0]=4;run_ms(20);supply.fault[0]=0;
        run_ms(6000);assert(!journal.service);arm();break;
    case 28:arm();trip();for(int i=0;i<8;i++)request(DENIED);
        request(DISARM);run_ms(20);assert(view.mode==OFF&&!view.bell);break;
    case 29:arm();trip();run_ms(900000);assert(!view.bell);
        input.mv[3]=1800;run_ms(200);assert(!view.bell&&view.trigger==4);
        assert(priority(&journal)->zone==4);
        run_ms(601000);input.mv[5]=1800;run_ms(200);
        assert(view.bell&&view.trigger==6&&priority(&journal)->zone==6);break;
    case 32:input.mv[0]=2400;run_ms(100);request(ARM_HOME);run_ms(1200);
        assert(view.mode==OFF&&view.refusal==4&&!view.bell);break;
    case 33:settings.zones[0].kind=ALWAYS;input.mv[0]=1800;run_ms(200);
        assert(view.mode==ALARM);request(DISARM);run_ms(200);request(ARM_AWAY);run_ms(1200);
        assert(view.mode==OFF&&view.refusal==7&&!view.bell);break;
    case 34:arm();trip();supply.sys=5799;run_ms(100);
        for(int i=0;i<100;i++){supply.sys=i%2?5850:5750;run_ms(100);assert(!view.bell&&view.tx);}
        supply.sys=6100;run_ms(100);assert(view.bell&&view.tx);break;
    case 35:{
        arm();uint64_t edge=t+60;trip();
        run_ms(4740);assert(!view.rescue);run_ms(20);assert(view.rescue);
        run_ms(55000);assert(resets==1&&held_bell==1&&view.bell);
        run_ms(5000000);
        assert(resets==4&&held_bell==2&&reset_times[0]==edge+60000&&
               reset_times[1]==edge+360000&&reset_times[2]==edge+1260000&&
               reset_times[3]==edge+4860000&&journal.until==edge+900000);
        break;}
    case 36:input.lid=true;run_ms(5060);assert(view.rescue&&view.mode==OFF);
        delivery(priority(&journal)->seq);run_ms(90000);assert(!view.rescue&&!resets);break;
    case 37:case 38:{
        arm();writes=0;unsigned first=journal.sequence+1;
        for(int i=0;i<300;i++){
            input.mv[0]=1800;run_ms(100);input.mv[0]=1200;run_ms(100);
            if(test==38&&priority(&journal))delivery(priority(&journal)->seq);
        }
        assert(journal.sequence==first+5&&writes<=4);
        if(test==37)assert(priority(&journal)&&priority(&journal)->seq==first&&journal.count<=3);
        printf("300 openings, 6 events, %u saves\n",writes);break;}
    case 39:arm();trip();run_ms(900000);
        for(int i=0;i<2;i++){
            input.mv[0]=1200;run_ms(539700);input.mv[0]=1800;run_ms(300);}
        assert(view.bell);break;
    case 41:{
        arm();trip();uint32_t seq=priority(&journal)->seq;
        delivery(seq);request(DISARM);input.mv[0]=1200;run_ms(100);
        arm();trip();assert(priority(&journal)->reason!=TRIGGER);
        run_ms(8500);assert(priority(&journal)->reason==TRIGGER&&priority(&journal)->seq>seq);break;}
    case 42:{
        // Re-enter app_main with a previously checkpointed image and an RTC delta.
        indexQ=0;memset(qs,0,sizeof qs);
        journal=(Journal){.format=2,.panel.mode=ALARM,.clock=800000,.rtc=t-4000,
                          .until=900000,.unconfirmed=740000,.restart_at=1100000,.restarts=1};
        record(&journal,TRIGGER,1,&view);
        reset_reason=2;app_main();run_ms(20);
        assert(view.bell&&view.rescue&&journal.until==900000&&logical_ms()==805020);
        run_ms(94980);assert(!view.bell&&!resets);
        run_ms(200000);assert(resets==1&&journal.restarts==2);break;}
    case 40:assert(!view.tx || settings.port);settings.port=0;supply.valid=false;
        run_ms(200);journal.count=0;run_ms(20);assert(!view.tx);break;
    case 30:input.mv[2]=1800;run_ms(100);request(ARM_HOME);run_ms(1200);
        assert(view.mode==HOME&&!view.bypass&&!view.bell);break;
    case 43:case 44:case 45:
        if(test==45)settings=(Settings){0};
        input.lid=test!=44;input.key=test!=45;run_ms(5100);
        if(test==44){request(USB_ON);run_ms(90000);pair_end=t;input.lid=true;}
        run_ms(60060);
        assert(view.rescue&&!resets&&!journal.restarts);
        if(test==45){run_ms(600000);assert(!resets);break;}
        if(test==44){
            assert(!view.setup&&usb&&!resets);
            run_ms(usb_end-t-20);assert(usb&&!resets);
            run_ms(20);assert(!usb);
        }else{
            assert(view.setup);
            run_ms(pair_end-t-20);assert(view.setup&&!resets);
            run_ms(20);assert(!view.setup);
        }
        assert(resets==1&&reset_times[0]==t);break;
    case 46:case 47:
        arm();supply.status=0;input.mv[0]=1800;powered(60060);
        assert(resets==1&&reset_times[0]==t&&view.aux&&saved.outage&&!saved.shed);
        reboot(argv);break;
    case 48:case 49:{
        input.lid=true;run_ms(60);input.lid=false;run_ms(55000);
        settings.entry_s=10;
        if(test==48){settings.exit_s=10;request(ARM_AWAY);run_ms(20);}
        else {arm();input.mv[1]=1800;run_ms(60);}
        Mode delay=test==48?EXITING:ENTRY;
        assert(view.mode==delay&&journal.restart_at>t);
        run_ms(9980);assert(view.mode==delay&&view.rescue&&!resets);
        run_ms(20);assert(view.mode==(test==48?AWAY:ALARM));
        assert(resets==1&&reset_times[0]==t);break;}
    case 50:
        for(int home=0;home<2;++home){
            unsigned n=writes;
            request(home?ARM_HOME:ARM_AWAY);run_ms(20);
            assert(writes==n+1&&saved.panel.mode==EXITING&&saved.panel.home==home);
            run_ms(980);assert(writes==n+1);
            run_ms(20);assert(writes==n+2&&saved.panel.mode==(home?HOME:AWAY));
            request(DISARM);run_ms(20);assert(writes==n+3&&saved.panel.mode==OFF);
        }
        break;
    case 51:
        input.lid=true;run_ms(60060);
        assert(resets==1&&saved.tamper==256&&priority(&saved)->reason==SABOTAGE);
        reboot(argv);break;
    case 52:{
        // Fifteen minutes into an outage the detectors are off. Arming still works.
        supply.status=0;run_ms(1000);input.mv[2]=1800;run_ms(900000);
        assert(journal.shed&&!view.aux&&(view.unavailable&4)&&view.ready);
        request(ARM_HOME);run_ms(1100);assert(view.mode==HOME&&!view.bypass);
        request(DISARM);run_ms(1000);
        request(ARM_AWAY);run_ms(1000);
        unsigned chirps=0;bool tone=false;
        for(int i=0;i<40;i++){run_ms(20);if(!tone&&view.chirp)++chirps;tone=view.chirp;}
        assert(view.mode==AWAY&&view.bypass==4&&chirps==3);
        assert(journal.history[(journal.cursor+14)%16].reason==BYPASS||journal.history[(journal.cursor+15)%16].reason==BYPASS);
        input.mv[2]=1200;run_ms(1000);assert(view.bypass==4);
        input.mv[2]=1800;run_ms(1000);assert(view.mode==AWAY);
        // The mains comes back. The detector counts again once it is on and quiet.
        supply.status=9;run_ms(12000);assert(view.aux&&view.bypass==4&&view.mode==AWAY);
        input.mv[2]=1200;run_ms(100);assert(!view.bypass);
        input.mv[2]=1800;run_ms(100);assert(view.mode==ALARM&&view.trigger==3);break;}
    case 53:
        // A cut detector loop refuses, also while the detectors are off.
        supply.status=0;run_ms(1000);run_ms(900000);input.mv[2]=2400;run_ms(100);
        request(ARM_AWAY);run_ms(100);assert(view.mode==OFF&&view.refusal==4);break;
    case 54:
        // Readings stop 800 s into an outage. The detectors still go off at 895 s.
        arm();supply.status=0;run_ms(800000);assert(view.aux&&journal.outage);
        supply.valid=false;run_ms(94000);assert(view.aux);
        run_ms(1100);assert(!view.aux&&journal.shed&&view.mode==AWAY&&view.trouble);
        run_ms(600000);assert(!view.aux);
        supply.valid=true;supply.status=9;run_ms(6000);assert(view.aux&&!journal.outage);break;
    case 55:
        // Readings stop first. Nobody knows about the mains, so count from there.
        arm();supply.valid=false;run_ms(894000);assert(view.aux&&!journal.outage);
        run_ms(1600);assert(!view.aux&&journal.shed);
        supply.valid=true;run_ms(6000);assert(view.aux&&!journal.shed);break;
    case 56:{
        static const struct {int ts,warmth;} at[]={{350,HOT},{360,HOT},{760,COLD},{740,COLD},{880,NO_SENSOR},{0,NO_SENSOR}};
        for(unsigned i=0;i<sizeof at/sizeof *at;i++){
            supply.ts=at[i].ts;run_ms(100);
            assert(view.warmth==at[i].warmth&&view.trouble&&!view.ready&&!power.budget.charge);
            request(ARM_AWAY);run_ms(100);assert(view.mode==OFF&&view.refusal==8);
        }
        supply.ts=560;run_ms(100);assert(!view.warmth&&view.ready&&!view.trouble);arm();
        supply.ts=350;run_ms(100);assert(view.mode==AWAY&&view.trouble&&priority(&journal));
        trip();assert(view.bell);break;}
    case 57:
        // Too warm to charge for four hours. Trouble, but no lock-out.
        supply.ts=400;supply.bat=8100;run_ms(14500000);assert(!view.warmth&&!view.trouble&&view.aux);
        supply.bat=7900;run_ms(14399000);assert(!view.warmth&&!power.budget.charge);
        run_ms(1100);assert(view.warmth==IDLE&&view.trouble&&view.ready);
        supply.ts=500;run_ms(100);assert(!view.warmth&&power.budget.charge&&!view.trouble);
        supply.ts=400;run_ms(100);assert(!view.warmth);arm();break;
    case 58:{
        // Warn a week ahead. An overdue test is trouble, but it arms and charges.
        unsigned seen=journal.sequence;
        journal.due=t+7*day+1000;run_ms(900);assert(view.days==8&&journal.sequence==seen);
        run_ms(200);assert(view.days==7&&journal.sequence==seen+1&&!view.trouble);
        const Event *e=&journal.history[(journal.cursor+15)%16];assert(e->reason==DUE&&e->zone==7);
        journal.due=t+1000;run_ms(900);assert(view.days==1&&!view.trouble&&journal.sequence==seen+1);
        run_ms(200);assert(!view.days&&view.trouble&&view.proof&&view.ready&&power.budget.charge&&!power.budget.slow);
        assert(journal.sequence==seen+3);run_ms(60000);assert(journal.sequence==seen+3);
        arm();break;}
    case 59:{
        settings.sag_mv=500;settings.recovery_mv=100;
        static const struct {int load,after,ibat,mains,result;} run[]={
            {7600,7950,-900,0,PASSED},{7600,7950,-900,9,PASSED},{7400,7950,-900,0,FAILED},
            {7600,7950,-900,9,FAILED},{7600,7950,-900,0,PASSED},{7600,7850,-900,0,FAILED},
            {5900,5900,-900,0,FAILED},{7600,7950,-900,0,PASSED}};
        input.key=true;run_ms(5100);input.key=false;journal.due=t+1000;
        for(unsigned i=0;i<sizeof run/sizeof *run;i++){
            supply.status=0;supply.bat=8000;supply.ibat=-60;run_ms(1000);
            uint64_t due=journal.due;
            assert(begin_test());run_ms(40);assert(view.testing&&!view.ready&&saved.pack_test==FAILED);
            supply.bat=run[i].load;supply.ibat=run[i].ibat;run_ms(1000);
            supply.bat=run[i].after;supply.ibat=-60;supply.status=run[i].mains;run_ms(2500);
            assert(!view.testing&&journal.pack_test==run[i].result&&view.tested==run[i].result);
            assert(run[i].result==PASSED&&!run[i].mains?view.days==30&&journal.due>due:journal.due==due);
            supply.status=9;supply.bat=8000;run_ms(7000);
            request(ARM_AWAY);run_ms(20);
            assert(run[i].result==PASSED?view.mode==EXITING:view.mode==OFF&&view.refusal==3);
            assert(power.budget.charge==(run[i].result==PASSED));
            request(DISARM);run_ms(100);input.key=true;run_ms(5100);input.key=false;run_ms(40);
        }
        // A small siren says nothing about the battery: what was known before counts again.
        for(int k=0;k<3;k++){
            journal.pack_test=k==1?UNTESTED:PASSED;supply.status=0;supply.ibat=-60;run_ms(1000);
            assert(begin_test());run_ms(40);assert(saved.pack_test==FAILED);
            supply.bat=7600;supply.ibat=k==2?-250:-249;run_ms(1000);supply.bat=7950;supply.ibat=-60;run_ms(2500);
            assert(!view.testing&&view.small==(k<2)&&journal.pack_test==(k==1?UNTESTED:PASSED));
            supply.status=9;supply.bat=8000;run_ms(7000);
        }
        // A siren that stayed silent over another fault is no test at all, whatever was known before.
        for(int k=0;k<2;k++){
            journal.pack_test=k?FAILED:PASSED;supply.status=0;supply.bat=8000;supply.ibat=-60;run_ms(1000);
            assert(begin_test());run_ms(20);supply.fault[0]=8;run_ms(3500);
            assert(!view.testing&&view.small==2&&journal.pack_test==(k?FAILED:PASSED));supply.fault[0]=0;run_ms(1000);
        }
        supply.status=9;supply.bat=2500;run_ms(200);assert(journal.pack_test==UNTESTED);
        supply.bat=8000;run_ms(6000);assert(power.budget.charge&&power.budget.slow&&!view.ready);break;}
    case 60:
        // Nothing saved yet. Setup stays open, also without a battery test or supply.
        settings=(Settings){0};input.key=true;run_ms(5100);input.key=false;assert(view.setup);
        run_ms(7200000);assert(view.setup&&!resets);break;
    case 62:{
        // The relay of a detector without power can also stay closed.
        supply.status=0;run_ms(1000);run_ms(900000);request(ARM_AWAY);run_ms(1200);
        assert(view.mode==AWAY&&view.bypass==4&&view.lines[2]==CLOSED);break;}
    case 63:
        // A battery that collapses in its test stays failed until it is changed.
        settings.sag_mv=500;settings.recovery_mv=100;input.key=true;run_ms(5100);
        supply.status=0;run_ms(1000);assert(begin_test());run_ms(40);
        supply.bat=5900;run_ms(4000);assert(journal.pack_test==FAILED);
        supply.bat=8000;run_ms(1000);assert(view.tested==FAILED&&!view.ready);
        supply.status=9;supply.bat=2500;run_ms(1000);assert(view.tested==UNTESTED);break;
    case 64:
        // Off the wall is tamper like an open lid, also while disarmed, and sounds when armed.
        // The sensor looks up to 13 times a second only, so one reading of it lasts for 75 ms.
        supply.rev_b=true;supply.feed=USB;supply.bell=2000;run_ms(2000);assert(!view.wall&&!view.cut&&view.ready&&view.magnet);
        supply.wall=true;run_ms(300);assert(!view.wall);supply.wall=false;run_ms(20);supply.wall=true;run_ms(300);assert(!view.wall);
        run_ms(20);assert(view.wall&&(view.tamper&256)&&!view.ready);
        request(ARM_AWAY);run_ms(40);assert(view.mode==OFF&&view.refusal==4);
        supply.wall=false;run_ms(300);assert(view.wall);run_ms(100);assert(!view.wall&&!view.tamper);arm();
        supply.wall=true;run_ms(460);assert(view.mode==ALARM&&view.bell&&view.trigger==9);break;
    case 67:
        // No magnet yet, as on the bench: nothing to guard. From the first time it was
        // there its absence is tamper, also after a restart, until CLEAR with the code.
        supply.rev_b=true;supply.feed=USB;supply.bell=2000;supply.wall=true;run_ms(3000);
        assert(!view.wall&&!view.tamper&&view.ready&&!journal.walled&&!view.magnet);
        supply.wall=false;run_ms(300);assert(!journal.walled);run_ms(100);assert(journal.walled);run_ms(31000);assert(saved.walled);
        supply.wall=true;run_ms(400);assert(view.wall&&(view.tamper&256));
        request(CLEAR);run_ms(200);assert(!view.wall&&!view.tamper&&!journal.walled);run_ms(3000);assert(view.ready);
        supply.wall=false;run_ms(400);arm();supply.wall=true;run_ms(460);assert(view.mode==ALARM&&view.trigger==9);
        request(CLEAR);run_ms(200);assert(view.wall&&journal.walled);break;
    case 65:
        // The voltage at the siren: a cut, a short, and a siren that stays silent.
        supply.rev_b=true;supply.feed=ADAPTER;supply.bell=2000;run_ms(2000);assert(!view.cut);
        supply.bell=10900;run_ms(100);assert(view.cut&&(view.tamper&1024));
        supply.bell=2000;run_ms(100);assert(!view.cut);
        supply.bell=0;run_ms(100);assert(view.cut);
        supply.bell=2000;run_ms(100);arm();input.mv[0]=1800;run_ms(180);assert(view.bell&&!journal.bell_failed);
        supply.bell=12000;run_ms(1000);assert(!journal.bell_failed);
        supply.bell=2000;run_ms(100);assert(view.bell&&journal.bell_failed&&view.trouble);break;
    case 66:
        // A transformer at the 12 V terminals is trouble, and nothing else changes.
        supply.rev_b=true;supply.feed=USB;supply.bell=2000;run_ms(2000);assert(!view.trouble&&view.feed==USB);
        supply.wrong=true;run_ms(100);assert(view.trouble&&view.wrong_supply&&view.ready&&view.mains);arm();break;
    case 72:
        // One reading "off the wall" and then none at all is not three.
        supply.rev_b=true;supply.feed=USB;supply.bell=2000;run_ms(31000);assert(saved.walled);
        supply.wall=true;run_ms(20);supply.valid=false;run_ms(400);assert(!view.wall&&!view.tamper);
        reboot(argv);break;
    case 70:
        // Repaired faults clear by themselves after ten minutes. The wall sensor obeys only the code.
        supply.rev_b=true;supply.feed=USB;supply.bell=2000;run_ms(2000);assert(journal.walled);
        supply.wall=true;run_ms(400);assert(view.wall&&(view.tamper&256));delivery(priority(&journal)->seq);
        healthy=t;journal.service=true;run_ms(601000);assert(!journal.service);
        assert(view.wall&&(view.tamper&256)&&journal.walled);break;
    case 71:{
        // A siren with 1000 uF behind two 1 kohm stays above 6 V for a second after it stops.
        supply.rev_b=true;supply.feed=USB;supply.bell=2000;settings.sag_mv=500;settings.recovery_mv=100;
        input.key=true;run_ms(5100);input.key=false;supply.status=0;supply.feed=NEITHER;run_ms(1000);
        double v=7500;assert(begin_test());supply.ibat=-900;
        for(int i=0;i<250;i++){
            supply.bell=view.bell?12000:(int)v;
            if(!view.bell&&i>20){v=2000+(v-2000)*0.98809;supply.ibat=-60;}
            run_ms(20);
        }
        assert(!view.cut&&!(view.tamper&1024)&&journal.pack_test==PASSED);break;}
    case 73:
        // U13 silent since the start: trouble for as long as it lasts, and no magnet was seen.
        supply.rev_b=supply.deaf=true;supply.feed=NEITHER;supply.bell=2000;run_ms(660000);
        assert(view.trouble&&!journal.walled);
        supply.deaf=false;supply.feed=USB;supply.wall=true;run_ms(1000);assert(!view.wall&&!view.tamper);break;
    case 74:
        // The pack is pulled out while armed. The supply carries the siren or the detectors, not both.
        supply.rev_b=true;supply.feed=USB;supply.bell=2000;run_ms(6000);arm();
        supply.bat=0;run_ms(1000);assert(view.aux&&view.trouble&&view.mode==AWAY);
        input.mv[0]=1800;supply.bell=12000;run_ms(400);assert(view.bell&&!view.aux&&view.mode==ALARM);
        // When the siren is done the detectors come back, and one of them counts. Nobody has disarmed yet.
        supply.bell=2000;input.mv[0]=1200;run_ms(905000);assert(!view.bell&&view.aux&&view.mode==ALARM);
        run_ms(700000);input.mv[2]=1800;run_ms(400);assert(view.bell&&!view.aux&&view.trigger==3);input.mv[2]=1200;
        request(DISARM);run_ms(300);assert(!view.bell&&view.aux);
        supply.pd0=0;supply.pd1=0x44;supply.bus=5000;run_ms(1000);assert(!view.aux);break;
    case 75:
        // Asked to charge and nothing happens for a minute: trouble, until it does.
        run_ms(6000);supply.bat=7500;supply.phase=0;run_ms(59000);assert(!view.trouble&&power.budget.charge);
        run_ms(2000);assert(view.trouble);supply.phase=3;run_ms(100);assert(!view.trouble);
        supply.bat=7950;supply.phase=0;run_ms(120000);assert(!view.trouble);break;
    case 76:
        // The siren's wire is cut while it sounds: nothing tells, and what was known stays.
        supply.rev_b=true;supply.feed=USB;supply.bell=10900;run_ms(3200);assert(view.cut);
        journal.panel.mode=machine.panel.mode=ALARM;run_ms(500);assert(view.bell);
        supply.bell=12000;run_ms(3000);assert(view.bell&&view.cut&&(view.tamper&1024));
        // And no reading of the battery is not "no battery": the detectors stay on.
        supply.valid=false;supply.bat=0;run_ms(1000);assert(view.bell&&view.aux);break;
    case 77:{
        // A siren near one ampere: the battery helps the supply out. That is no power cut.
        arm();trip();run_ms(200);unsigned seen=journal.sequence;
        supply.status=9|0x80;for(int i=0;i<800;i++){supply.bat=8000-i/4;run_ms(20);}
        assert(power.budget.deficit&&view.mains&&!journal.outage&&journal.sequence==seen&&view.bell);
        request(DISARM);run_ms(100);assert(journal.outage);break;}
    case 78:
        // The memory was unreadable: an alarm without a code to end it. PAIR for five seconds does.
        settings=(Settings){0};journal.panel.mode=machine.panel.mode=ALARM;run_ms(1000);assert(view.bell&&view.mode==ALARM);
        input.key=true;run_ms(4900);assert(view.bell);run_ms(300);assert(!view.bell&&view.mode==OFF&&!view.setup);
        input.key=false;run_ms(100);input.key=true;run_ms(5100);assert(view.setup);break;
    case 79:
        // With a code in the memory PAIR ends nothing.
        arm();trip();input.key=true;run_ms(20000);assert(view.bell&&view.mode==ALARM);break;
    case 80:
        // A USB charger that can't charge the battery is trouble once the battery needs it.
        supply.pd1=0x48;supply.pd0=0x14;supply.bus=5000;run_ms(7000);
        assert(view.weak==2&&!view.trouble&&!view.limited&&view.mains);
        supply.bat=7899;run_ms(100);assert(view.trouble);supply.bat=7900;run_ms(100);assert(!view.trouble);
        supply.bat=7500;supply.pd0=0x24;supply.bus=9000;run_ms(7000);assert(view.weak==1&&!view.trouble&&power.budget.charge);break;
    case 86:input.mv[5]=2513;run_ms(31000);assert(saved.tamper==32);request(ARM_AWAY);run_ms(40);assert(view.mode==OFF&&view.refusal==4);reboot(argv);break;
    case 87:
        // On reserve the detectors stop below 6.6 V under load, before their quarter of an hour.
        arm();supply.status=0;supply.bat=6600;run_ms(2000);assert(view.aux&&!journal.shed);
        supply.bat=6599;run_ms(40);assert(!view.aux&&journal.shed&&view.mode==AWAY);break;
    case 88:
        // USB data and the siren button belong to setup.
        request(USB_ON);run_ms(100);assert(!view.usb);request(TEST_BELL);for(int i=0;i<60;i++){run_ms(20);assert(!view.bell&&!machine.test);}
        input.key=true;run_ms(5100);input.key=false;assert(view.setup);
        request(USB_ON);run_ms(100);assert(view.usb);request(TEST_BELL);run_ms(200);assert(view.bell);break;
    case 89:case 90:arm();request(DISARM);run_ms(31000);assert(saved.rtc);reboot(argv);break;
    case 91:
        // A radio that does not answer stays on the page. Other faults of the past clear by themselves.
        part_error(4);run_ms(1300000);assert(view.trouble&&view.ill==4);
        atomic_store(&part,0);run_ms(601000);assert(!view.trouble&&!view.ill);arm();break;
    case 92:
        // "Arm home" that watches no door is no alarm.
        for(int i=0;i<NZONE;i++)settings.zones[i].home=false;
        request(ARM_HOME);run_ms(40);assert(view.mode==OFF&&view.refusal==9);
        // A panic button watches no door either, ticked or not.
        settings.zones[7].kind=ALWAYS;request(ARM_HOME);run_ms(40);assert(view.mode==OFF&&view.refusal==9);
        settings.zones[7].home=true;request(ARM_HOME);run_ms(40);assert(view.mode==OFF&&view.refusal==9);settings.zones[7].home=false;
        settings.zones[7].kind=CONTACT;settings.zones[3].home=true;settings.zones[3].kind=UNUSED;request(ARM_HOME);run_ms(40);assert(view.mode==OFF&&view.refusal==9);
        settings.zones[3].kind=CONTACT;request(ARM_HOME);run_ms(1200);assert(view.mode==HOME);request(DISARM);run_ms(100);
        settings.zones[3].home=false;arm();break;
    case 93:
        // Below 7.6 V a good battery can fail its test, so that waits. An old fault of the siren does not count.
        settings.sag_mv=500;settings.recovery_mv=100;input.key=true;run_ms(5100);input.key=false;
        supply.status=0;supply.bat=7599;run_ms(1000);assert(!begin_test());supply.bat=7600;run_ms(100);
        journal.bell_failed=true;assert(begin_test());supply.ibat=-900;supply.bat=7200;run_ms(1000);
        supply.ibat=-60;supply.bat=7590;run_ms(2500);assert(journal.pack_test==PASSED);break;
    case 94:{
        // A fault that is reported again and again is one fault. It is over ten minutes after the last time.
        uint32_t was=journal.sequence;
        for(int i=0;i<1500;i++){service_error();run_ms(1200);assert(view.trouble);}
        assert(journal.sequence==was+1);run_ms(580000);assert(view.trouble&&journal.sequence==was+1);
        run_ms(20000);assert(!view.trouble&&journal.sequence==was+2);arm();break;}
    case 85:supply.rev_b=true;supply.feed=USB;supply.bell=2000;run_ms(2000);supply.wall=true;run_ms(31000);assert(saved.tamper==256&&saved.walled);reboot(argv);break;
    case 81:case 82:case 83:case 84:arm();trip();run_ms(200);assert(saved.panel.mode==ALARM);reboot(argv);break;
    case 61:
        arm();trip();supply.status=0;supply.sys=5700;run_ms(40000);assert(!view.bell&&saved.floor);
        reboot(argv);break;
#endif
    default:abort();
    }
    printf("case %d mode=%d bell=%d tx=%d guard=%d\n",test,view.mode,view.bell,view.tx,fed);
}
#endif
