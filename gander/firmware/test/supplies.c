// The guard (main.c) and the supply task (charger.c) together on a small model of the supplies:
// adapter, USB, U10, U11, the charger and a pack that may be missing. Currents and times are rough.
#define _GNU_SOURCE
#ifdef __APPLE__   // macOS hides getcontext and its relatives without this
#define _XOPEN_SOURCE 600
#define _DARWIN_C_SOURCE
#endif
#include "app.h"
#include <ucontext.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#define ESP_ERROR_CHECK(x) assert((x)==0)
#define configASSERT assert
#define pdTRUE 1
#define pdPASS 1
#define ESP_MAC_WIFI_STA 0
#define ESP_RST_POWERON 1
typedef unsigned TickType_t;
#define pdMS_TO_TICKS(x) (x)
typedef struct {unsigned size,full;char data[600];} Queue;
typedef Queue *QueueHandle_t;
static Queue qs[8]; static int indexQ;
Queue *xQueueCreate(int n,int size){Queue *q=qs+indexQ++;assert(size<=600);q->size=size;return q;}
int xQueueSend(Queue *q,const void *d,int w){memcpy(q->data,d,q->size);return q->full=1;}
int xQueuePeek(Queue *q,void *d,int w){if(q->full)memcpy(d,q->data,q->size);return q->full;}
int xQueueReceive(Queue *q,void *d,int w){int ok=xQueuePeek(q,d,w);q->full=0;return ok;}
#define xQueueOverwrite(q,p) xQueueSend(q,p,0)
#define xQueueReset(q) ((q)->full=0)
static uint64_t us, rtc_off=1000000;
static ucontext_t sched, ctx[2]; static uint64_t wakeup[2]; static int cur;
static void nap(uint64_t until){wakeup[cur]=until;swapcontext(&ctx[cur],&sched);}
int64_t esp_timer_get_time(void){return us;}
uint64_t esp_rtc_get_time_us(void){return us+rtc_off;}
static bool booting; void vTaskDelay(int d){if(booting)us+=d*1000;else nap(us+d*1000);}
unsigned xTaskGetTickCount(void){return us/1000;}
void xTaskDelayUntil(unsigned *w,unsigned d){*w+=d;uint64_t t=*w*1000ull;if(t<us)t=us;nap(t);}
typedef struct {int timeout_ms,trigger_panic;} esp_task_wdt_config_t;
int esp_task_wdt_reconfigure(esp_task_wdt_config_t *w){return 0;}
int esp_task_wdt_add(void*u){return 0;} int esp_task_wdt_reset(void){return 0;}
static int reset_reason=1; int esp_reset_reason(void){return reset_reason;}
int esp_read_mac(uint8_t *m,int w){memset(m,0,6);return 0;}
#define xTaskCreatePinnedToCore(...) pdPASS
#define xTaskCreate(...) pdPASS
bool store_init(Journal *j){return true;} void board_init(void){} void start_network(void){} void key_release(void){}
static Inputs input={.rail=3300,.aux_ok=true}; Inputs scan(void){return input;}
bool radio_quiet(void){return false;} int signal_dbm(void){return -60;} bool broker_online(void){return true;} void usb_data(bool on){} void notify_network(void){}
static unsigned restarts; void hold_bell(void){} void esp_restart(void){restarts++;}
void retain_journal(Journal *j){} 
Settings settings; char unit_key[17]="test";
#include "main.c"
void checkpoint(Journal *j){++j->revision;} uint32_t committed(void){return journal.revision;}
// ---------------------------------------------------------------- the circuit
enum {NONE,GOOD,HICCUP,RIPPLE,AC16,CC} kind; static double usb_v, usb_contract; static int pd0_,pd1_; static bool pack=true;
static double vin, vt, vu, bat=8.0, isrc, energy; static uint64_t hic_off, over, u11_on, u10_on; static double uvlo;
static uint8_t breg[0x50], ereg[32]; static bool deaf; static int glitch; static uint64_t adc_done; static bool brown; static unsigned brownouts;
static double aux_w=4.2, guard_off=0, ilim=1.2, rip=1.0; static bool u11_dead; static uint64_t dcdc_on; static int quiet_log;
static bool tripped, mute; static double node=2.5; static uint64_t woke;
static bool bell_on,aux_on; static double bell_w=13.9, tol=1.0, usb_ramp=75e3, cable=0.15, vdc=12.2;
void drive(const View *v){bell_on=v->bell;aux_on=v->aux;}
static unsigned r16(int r){return breg[r]<<8|breg[r+1];}
static void plant(double dt){ // dt in us
    double ms=us/1000.0;
    bool dc_off=(ereg[7]&4)&&(ereg[5]&4)&&(ereg[0x0b]&4), usb_off=(ereg[7]&8)&&(ereg[5]&8)&&(ereg[0x0b]&8);
    // sources
    double voc=0,r=cable;
    if(kind==GOOD)voc=vdc;
    if(kind==HICCUP)voc=us<hic_off?0:vdc; if(kind==CC)voc=vdc;
    if(kind==RIPPLE)voc=vdc;
    if(kind==AC16){voc=16*1.4142*sin(6.283185*50.01*ms/1000);}
    bool from_dc=u11_on&&us>=u11_on, from_usb=u10_on&&us>=u10_on;
    double want=0, sysP=0.8+(aux_on?aux_w:0)+(bell_on?bell_w:0);
    bool chg=(breg[0x0f]&32)&&(ereg[7]&16)&&!(ereg[0x0b]&16);
    double ask=(r16(3)&511)*0.01; bool takes=pack&&chg&&(tripped||bat<8.25);
    double pin=(sysP+(takes?ask*8.4:0))/0.90;
    double lim=(r16(6)&511)*0.01; if(breg[0x14]&2) lim=fmin(lim,0.385);
    double dpm=breg[5]*0.1;
    // which one feeds IN: the higher
    double va=from_dc?voc:0, vb=from_usb?usb_v:0;
    bool dcfeeds=va>=vb; double e=dcfeeds?va:vb, rr=dcfeeds?r+0.28:0.2;
    double i=0; 
    if(e>4){ i=fmin(lim,pin/fmax(e-0.3,1)); if(e-i*rr<dpm) i=fmax(0,(e-dpm)/rr); }
    if(kind==CC&&dcfeeds&&i>ilim)i=ilim;
    if(kind==RIPPLE&&dcfeeds&&i>0){ // full-wave rectified supply, the ripple grows with the load
        double ph=fmod(ms,10)/10; e-=rip*i*ph; }
    vin=e>4?e-i*rr:0; isrc=i;
    bool held=kind==CC&&dcfeeds&&i>=ilim-1e-6&&pin/fmax(e-.3,1)>ilim&&lim>ilim; if(held)vin=fmax(dpm,pin/ilim*0);
    vt=voc-(dcfeeds?i*r:0); if(held)vt=dpm+i*0.28; if(kind==RIPPLE&&dcfeeds)vt-=rip*i*fmod(ms,10)/10; if(vt<0)vt=0;
    vu=usb_v-(dcfeeds?0:i*0.1); if(vu<0)vu=0;
    if(kind==HICCUP&&dcfeeds&&i>ilim){ if(!over)over=us; if(us-over>10000){hic_off=us+800000;over=0;} } else over=0;
    // U11: average over 40 ms above 10.5 V, lets go below 9.6; U10 follows its own slope
    uvlo+=(vt-uvlo)*dt/20000; 
    bool want11=!dc_off&&!u11_dead&&uvlo>(u11_on?9.6:10.5)&&vt<17; if(!want11)u11_on=0; else if(!u11_on)u11_on=us+5000;
    bool want10=!usb_off&&usb_v>4; if(!want10)u10_on=0; else if(!u10_on)u10_on=us+(uint64_t)(usb_ramp*usb_v/15);
    double have=vin*i*0.90; static double sysv=8;
    static double deficit_us;
    if(!pack){ if(have<sysP*0.93) deficit_us+=dt; else deficit_us=0; if(deficit_us>1000)brown=true; }
    bool pg=vin>4.0; double ichg=takes?fmin(ask,fmax(0,(have-sysP)/bat)):0; double ib=pack&&!tripped&&have<sysP?-(sysP-have)/bat:ichg;
    // BAT: a pack, or two capacitors that the charger holds up while charging is on (BQ25798 p33)
    if(pack&&!tripped) node=bat+ib*0.08;
    else if(chg&&pack) { node=bat+0.7; if(!woke)woke=us+2500000; if(us>=woke){tripped=false;woke=0;} }
    else if(chg){ node+=ask*dt/20; ib=ichg=0.02; if(node>8.3&&mute)node=8.3; if(node>8.63){ breg[0x26]|=32; breg[0x27]|=64; node=8.46; } }
    else { node=fmax(2.5,node-(breg[0x0f]&64||!mute?0.03:3e-6)*dt/20); woke=0; }
    (void)sysv;(void)want;
    breg[0x1b]=(pg?9:0)|(i>=lim-0.001&&i>0&&pin/fmax(e-.3,1)>lim?128:0)|(held||(e-i*rr<dpm+.01&&e>4)?64:0);
    breg[0x1d]=node>3; breg[0x1c]=(!chg?0:takes?3:7)<<5;
    if(adc_done&&us>=adc_done){ adc_done=0; breg[0x2e]&=~128; int v[]={(int)(i*1000),(int)(ib*1000),(int)(vin*1000),0,0,(int)(node*1000),(int)(fmax(node,pg?7.0:0)*1000),560};
        for(int k=0;k<8;k++){ if(k==3||k==4)continue; int reg=0x31+2*k; breg[reg]=v[k]>>8; breg[reg+1]=v[k]; } }
}
static void i2c(int bytes){nap(us+60+bytes*90);}
static int bus_err; 
void bus_init(void){} void bus_reset(void){}
bool bus_read(int addr,uint8_t r,uint8_t *d,size_t n){
    i2c(3+n); if(bus_err)return false;
    if(addr==8){ if(usb_v<4)return false; *d=r?pd1_:pd0_; return true; }
    memcpy(d,breg+r,n); if(r==0x26)breg[0x26]=breg[0x27]=0; return true; }
