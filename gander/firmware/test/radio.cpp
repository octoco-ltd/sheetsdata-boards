// Host RadioLib, real lora.cpp. Only the SPI/GPIO/time and panel boundary are fakes.
#include <cstdint>
#include <cstddef>
#define RTC_NOINIT_ATTR
#define ESP_RST_POWERON 1
static bool warm;
static int esp_reset_reason(){return !warm;}
static uint32_t esp_crc32_le(uint32_t v,const uint8_t *p,size_t n){
    while(n--)v=31*v+*p++;
    return v;
}
#include "lora.cpp"
#include <map>
#include <string>
#include <stdexcept>

#ifndef DAY
Settings settings{};
#endif
static std::map<std::string,Bytes> flash;
static unsigned writes, failAt, delivered, commands, downCount, expected, nonce;
static bool missing, offline=true, failed;
static uint8_t nwk[16], app[16];
static uint64_t finish;
static unsigned totalAir, peakAir;
static bool day, urgentTest, dataTest, disarmTest, listenTest, outageTest, hangTest, deadTest, flakyTest, five;
static unsigned hangs, faults;
static unsigned disarms, authCalls;
static std::vector<uint64_t> attempts;
extern "C" {
#ifdef DAY
void day_start(void);
void day_tick(uint64_t);
bool day_pending(Event *);
void day_end(void);
#else
void day_start(void){}
void day_tick(uint64_t){}
bool day_pending(Event *){return false;}
void day_end(void){}
#endif
}
static Event alarmEvent{1,TRIGGER,3,ALARM,1,8000};
#ifndef DAY
uint64_t time_ms(){return us/1000;}
uint64_t logical_ms(){return time_ms();}
#endif
void pause_ms(unsigned ms){
    us+=ms*1000ULL;
    if(hangTest)stuck=us>300000000;
    if(deadTest){dead=us>300000000;offline=!dead;}
    if(flakyTest&&delivered&&faults<packets)dead=true;
    if(outageTest)missing=us>600000000&&us<21600000000; // no gateway from minute 10 to 360
    if(day) day_tick(us/1000);
    if(finish && us/1000>=finish) throw 1;
}
bool fallback(){return day ? us/1000%60000<30000 : offline;}
bool pending(Event *e){
    if(day)return day_pending(e);
    if((listenTest||hangTest||deadTest||flakyTest)&&delivered)return false;
    if(outageTest&&(us<1200000000||delivered))return false;
    *e=alarmEvent;
    if(urgentTest && us<40000000)e->reason=LOST;
    return true;
}
bool radio_pending(Event *e,unsigned mask){return pending(e);}
bool can_transmit(){return true;}
#ifndef OLD
Action authenticate(char *body,uint32_t id){
    assert(disarmTest && id==UINT32_MAX);
    ++authCalls;
    if(!strcmp(body,"DISARM 012345")){++disarms;return DISARM;}
    assert(!strcmp(body,"DISARM 012346"));
    return DENIED;
}
#endif
#ifndef DAY
bool request(Action a){assert(a==ARM_HOME);++commands;return true;}
void delivery(uint32_t id){assert(id==1);++delivered;}
void service_error(){assert(failed||(dead&&faults<100));++faults;if(flakyTest)dead=false;}
void part_error(uint8_t which){assert((failed||stuck||dead)&&which==4&&hangs<100);++hangs;}
#endif
void silent_radio(bool on){
#ifndef OLD
    assert(!on);
#endif
}
#ifndef DAY
View snapshot(){View v{};v.mode=ALARM;v.sounding=hangTest||(listenTest&&us<900000000);return v;}
#endif
bool write_data(const char *k,const void *buf,size_t n){
    if(++writes==failAt || failed) return false;
    const auto *p=static_cast<const uint8_t*>(buf);
#ifndef OLD
    if(!strcmp(k,"air1")){
        Ledger next{};
        memcpy(&next,buf,sizeof next);
        unsigned current=0;
        for(unsigned ms:next.air)current+=ms;
        peakAir=std::max(peakAir,current);
        assert(current<=33000);
        unsigned slot=(next.time/300000)%13;
        Ledger old{};
        if(flash.count(k))memcpy(&old,flash[k].data(),sizeof old);
        totalAir+=next.air[slot]-(old.time/300000==next.time/300000?old.air[slot]:0);
    }
#endif
    flash[k]=Bytes(p,p+n);
    return true;
}
bool read_data(const char *k,void *buf,size_t n,bool *empty){
    *empty=!flash.count(k);
    if(*empty || flash[k].size()!=n)return false;
    memcpy(buf,flash[k].data(),n);
    return true;
}

