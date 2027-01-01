#pragma once
#include <cassert>
#include <cstring>
#include <vector>
#include <cstdio>
#include <algorithm>

constexpr int SPI2_HOST = 2;
using Bytes = std::vector<uint8_t>;
static uint64_t us;
static Bytes uplink, reply;
static unsigned joins, packets, sf, irq, freq, packetType, powerCode, paConfig, tcxo, dio2;
static bool rxen;
struct ResetInRx {};
static bool resetInRx, stuck, dead;
static std::vector<unsigned> rates;
static void server();

class EspHal : public RadioLibHal {
    uint8_t reg[65536]{};
    void (*isr)() = nullptr;
public:
    EspHal(int clk,int miso,int mosi,int host,int hz) : RadioLibHal(1,2,0,1,3,4) {
        assert(clk==12 && miso==13 && mosi==11 && host==2 && hz==4000000);
        memcpy(reg+0x320,"SX1261",6);
    }
    void pinMode(uint32_t,uint32_t) override {}
    void digitalWrite(uint32_t pin,uint32_t on) override { if(pin==15) rxen=on; }
    uint32_t digitalRead(uint32_t pin) override { return pin==18 ? stuck : pin==17 && irq; }
    void attachInterrupt(uint32_t pin,void (*fn)(),uint32_t) override {assert(pin==17);isr=fn;}
    void detachInterrupt(uint32_t) override {isr=nullptr;}
    void delay(RadioLibTime_t t) override {us+=1000*t;}
    void delayMicroseconds(RadioLibTime_t t) override {us+=t;}
    RadioLibTime_t micros() override {return ++us;}
    RadioLibTime_t millis() override {return us/1000;}
    void yield() override {us+=100;}
    long pulseIn(uint32_t,uint32_t,RadioLibTime_t) override {return 0;}
    int16_t spiBegin() override {return 0;}
    int16_t spiEnd() override {return 0;}
    void spiBeginTransaction() override {}
    void spiEndTransaction() override {}
    int16_t spiTransfer(uint8_t *a,size_t n,uint8_t *b) override {
        assert(n);
        memset(b,0,n);
        if(n>1) b[1]=0x24;
        us+=2*n;
        if(dead){memset(b,0,n);return 0;}
        switch(a[0]){
        case 0x1d: memcpy(b+4,reg+256*a[1]+a[2],n-4);break;
        case 0x0d: memcpy(reg+256*a[1]+a[2],a+3,n-3);break;
        case 0x8a: packetType=a[1];break;
        case 0x11: b[2]=packetType;break;
        case 0x0e: uplink.assign(a+2,a+n);break;
        case 0x1e: assert(n-3<=reply.size());memcpy(b+3,reply.data(),n-3);break;
        case 0x13: b[2]=reply.size();break;
        case 0x12: b[2]=irq>>8;b[3]=irq;break;
        case 0x02: irq=0;break;
        case 0x8b: sf=a[1];break;
        case 0x86:
            freq=0;
            for(int i=1;i<=4;i++) freq=freq*256+a[i];
            freq=(uint64_t(freq)*32000000+16777216)>>25;
            break;
        case 0x95: paConfig=a[1]*256+a[2];break;
        case 0x8e: powerCode=a[1];break;
        case 0x97: tcxo=a[1];break;
        case 0x9d: dio2=a[1];break;
        case 0x83:
            assert(!rxen && dio2==1 && tcxo==3);
            assert(std::min({abs(int(freq)-868100000),abs(int(freq)-868300000),abs(int(freq)-868500000)})<=2);
            assert(sf>=9 && sf<=12);
            rates.push_back(sf);
            server();
            irq=1;
            if(isr) isr();
            break;
        case 0x82:
            if (!isr) break; assert(rxen);
            if(resetInRx)throw ResetInRx{};
            irq=reply.empty()?512:2;
            if(isr) isr();
            break;
        }
        return 0;
    }
};