bool bq_write(uint8_t *b,size_t len){ i2c(1+len); if(bus_err)return false; memcpy(breg+b[0],b+1,len-1); if(b[0]==0x10)breg[0x10]&=~8; if(b[0]==0x2e&&(b[1]&128))adc_done=us+144000; return true; }
bool ext_write(uint8_t r,uint8_t v){ i2c(4); if(bus_err||deaf)return false; if(glitch&&!--glitch)return false; ereg[r]=v; return true; }
static bool away;
bool ext_read(uint8_t r,uint8_t *v){ i2c(5); if(bus_err||deaf)return false; if(glitch&&!--glitch)return false; *v=r==0?0x81:r==13?(away?32:0):ereg[r]; return true; }
bool ext_adc(int ch,int *code){ if(!ext_write(0x11,ch))return false; i2c(5); double v=ch==0?vt:ch==1?vu:ch==7?(bell_on?11.9:2.0):0; *code=(int)(v*tol*1000*4096/11/3300); if(*code>4095)*code=4095; return true; }
static bool known_; bool board_known(void){return known_;} void board_learn(void){known_=true;}
static void src(void){power_task(NULL);} static void grd(void){guard(NULL);}
static char st0[2][1<<16];
// ---------------------------------------------------------------- record
static uint32_t lastseq; static char last[200]; static unsigned changes; static uint64_t t0;
static unsigned lost,restored,swaps; static int lastsw=-1;
static void look(void){
    char s[200]; int sw=ereg[7]?ereg[0x0b]&12:0;
    snprintf(s,sizeof s,"feed=%d sw=%s%s mA=%d mains=%d limited=%d aux=%d bell=%d light=%d wrong=%d wall=%d walled=%d tamper=%d shed=%d mode=%s",
        view.feed,sw&4?"DC_OFF ":"",sw&8?"USB_OFF":"",(r16(6)&511)*10*!(breg[0x14]&2)+(breg[0x14]&2?350:0),view.mains,view.limited,view.aux,view.bell,view.light,view.wrong_supply,view.wall,journal.walled,view.tamper,journal.shed,mode_name(view.mode));
    if(sw!=lastsw){ swaps++; lastsw=sw; }
    if(strcmp(s,last)){ if(!quiet_log)printf("%9.3f %s\n",us/1e6,s); strcpy(last,s); changes++; }
    while(lastseq<journal.sequence){ ++lastseq; for(int i=0;i<16;i++)if(journal.history[i].seq==lastseq){ Event e=journal.history[i]; if(e.reason==LOST)lost++; if(e.reason==RESTORED)restored++; if(!quiet_log||e.reason==TRIGGER||e.reason==SABOTAGE)printf("%9.3f   EVENT %s %u\n",us/1e6,reason_name(e.reason),e.zone);} }
}
static void run(double sec){
    uint64_t end=us+(uint64_t)(sec*1e6);
    while(us<end){
        uint64_t n=us+200; if(n>wakeup[0])n=wakeup[0]; if(n>wakeup[1])n=wakeup[1]; if(n>end)n=end; if(n<us)n=us;
        if(n>us){ double dt=n-us; us=n; plant(dt);} 
        for(int k=0;k<2;k++) if(wakeup[k]<=us){ cur=k; swapcontext(&sched,&ctx[k]); if(k==1)look(); }
        if(brown&&!pack){ brown=false; brownouts++; printf("%9.3f   *** SYS collapsed: the board resets\n",us/1e6); return; }
    }
}
static void boot(void){
    memset(breg,0,sizeof breg); breg[9]=5;breg[0x17]=0x7a;breg[10]=0x40;breg[15]=0x20;breg[17]=0x40;breg[6]=1;breg[7]=44;breg[0x14]=6;breg[5]=43;breg[0x10]=0x30;
    settings.port=1883;settings.exit_s=1;settings.gate_ms=500;settings.sag_mv=500;settings.recovery_mv=100;
    for(int i=0;i<8;i++){settings.zones[i].kind=i==2?MOTION:CONTACT;settings.zones[i].home=i!=2;input.mv[i]=1200;}
    us=400000; booting=true; app_main(); booting=false; if(!journal.pack_test){journal.pack_test=PASSED;} journal.due=40*day;
    { uint64_t keep=us; bool p=pack; pack=true; node=p&&!tripped?bat:2.5; for(int k=0;k<5000;k++)plant(200); u11_on=u11_on?1:0; u10_on=u10_on?1:0; plant(200); pack=p; node=pack&&!tripped?bat:2.5; us=keep; }
    us-=250000; for(int k=0;k<2;k++){ getcontext(&ctx[k]); ctx[k].uc_stack.ss_sp=st0[k]; ctx[k].uc_stack.ss_size=sizeof st0[k]; ctx[k].uc_link=NULL; makecontext(&ctx[k],k?grd:src,0); wakeup[k]=k?us+250000+(uint64_t)(guard_off*1000):us; }
}
static void usb_on(void){usb_v=15;pd1_=0x48;pd0_=0x44;} static void usb_out(void){usb_v=0;pd0_=pd1_=0;}
static void note(const char *s){printf("%9.3f -- %s\n",us/1e6,s);}
static void zero(void){changes=swaps=lost=restored=0;}
static void sum(const char *s){printf("%9.3f == %s: %u switchings, mains_lost %u, restored %u, outage=%d shed=%d aux=%d unavailable=%u trouble=%d wrong=%d\n",us/1e6,s,swaps,lost,restored,journal.outage,journal.shed,view.aux,view.unavailable,view.trouble,view.wrong_supply);}
#include "supplies.h"
int main(int c,char **v){ for(int i=2;i<c;i++){ double x=atof(strchr(v[i],(char)61)+1); if(*v[i]==(char)114)rip=x; if(*v[i]==(char)108)ilim=x; if(*v[i]==(char)116)tol=x; if(*v[i]==(char)99)cable=x; if(*v[i]==(char)118)vdc=x; if(*v[i]==(char)117)usb_ramp=x; if(*v[i]==(char)111)guard_off=x; } setvbuf(stdout,NULL,_IOLBF,0); scenario(v[1]); return 0; }