// Private test network, LoRaWAN 1.0.x. Compute the MIC and payload with
// independently assembled server blocks and the bundled AES implementation.
static void mic(Bytes &frame,uint8_t *k,bool down=false){
    RadioLibSoftwareAES128 aes;
    aes.init(k);
    Bytes data;
    if(k==nwk){
        data={0x49,0,0,0,0,uint8_t(down),4,3,2,1,frame[6],frame[7],0,0,0,uint8_t(frame.size())};
    }
    data.insert(data.end(),frame.begin(),frame.end());
    uint8_t tag[16];
    aes.generateCMAC(data.data(),data.size(),tag);
    frame.insert(frame.end(),tag,tag+4);
}
static void payload(Bytes &frame,bool down){
    uint8_t a[16]={1,0,0,0,0,uint8_t(down),4,3,2,1,frame[6],frame[7],0,0,0,1},stream[16];
    RadioLibSoftwareAES128 aes;
    aes.init(app);
    aes.encryptECB(a,16,stream);
    unsigned first=9+(frame[5]&15);
    for(unsigned i=first;i<frame.size();++i) frame[i]^=stream[i-first];
}
static void server(){
    assert(uplink.size()>=12);
    bool join=uplink[0]==0;
    if(!join||!dataTest)attempts.push_back(us/1000);
    Bytes frame(uplink.begin(),uplink.end()-4);
    mic(frame,join?settings.app_key:nwk);
    assert(frame==uplink);
    reply.clear();
    if(join){
        ++joins;
        assert(frame.size()==23 && frame[9]==(uint8_t)settings.dev_eui);
        nonce=frame[17]+256*frame[18];
        if(missing)return;
        reply={0x20,uint8_t(joins),0,0,1,0,0,4,3,2,1,0,1};
        // Five more channels, 867.1 to 867.9 MHz, as most servers give them.
        if(five)for(unsigned i=0;i<16;++i){
            unsigned f=8671000+2000*(i/3);
            reply.push_back(i<15?f>>8*(i%3):0);
        }
        unsigned body=reply.size()+3;
        mic(reply,settings.app_key);
        RadioLibSoftwareAES128 aes;
        aes.init(settings.app_key);
        uint8_t block[16]={1,uint8_t(joins),0,0,1,0,0,frame[17],frame[18]};
        aes.encryptECB(block,16,nwk);
        block[0]=2;
        aes.encryptECB(block,16,app);
        uint8_t cipher[32];
        aes.decryptECB(reply.data()+1,body,cipher);
        memcpy(reply.data()+1,cipher,body);
        return;
    }
    ++packets;
    assert(frame[0]==0x80 && frame[6]+256u*frame[7]==expected++);
    frame.resize(frame.size()-4);
    payload(frame,false);
    int port=8+(frame[5]&15);
    if(((listenTest||hangTest||deadTest||flakyTest)&&delivered)||(outageTest&&(us<1200000000||delivered)))assert(frame[port]==10 && frame[port+1]==(0x10|ALIVE) && frame[port+3]==0);
    else assert(frame[port]==10 && frame[port+1]==(0x10|alarmEvent.reason) && frame[port+3]==alarmEvent.zone);
    if(dataTest)return;
    if(missing)return;
    ++downCount;
    reply={0x60,4,3,2,1,0x20,uint8_t(downCount),0,11,0x12,0,0,0,1};
    if(listenTest)reply[13]=downCount;
    if(disarmTest&&downCount>1){
        reply[9]=0x13;
        reply[13]=downCount==5?4:downCount;
        if(downCount>=3){
            std::string pin=downCount==3?"012346":"012345";
            reply.insert(reply.end(),pin.begin(),pin.end());
        }
    }
    payload(reply,true);
    mic(reply,nwk,true);
}
static void init(GanderRadio &r){
    ConfigLoRa_t cfg;
    cfg.frequency=868100000;
    r.tcxoVoltage=Voltage2V2;
    int status=r.begin(cfg);
    if(status) fprintf(stderr,"begin %d\n",status);
    assert(!status && !r.setDio2AsRfSwitch());
    r.setRfSwitchPins(15,RADIOLIB_NC);
}

