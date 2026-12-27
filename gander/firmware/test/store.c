#include "app.h"
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#define RTC_NOINIT_ATTR
enum {ESP_OK,ESP_ERR_NVS_NOT_FOUND,NVS_READWRITE,NVS_READONLY,ESP_RST_POWERON,
      pdTRUE=1,pdPASS=1,portMAX_DELAY=-1};
typedef int esp_err_t,nvs_handle_t;
typedef struct {size_t size;bool full;char data[sizeof(Journal)];} Queue;
typedef Queue *QueueHandle_t;
static Queue queues[16];
static unsigned idx,errors;
static int reason=ESP_RST_POWERON;
static Journal disk;
static bool fail;
static jmp_buf stop;
static void (*task)(void*);
Queue *xQueueCreate(int n,size_t size){
    assert(n==1&&size<=sizeof(Journal)&&idx<16);
    queues[idx].size=size;return &queues[idx++];
}
void xQueueOverwrite(Queue *q,const void *p){memcpy(q->data,p,q->size);q->full=true;}
int xQueuePeek(Queue *q,void *p,int wait){if(q->full)memcpy(p,q->data,q->size);return q->full;}
int xQueueReceive(Queue *q,void *p,int wait){
    if(!q->full&&wait)longjmp(stop,1);
    int ok=xQueuePeek(q,p,wait);q->full=false;return ok;
}
#define xTaskCreate(fn,...) (task=fn,pdPASS)
int esp_reset_reason(void){return reason;}
uint32_t esp_crc32_le(uint32_t sum,uint8_t *p,size_t n){while(n--)sum=sum*31+*p++;return sum;}
int nvs_get_blob(int h,const char *k,void *p,size_t *n){
    if(strcmp(k,"guard2")||!disk.revision)return ESP_ERR_NVS_NOT_FOUND;
    assert(*n==sizeof disk);memcpy(p,&disk,*n);return ESP_OK;
}
int nvs_set_blob(int h,const char *k,const void *p,size_t n){
    assert(!strcmp(k,"guard2")&&n==sizeof disk);
    if(fail)return -1;
    memcpy(&disk,p,n);return ESP_OK;
}
#define nvs_flash_init_partition(...) ESP_OK
#define nvs_open_from_partition(a,b,c,h) (*(h)=1,ESP_OK)
#define nvs_commit(...) ESP_OK
#define nvs_get_str(a,b,c,d) (strcpy(c,"0123456789abcdef"),ESP_OK)
#define nvs_close(...) ((void)0)
void service_error(void){errors++;}
void pause_ms(unsigned ms){assert(ms==500);fail=false;}
#include <store.c>
int main(void){
    Journal j={0};View v={.mode=ALARM};Event e;
    assert(store_init(&j)&&!pending(&e));
    j.panel.mode=ALARM;j.until=900123;j.clock=120000;j.rtc=121000;
    record(&j,TRIGGER,1,&v);checkpoint(&j);
    assert(pending(&e)&&e.seq==1&&!committed());
    fail=true;
    if(!setjmp(stop))task(NULL);
    assert(errors==1&&committed()==j.revision&&disk.until==900123);
    record(&j,TRIGGER,2,&v);retain_journal(&j);
    assert(pending(&e)&&e.zone==2&&radio_pending(&e,4)&&e.zone==1);
    assert(!acknowledge(&j,99)&&j.count==2);
    reason=0;Journal warm={0};assert(store_init(&warm));
    assert(warm.count==2&&warm.until==900123&&warm.sequence==2);
    uint64_t t=resume_clock(&warm,391000,true);
    assert(t==390000&&siren_window(&warm,false,t)&&warm.until-t==510123);
    assert(!siren_window(&warm,false,900123));
    assert(acknowledge(&warm,2));checkpoint(&warm);
    assert(pending(&e)&&e.seq==1);
    checksum^=1;Journal corrupt={0};assert(store_init(&corrupt)&&corrupt.sequence==1);
    puts("NVS retry, publication, exact receipt, RTC restore and CRC fallback checked");
}
