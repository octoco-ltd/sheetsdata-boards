#include "app.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define RTC_NOINIT_ATTR
#define MBEDTLS_MD_SHA256 1
static uint64_t now=5000;
static int calls;
Settings settings={.port=1883};
uint64_t time_ms(void){return now;}
uint64_t esp_rtc_get_time_us(void){return now*1000;}
void pause_ms(unsigned ms){now+=ms;}
void esp_fill_random(void *p,size_t len){memset(p,3,len);}
void mbedtls_platform_zeroize(void *p,size_t len){memset(p,0,len);}
int mbedtls_ct_memcmp(const void *a,const void *b,size_t n){return memcmp(a,b,n);}
int mbedtls_pkcs5_pbkdf2_hmac_ext(int md,const unsigned char *code,size_t n,const uint8_t *salt,int ns,int count,int size,uint8_t *hash){
    assert(ns==16&&count==20000&&size==32);
    memset(hash,0,32);memcpy(hash+32-n,code,n);++calls;return 0;
}
bool request(Action a){return true;}
#include <auth.c>
static int check(int id,const char *pin){
    char body[32];
    snprintf(body,sizeof body,"DISARM %s",pin);
#ifdef OLD
    return authenticate(body);
#else
    return authenticate(body,id)==DISARM;
#endif
}
int main(void){
    assert(hash_code(&settings,"012345"));
    assert(!check(1,"012346"));
    assert(check(2,"012345") && check(0,"012345"));
    for(unsigned delay=2000;delay<=32000;delay*=2){
        int n=calls;
        now+=delay-1;assert(!check(1,"012345")&&calls==n);
        ++now;assert(!check(1,"000000")&&calls==n+1);
    }
    now+=32000;assert(check(1,"012345"));
    int start=calls;
    uint64_t since=now;
    for(int i=0;i<3600;i++){
        assert(!check(100+i,"999999"));now+=1000;
    }
    int guesses=calls-start;
    assert(guesses<=2+(now-since)/64000);
    printf("rotating addresses: %d checks in %llu ms\n",guesses,(unsigned long long)(now-since));
    assert(check(2,"012345"));
    assert(check(0,"012345"));
    for(int i=0;i<9;i++){assert(!check(0,"111111"));now+=32000;}
    assert(check(0,"012345"));
    assert(!check(0,"000000"));
    char command_ha[]="DISARM 012345";
    assert(authenticate_ha(command_ha)==DISARM);
    assert(!check(6000,"999999"));
    assert(!check(6001,"012345"));
    now+=60000;assert(check(6001,"012345"));
    now+=30ULL*86400000;
    for(int i=0;i<9;i++)assert(!check(7000+i,"999999"));
    assert(!check(2,"012345"));
    puts("Separate web peers and MQTT, 2..32 s, final hash byte checked");
}