int main(int argc,char **argv){
    settings.dev_eui=1234;
    settings.join_eui=4321;
    settings.app_key[0]=42;
    std::string scenario=argc>1?argv[1]:"";
    disarmTest=scenario=="disarm";
    five=!scenario.empty();
    if(scenario=="alarm"||scenario=="tamper"||scenario=="lost"){
        dataTest=scenario=="lost";
        urgentTest=!dataTest;
        alarmEvent.reason=scenario=="tamper"?SABOTAGE:TRIGGER;
        missing=!dataTest;
        finish=100000;
        try {radio_task(nullptr);}catch(int){}
        assert(attempts.size()>=5&&!delivered);
        if(urgentTest)assert(attempts[2]>=40000&&attempts[2]<42000);
        for(unsigned i=urgentTest?3:1;i<attempts.size();++i){
            auto dt=attempts[i]-attempts[i-1];
            assert(dt>=10000&&dt<=20000);
        }
        printf("%s attempts=%zu, emergency intervals 10..20 s, no false ACK\n",argv[1],attempts.size());
        return 0;
    }
    if(scenario=="hang"){
        // The radio chip stops answering after five minutes. That doesn't pass, so it has to stay reported.
        hangTest=true;finish=3600000;
        try {radio_task(nullptr);}catch(int){}
        assert(delivered==1&&hangs==1);
        puts("A radio that hangs is reported for good");
        return 0;
    }
    if(scenario=="dead"){
        // It answers nothing but zeros, with the broker online. The daily check-in finds that out.
        deadTest=true;finish=90000000;alarmEvent.reason=LOST;
        try {radio_task(nullptr);}catch(int){}
        assert(delivered==1&&faults==4&&hangs==1);
        puts("A dead radio is reported for good, and not again and again");
        return 0;
    }
    if(scenario=="flaky"){
        // Every check-in fails once and goes out a second later. That is no broken radio.
        flakyTest=true;finish=40000000;alarmEvent.reason=LOST;
        try {radio_task(nullptr);}catch(int){}
        assert(delivered==1&&faults>=15&&!hangs&&packets>=15);
        puts("A radio that fails now and then goes on");
        return 0;
    }
    if(scenario=="outage"){
        // The gateway is away for hours and an ordinary message waits. Gander still asks every half hour.
        outageTest=true;finish=26000000;alarmEvent.reason=LOST;
        try {radio_task(nullptr);}catch(int){}
        assert(attempts.size()>=14&&delivered==1);
        for(unsigned i=2;i<attempts.size();++i)assert(attempts[i]-attempts[i-1]<1806000);
        printf("Gateway away for six hours, %zu uplinks, never more than half an hour apart\n",attempts.size());
        return 0;
    }
    if(scenario=="listen"||scenario=="quiet"){
        // An alarm that the gateway confirmed. Nothing else to report, and the owner wants to silence it.
        listenTest=true;finish=10000000;offline=scenario=="listen";
        try {radio_task(nullptr);}catch(int){}
        if(!offline){assert(!packets);puts("With the broker online the radio stays quiet");return 0;}
        assert(delivered==1&&commands==packets);
        unsigned two=0,thirty=0;
        for(unsigned i=2;i<attempts.size();++i){
            auto dt=attempts[i]-attempts[i-1];
            if(attempts[i]<=900000){assert(dt>=120000&&dt<125000);++two;}
            else if(attempts[i-1]>=900000){assert(dt>=1800000&&dt<1805000);++thirty;}
        }
        assert(two==7&&thirty>=4);
        printf("An open ear every 2 minutes while the siren sounds, then every 30: %u and %u\n",two,thirty);
        return 0;
    }
    if(scenario=="day"||scenario=="online"||scenario=="offline"){
        alarmEvent.reason=LOST;
        day=std::string(argv[1])=="day";
        if(day)day_start();
        offline=std::string(argv[1])!="online";
        missing=true;
#ifdef OLD
        finish=120000;
#else
        finish=86400000;
#endif
        try {radio_task(nullptr);}catch(int){}
#ifdef OLD
        printf("old healthy broker, no gateway, first 120 s joins=%u\n",joins);
        fflush(stdout);
        assert(joins==1);
        return 0;
    }
#else
        if(day)day_end();
        printf("total reserved airtime=%u ms, peak buckets=%u ms\n",totalAir,peakAir);
        if(day)assert(totalAir<500000&&writes<1000);
        else assert(totalAir<20000 && writes<40);
        unsigned air=0;
        for(auto n:ledger.air) air+=n;
        printf("missing gateway joins=%u writes=%u last buckets=%u ms\n",joins,writes,air);
        if(day)assert(joins>=80&&joins<=200);
        else assert(offline ? (joins>=8 && joins<=12) : joins==1);
        if(offline)assert(rates[0]==9 && rates[1]==10 && rates[2]==11 && rates[3]==12);
        return 0;
    }
    GanderHal hal;
    Module mod(&hal,14,17,16,18);
    GanderRadio radio(&mod);
    init(radio);
    if(scenario=="limits"){
        assert(!radio.SX1262::setOutputPower(10));
        unsigned ref=powerCode,pa=paConfig;
        assert(!radio.setOutputPower(18)&&powerCode==ref&&paConfig==pa);
        assert(!radio.setFrequency(867100000));
        RadioModeConfig_t cfg{};
        cfg.transmit.len=23;
        assert(radio.stageMode(RADIOLIB_RADIO_MODE_TX,&cfg)==RADIOLIB_ERR_INVALID_FREQUENCY);
        return 0;
    }
    ClassA first(&radio,&EU868);
    assert(first.start() && first.join() && first.isActivated() && nonce==0);
    if(scenario=="rx-reset"){
        resetInRx=true;
        try {first.send(alarmEvent);assert(false);}
        catch(ResetInRx &){resetInRx=false;}
        assert(packets==1&&expected==1&&!delivered);
        warm=true;
        init(radio);
        ClassA boot(&radio,&EU868);
        assert(boot.start()&&boot.isActivated());
        // server() checks the counter in the actual frame before replying.
        assert(boot.send(alarmEvent)&&packets==2&&expected==2&&delivered==1);
        puts("Reset in RX after FCnt 0, FCnt 1 confirmed");
        return 0;
    }
    assert(first.send(alarmEvent) && delivered==1 && commands==1);
    if(scenario=="air-crc"){
        warm=true;
        assert(usageCrc==checksum(usage)&&credit==creditMax);
        Ledger charged=ledger;
        assert(duty(&charged,logical_ms(),credit));
        usageCrc^=1;
        ClassA boot(&radio,&EU868);
        assert(boot.start()&&boot.isActivated());
        assert(!memcmp(ledger.air,charged.air,sizeof ledger.air));
        puts("Bad RTC airtime checksum, flash allowance charged");
        return 0;
    }
    if(disarmTest){
        assert(first.send(alarmEvent)&&!authCalls&&!disarms);
        assert(first.send(alarmEvent)&&authCalls==1&&!disarms);
        assert(first.send(alarmEvent)&&authCalls==2&&disarms==1);
        assert(first.send(alarmEvent)&&authCalls==2&&disarms==1);
        puts("Disarm missing, wrong, correct and replayed codes checked");
        return 0;
    }
    if(scenario=="warm"||scenario=="cold"){
        warm=scenario=="warm";
        auto initial=ledger;
        for(unsigned i=0;i<12;i++){
            ClassA boot(&radio,&EU868);
            assert(boot.start()&&boot.isActivated());
            if(warm)assert(!memcmp(&initial,&ledger,sizeof ledger));
            if(i==11){
                if(!warm){
                    Ledger remaining=ledger;
                    assert(duty(&remaining,logical_ms(),3000)&&duty(&remaining,logical_ms(),3000));
                    expected+=8*12;
                }
                assert(boot.send(alarmEvent)&&delivered==2&&packets==2);
            }
        }
        printf("12 %s restarts, next FCnt %u, alarm confirmed\n",argv[1],expected-1);
        return 0;
    }
    if(scenario=="reserve"){
        missing=true;
        for(int i=0;i<50;i++)if(!first.send(alarmEvent))break;
        unsigned sent=packets;
        assert(sent<50&&sent>3&&delivered==1);
        assert(expected==sent);
        alarmEvent.zone=4;
        assert(first.send(alarmEvent)&&packets==sent+1);
        puts("Another zone transmitted after repeated zone exhausted its allowance");
        return 0;
    }
    ClassA reboot(&radio,&EU868);
    assert(reboot.start() && reboot.isActivated());
    expected=9;
    assert(reboot.send(alarmEvent) && delivered==2 && commands==1);
    failed=true;
    assert(reboot.send(alarmEvent) && packets==3 && delivered==3);
    failed=false;
    ClassA restored(&radio,&EU868);
    assert(restored.start() && restored.isActivated());
    expected=18;
    assert(restored.send(alarmEvent) && packets==4 && delivered==4);
    flash[key][0]^=1;
    ClassA broken(&radio,&EU868);
    assert(!broken.start());
    ++settings.dev_eui;
    ClassA fresh(&radio,&EU868);
    assert(fresh.start() && fresh.join() && fresh.isActivated() && nonce==0);
    printf("joins=%u uplinks=%u ACKs=%u accepted commands=%u\n",joins,packets,delivered,commands);
#endif
}
